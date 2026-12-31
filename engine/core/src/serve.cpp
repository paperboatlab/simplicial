// A station's server: one Session per WebSocket connection, and plain HTTP on the same port for
// a web station (the station's own page, GUIDELINES §6.4) and its bridge script. The page's own
// server is web/page_server.cpp; this file and web/ are the only ones that know sockets.

#include <algorithm>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <unistd.h>
#endif

#include <nlohmann/json.hpp>

#include <ixwebsocket/IXHttpServer.h>
#include <ixwebsocket/IXNetSystem.h>

#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/core/process.hpp"
#include "paperboat/core/remote.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/station_manager.hpp"
#include "mesh_files.hpp"
#include "web/http.hpp"
#include "web/live_lists.hpp"

namespace paperboat::core {

extern const char* const kStationJs;  // web/station.js, embedded at build time

using namespace web;

namespace {

// The user who called sudo, when this station runs as root: its page is in that user's browser, so it answers that
// user too. Else none. The page server doesn't: as root it would write files for that user.
std::optional<std::uint32_t> sudo_caller() {
#ifndef _WIN32
  const char* said = std::getenv("SUDO_UID");
  if (::getuid() != 0 || ::geteuid() != 0 || !said) return std::nullopt;
  const std::string_view text = said;
  std::uint32_t user = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), user);
  if (error == std::errc() && end == text.data() + text.size() && user != 0) return user;
#endif
  return std::nullopt;
}

// A station a hub is shared with: the gateway's token is in its environment.
bool shared_station() { return std::getenv("PAPERBOAT_STATION_TOKEN") != nullptr; }

// Who a connection is (paperboat#777's headers). Not shared: the one person here. From a gateway that says nothing of
// them: each connection a person of its own.
Person person_of(const ix::WebSocketHttpHeaders& headers, const std::string& connection) {
  if (!shared_station()) return {};
  Person person{.key = header_value(headers, "X-Paperboat-Session-Id"),
                .name = decode(header_value(headers, "X-Paperboat-Person-Name")),
                .color = std::atoi(header_value(headers, "X-Paperboat-Person-Color").c_str())};
  if (person.key.empty()) person.key = "connection " + connection;
  return person;
}

// Shared scratchpads serve the authenticated gateway only, including after a browser signs out.
bool station_access(const ix::WebSocketHttpHeaders& headers) {
  if (!this_computer(headers)) return false;
  const char* secret = std::getenv("PAPERBOAT_STATION_TOKEN");
  return !secret || (*secret && constant_time_eq(header_value(headers, "X-Paperboat-Station-Token"), secret));
}

// GET /paperboat/station.js: the bridge. GET /<page's folder>/…: a file of the web station,
// only from inside that folder. Everything else is 404: the engine is not a file server.
ix::HttpResponsePtr http(const PageInfo& station, const ix::HttpRequestPtr& request) {
  const std::string path = decode(request->uri.substr(0, request->uri.find('?')));
  if (path == "/paperboat/station.js") return respond(200, "text/javascript; charset=utf-8", kStationJs);
  if (station.station_page.empty() || path.size() < 2) return refuse(404, say("simplicial.msg.not-found"));
  std::error_code ec;
  const fs::path root = fs::weakly_canonical(station.dir / fs::path(station.station_page).parent_path(), ec);
  const fs::path file = fs::weakly_canonical(station.dir / path.substr(1), ec);
  const auto inside = file.lexically_relative(root);
  if (ec || inside.empty() || *inside.begin() == ".." || !fs::is_regular_file(file))
    return refuse(404, say("simplicial.msg.not-found"));
  std::ifstream in(file, std::ios::binary);
  std::stringstream body;
  body << in.rdbuf();
  return respond(200, content_type(file), body.str());
}

}  // namespace

struct Server::State {
  State(Server::Pages p, int at)
      : pages(std::move(p)), info_page(pages()), station(info_page->info()), port(at), server(at, "127.0.0.1") {}
  Server::Pages pages;  // a page for each connection's session
  std::unique_ptr<Page> info_page;  // one more, for what the station is (its page's files, the running record)
  const PageInfo& station;
  int port;
  const std::optional<std::uint32_t> caller = sudo_caller();
  ix::HttpServer server;  // also upgrades WebSocket connections, on the same port
  std::mutex mutex;  // never held while sending or waiting
  std::map<std::string, std::shared_ptr<Session>> sessions;  // by connection id; null while one is being made
  LiveLists live;  // Julix's variables, shared by every session
  std::shared_ptr<MeshFiles> meshes = std::make_shared<MeshFiles>(station.dir);
  SharedRuns shared;  // the runs its connections watch: before nothing that a session needs as it ends
  std::unique_ptr<PackageWatch> packages;  // toolkits installed anywhere while it serves (paperboat#258)
  std::mutex ending_mutex;
  std::condition_variable ended;
  int ending = 0;  // sessions on their way out, each on a thread of its own

  // Ending a session waits for its threads, so it has a thread of its own: never the one that let go of it last,
  // which may be one of those, or be inside the socket library's close callback, where the library holds a lock
  // that a send on any thread may be waiting for.
  void end(Session* gone, const std::string& connection) {
    {
      std::lock_guard lock(ending_mutex);
      ++ending;
    }
    std::thread([this, gone, connection] {
      delete gone;  // first: its run ends, whatever telling the other pages takes
      clear_remote(connection);
      std::lock_guard lock(ending_mutex);
      --ending;
      ended.notify_all();
    }).detach();
  }
  void wait_ended() {
    std::unique_lock lock(ending_mutex);
    ended.wait(lock, [this] { return ending == 0; });
  }

  // Every session there is (call with `mutex` held): each is kept while it is told, though its connection may end.
  std::vector<std::shared_ptr<Session>> each() const {
    std::vector<std::shared_ptr<Session>> all;
    for (const auto& [id, session] : sessions)
      if (session) all.push_back(session);
    return all;
  }

  void toolkits_changed(const json& change) {
    Session::packages_changed();
    json said = change;
    if (const auto when = Session::restart_for(station, change); !when.empty()) said["restart"] = when;
    std::vector<std::shared_ptr<Session>> targets;
    {
      std::lock_guard lock(mutex);
      targets = each();
    }
    for (const auto& session : targets) session->toolkits_changed(said);
  }

  // paperboatd's engine news (Podman starting, its machine missing…): every page says it once
  void engine_event(const json& event) {
    if (event.value("event", "") == "list.changed") Session::packages_changed();
    std::vector<std::shared_ptr<Session>> targets;
    {
      std::lock_guard lock(mutex);
      targets = each();
    }
    for (const auto& session : targets) session->engine_event(event);
  }

  void broadcast_remote() {
    std::vector<std::shared_ptr<Session>> targets;
    json message;
    {
      std::lock_guard lock(mutex);
      message = live.message();
      targets = each();
    }
    for (const auto& session : targets) session->send_message(message);
  }

  void publish_remote(const std::string& connection, const json& variables, const std::string& label) {
    {
      std::lock_guard lock(mutex);
      live.set(connection, variables, label);
    }
    broadcast_remote();
  }

  void clear_remote(const std::string& connection) {
    {
      std::lock_guard lock(mutex);
      if (!live.drop(connection)) return;
    }
    broadcast_remote();
  }
};

Server::Server(const Station& station, int port) : Server([&station] { return native_page(station); }, port) {}

Server::Server(Pages pages, int port) : state_(std::make_unique<State>(std::move(pages), port)) {
  ix::initNetSystem();
  auto& s = *state_;
  s.server.setOnConnectionCallback(
      guarded_http([&s](const ix::HttpRequestPtr& request, const std::shared_ptr<ix::ConnectionState>& conn) {
        if (!station_access(request->headers)) return refuse(403, say("simplicial.msg.not-here"));
        if (std::string no = not_ours(*conn, s.port, s.caller); !no.empty())
          return respond(403, "text/plain", std::move(no));
        const std::string path = decode(request->uri.substr(0, request->uri.find('?')));
        // the gateway's word that a session is over (paperboat#777): its runs stop now
        if (path == "/_paperboat/revoke" && request->method == "POST" && shared_station()) {
          const auto body = json::parse(request->body, nullptr, /*allow_exceptions=*/false);
          if (body.is_object()) s.shared.revoke(body.value("sessionId", std::string()));
          return respond(200, "text/plain", "");
        }
        // asked by the page server whose window went to another app: its session stays while a run goes
        if (path == "/paperboat/running")
          return respond(200, "application/json", json{{"runs", s.shared.running()}}.dump());
        if (path == "/variables.remote") {
          json variables;
          std::string label;
          {
            std::lock_guard lock(s.mutex);
            variables = s.live.merged;
            label = s.live.label;
          }
          return respond(200, "application/json", json{{"source", label}, {"variables", variables}}.dump());
        }
        return http(s.station, request);
      }));
  s.server.setOnClientMessageCallback(guarded_ws([&s](std::shared_ptr<ix::ConnectionState> conn, ix::WebSocket& ws,
                                                      const ix::WebSocketMessagePtr& msg) {
    const std::string& id = conn->getId();
    if (msg->type == ix::WebSocketMessageType::Open && !station_access(msg->openInfo.headers)) {
      ws.close(4403, "not from a page on this computer");  // no session: what it sends next goes nowhere
    } else if (msg->type == ix::WebSocketMessageType::Open) {
      if (const std::string no = not_ours(*conn, s.port, s.caller); !no.empty()) return ws.close(4403, no);
      // The session keeps its socket: a send of its still going out when the connection's thread is done has it. The
      // server listed it before this call.
      const auto clients = s.server.getClients();
      const auto socket = *std::ranges::find(clients, &ws, [](const auto& client) { return client.get(); });
      {
        std::lock_guard lock(s.mutex);
        s.sessions[id] = nullptr;  // its place, which a close takes away even while it is being made
      }
      // sending is thread-safe in IXWebSocket, so runs can send from their own thread.
      std::shared_ptr<Session> session(
          new Session(
              s.pages(),
              [socket](const Session::Frame& frame) {
                frame.binary ? socket->sendBinary(frame.bytes) : socket->sendText(frame.bytes);
              },
              [&s, id](const json& variables, const std::string& label) { s.publish_remote(id, variables, label); },
              [&s] {
                std::lock_guard lock(s.mutex);
                return s.live.merged;
              },
              {.runs = &s.shared,
               .connection = id,
               .person = person_of(msg->openInfo.headers, id),
               .meshes = s.meshes}),
          [&s, id](Session* gone) { s.end(gone, id); });
      json remote_snapshot;
      std::string remote_label;
      {
        std::lock_guard lock(s.mutex);
        const auto it = s.sessions.find(id);
        if (it == s.sessions.end()) return;  // closed meanwhile: the session ends here
        it->second = session;
        remote_snapshot = s.live.merged;
        remote_label = s.live.label;
      }
      // A client that opens gets what Julix shares now, none too: the page takes them only from here (#175).
      session->send_message({{"type", "variables.remote"}, {"source", remote_label}, {"variables", remote_snapshot}});
    } else if (msg->type == ix::WebSocketMessageType::Close) {
      // Nothing here may wait for a thread that sends (State::end says why): the session is only taken out and
      // muted. Ending it stops its run, which gives its place in the queue back.
      std::shared_ptr<Session> gone;
      {
        std::lock_guard lock(s.mutex);
        if (auto it = s.sessions.find(id); it != s.sessions.end()) gone = std::move(it->second), s.sessions.erase(it);
      }
      if (gone) {
        gone->close();
        s.shared.keep(id, std::move(gone));  // while a run it started goes on for others, or for its person's return
      }
    } else if (msg->type == ix::WebSocketMessageType::Message) {
      std::shared_ptr<Session> session;  // kept while it answers, though its connection may end meanwhile
      {
        std::lock_guard lock(s.mutex);
        if (auto it = s.sessions.find(id); it != s.sessions.end()) session = it->second;
      }
      if (session) session->on_message(msg->str);  // each connection has its own callback thread
    }
  }));
}

Server::~Server() { stop(); }

const std::string& Server::engine() const { return state_->station.engine; }

std::string Server::start() {
  // no command keeps the port taken: not one started with every open descriptor, nor one that it starts
  state_->server.setCloseOnExec();
  if (auto [ok, error] = state_->server.listen(); !ok) return error;
  state_->server.start();

  const PageInfo& info = state_->station;
  RunningStation rb;
  rb.port = state_->port;
  rb.pid = platform::current_pid();
  rb.engine = info.engine;
  rb.domain = info.domain;
  rb.cwd = std::filesystem::current_path();
  rb.station_dir = info.dir;
  rb.executable = "";
  rb.ws_url = "ws://localhost:" + std::to_string(state_->port);
  rb.started_at = 0;
  // a page server's scratchpad says whose it is (StationManager::start_scratchpad)
  if (const char* page = std::getenv("PAPERBOAT_PAGE_PORT"); page && info.engine == "scratchpad")
    rb.page_port = std::atoi(page);
  StationManager::register_running_station(rb);
  // a toolkit installed, updated or removed anywhere: each page hears it and offers a restart (paperboat#258)
  state_->packages =
      std::make_unique<PackageWatch>([s = state_.get()](const json& change) { s->toolkits_changed(change); },
                                     [s = state_.get()](const json& event) { s->engine_event(event); });

  set_restart_handler([this] {
    StationManager::unregister_running_station(state_->port);
    state_->server.stop();
    state_->shared.clear();
    state_->wait_ended();  // each run's record and results finished before the process goes
    exec_remembered_args();
  });
  return {};
}

void Server::stop() {
  StationManager::unregister_running_station(state_->port);
  state_->packages.reset();
  set_restart_handler(nullptr);
  state_->server.stop();
  std::map<std::string, std::shared_ptr<Session>> left;  // what no close callback took
  {
    std::lock_guard lock(state_->mutex);
    left.swap(state_->sessions);
  }
  left.clear();
  state_->shared.clear();
  state_->wait_ended();
}

int serve(const Station& station, int port) {
  return serve([&station] { return native_page(station); }, port);
}

int serve(Server::Pages pages, int port) {
  toolkit::paperboat_in_background();  // long-lived: a slow paperboat never holds a page
  Server server(std::move(pages), port);
  if (auto error = server.start(); !error.empty()) {
    // `error: `: why the station didn't come up, which the window waiting on it says (run_station's last_error)
    if (StationManager::is_port_listening(port))
      std::cerr << "error: port " << port << " is in use by another program\n";
    else std::cerr << "error: cannot listen on port " << port << ": " << error << '\n';
    return 1;
  }
  std::cout << "simplicial station (" << server.engine() << ") on ws://localhost:" << port << std::endl;
  for (;;) std::this_thread::sleep_for(std::chrono::hours(1));
}

}  // namespace paperboat::core
