// The page server: Simplicial's page, its routes (hub_routes.cpp, package_routes.cpp, station_routes.cpp,
// workspace_routes.cpp), the toolkits' web parts, and Julix's variables for a page with no station.

#include "page_server.hpp"
#include "live_flow.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include <ixwebsocket/IXHttpServer.h>
#include <ixwebsocket/IXNetSystem.h>

#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/core/examples.hpp"
#include "paperboat/core/hubs.hpp"
#include "paperboat/core/process.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/core/workspace.hpp"
#include "live_lists.hpp"

namespace paperboat::core {

using namespace web;

namespace {

// Whether this request is a page load: a browser's navigation says `text/html` first among what it accepts (the
// Launcher's window as much as a tab). A program that probes the server (curl, fetch, a readiness loop) says nothing or
// `*/*`, and is not the window the one redirect to a package is for.
bool asks_for_html(const ix::HttpRequestPtr& request) {
  const auto accept = request->headers.find("Accept");
  if (accept == request->headers.end()) return false;
  std::string wanted = accept->second;
  std::transform(wanted.begin(), wanted.end(), wanted.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return wanted.find("text/html") != std::string::npos;
}

// The Station dialog lists what is running, like `paperboat list --json` does.
ix::HttpResponsePtr station_list(const Ask&) {
  nlohmann::json out = nlohmann::json::array();
  for (const auto& b : StationManager::list_running_stations()) {
    json row = {{"name", b.domain.empty() ? b.engine : b.domain},
                {"engine", b.engine},
                {"domain", b.domain},
                {"port", b.port},
                {"url", b.ws_url.empty() ? "ws://localhost:" + std::to_string(b.port) : b.ws_url}};
    // the station's own, from its station.toml: its hello says the version of the Simplicial that serves it
    if (const fs::path dir = b.station_dir.empty() ? b.cwd : b.station_dir; b.domain != "scratchpad" && !dir.empty())
      if (const auto manifest = StationManager::load_manifest(dir); manifest.has_manifest && !manifest.name.empty())
        row["version"] = manifest.version;
    out.push_back(std::move(row));
  }
  return respond(200, "application/json", out.dump());
}

// What each station is doing, starting ones included (pb#332), as `paperboat status --json` gives it:
// the wait screen polls it while its station builds.
ix::HttpResponsePtr station_status(const Ask& a) {
  if (!a.gateway.active) return respond(200, "application/json", StationManager::status_json());
  const json raw = json::parse(StationManager::status_json(), nullptr, false);
  json out = {{"stations", json::array()}};
  if (raw.is_object() && raw.contains("stations") && raw["stations"].is_array()) {
    for (const auto& s : raw["stations"]) {
      if (!s.is_object()) continue;
      json row = {{"name", s.value("name", "")}, {"state", s.value("state", "")}, {"port", s.value("port", 0)}};
      if (s.contains("stage") && s["stage"].is_string()) row["stage"] = s["stage"];
      if (s.contains("stage_elapsed")) row["stage_elapsed"] = s["stage_elapsed"];
      out["stations"].push_back(std::move(row));
    }
  }
  return respond(200, "application/json", out.dump());
}

// The toolkits' web parts (pb#353, simplicial#400), which the page loads at startup (board/toolkits.ts), and their
// files: an installed toolkit's, which `toolkit install` bundled, else the one a station module's build put in the
// paperboat home for a toolkit it links from the build image (paperboat#452; toolkit::web_parts).
constexpr std::string_view kToolkits = "/__paperboat/toolkits";
constexpr std::string_view kToolkitFiles = "/__paperboat/toolkits/";

ix::HttpResponsePtr toolkit_list(const Ask& a) {
  const std::string tk_prefix =
      a.gateway.active ? (a.gateway.base_path + std::string(kToolkits)) : std::string(kToolkits);
  nlohmann::json out = nlohmann::json::array();
  std::error_code te;
  for (const auto& part : toolkit::web_parts(toolkit::find_repo_root())) {
    nlohmann::json t = {{"name", part.name}, {"js", tk_prefix + "/" + part.name + "/index.js"}};
    if (!part.version.empty()) t["version"] = part.version;
    if (fs::is_regular_file(part.dir / "index.css", te)) t["css"] = tk_prefix + "/" + part.name + "/index.css";
    out.push_back(t);
  }
  return respond(200, "application/json", out.dump());
}

ix::HttpResponsePtr toolkit_file(const Ask& a) {
  const std::string rest = a.path.substr(kToolkitFiles.size());  // <name>/<file>
  const auto slash = rest.find('/');
  if (slash != std::string::npos) {
    // web_part_file takes only a toolkit's name (no "..", no "/") and its index.js or index.css, really inside the
    // toolkits folder or the paperboat home's web-parts/ (no link out of them)
    const fs::path file =
        toolkit::web_part_file(toolkit::find_repo_root(), rest.substr(0, slash), rest.substr(slash + 1));
    if (!file.empty()) {
      std::ifstream in(file, std::ios::binary);
      std::stringstream body;
      body << in.rdbuf();
      return respond(200, content_type(file), body.str());
    }
  }
  return refuse(404, say("simplicial.msg.not-found"));
}

// The event stream at `path` for a page's socket: what a request for it is asked, the socket is asked. Null when
// refused: the socket is closed with 4000 plus the status the request would have had.
std::unique_ptr<EventRelay> events_on(ix::HttpServer& server, ix::WebSocket& ws, const std::vector<Route>& routes,
                                      const std::string& path, const ix::WebSocketOpenInfo& open,
                                      const std::string& remote) {
  const auto asked = std::make_shared<ix::HttpRequest>(open.uri, "GET", "HTTP/1.1", "", open.headers);
  const GatewayContext gateway = gateway_context(asked, remote);
  if (gateway.rejected ||
      (gateway.active ? gateway.hub_id.empty() || gateway.person_id.empty() || gateway.session_id.empty()
                      : !this_computer(open.headers))) {
    ws.close(4403, "not from this server's page");
    return nullptr;
  }
  EventStream events;
  const auto answered = web::answer(routes, path, asked, remote, gateway, &events);
  if (!events.next) {
    ws.close(static_cast<std::uint16_t>(4000 + answered->statusCode), "refused");
    return nullptr;
  }
  for (const auto& socket : server.getClients())  // the server holds it before it says Open
    if (socket.get() == &ws) return std::make_unique<EventRelay>(std::move(events), socket);
  return nullptr;
}

}  // namespace

ix::HttpResponsePtr web::socket_only() {
  auto no = respond(426, "text/plain; charset=utf-8", "An event stream is read over a WebSocket.");
  no->headers["Upgrade"] = "websocket";
  return no;
}

EventRelay::EventRelay(EventStream events, std::shared_ptr<ix::WebSocket> page)
    : stop_(std::move(events.stop)), reader_([next = std::move(events.next), page = std::move(page)] {
        page->sendText(":\n\n");  // the first message says that the stream is there
        try {
          std::string said, piece;
          while (next(piece)) {
            said += piece;
            // whole lines only: a piece may end within a character
            const auto end = said.rfind('\n');
            if (end == std::string::npos) continue;
            page->sendText(said.substr(0, end + 1));
            said.erase(0, end + 1);
          }
          page->close(1000);
        } catch (const std::exception&) {  // the service went, or the page did (the destructor)
          page->close(1011);
        }
      }) {}

EventRelay::~EventRelay() {
  stop_();
  reader_.join();
}

namespace {

// The page's own scratchpad, on a port of its own: every window has one, whatever else runs on this computer. A shared
// hub's is the gateway's to start (share).
class OwnScratchpad {
 public:
  OwnScratchpad(int page_port, bool shared) : page_(page_port), ended_(shared) {}
  // Its port, started again where it has ended; 0 where there is none.
  int port() {
    std::lock_guard lock(mutex_);
    if (!ended_ && !(pad_.pid > 0 && ProcessRunner::is_alive(pad_.pid)))
      pad_ = StationManager::start_scratchpad(0, page_);
    return pad_.port;
  }
  void end() {
    std::lock_guard lock(mutex_);
    ended_ = true;
    StationManager::stop_scratchpad(pad_);
  }
  // Nobody is on the page: ended, and started again for the next one that comes.
  void rest() {
    std::lock_guard lock(mutex_);
    StationManager::stop_scratchpad(pad_);
    pad_ = {};
  }

 private:
  const int page_;
  std::mutex mutex_;
  StationManager::Scratchpad pad_;
  bool ended_;
};

// settings.json `keepMinutes`, read as the Launcher reads it: how long a window that went to another app is still ours.
std::chrono::seconds kept_for_another_app() {
  const nlohmann::json s = workspace::settings(paperboat_cli());
  double minutes = s.contains("keepMinutes") && s["keepMinutes"].is_number() ? s["keepMinutes"].get<double>() : 10;
  if (minutes < 0 || minutes > 1440) minutes = 10;
  return std::chrono::seconds(static_cast<long>(std::ceil(minutes * 60)));
}

}  // namespace

// The windows on this server, by the socket each page holds here for as long as its window lives. The session in
// paperboatd's list is told how many there are, and so is each page: it asks before the last one closes with something
// still running. A page with no socket (a proxy that refuses it, a connection lost for a moment) says with a plain
// request that it is there, and is counted until it says it is gone or has said nothing for a while.
// A window that went on to another app (the switcher's morph) is still this server's for Settings' "Keep the previous
// app running": paperboatd counts it as a window, the pages don't, until that time is over or its tab is back. What
// still runs then is not cut off: the window is counted until it is done.
class PageWindows {
 public:
  explicit PageWindows(ix::HttpServer& server) : server_(server) {}
  void came(const std::string& id, const std::string& page, const std::string& tab, const ix::WebSocket& ws) {
    std::lock_guard lock(mutex_);
    away_.erase(tab);
    for (const auto& client : server_.getClients())  // the server holds it before it says Open
      if (client.get() == &ws) open_.emplace(id, Socket{page, client});
    asked_.erase(page);
    said();
  }
  // Whether `id` was a window's socket.
  bool went(const std::string& id) {
    std::lock_guard lock(mutex_);
    if (!open_.erase(id)) return false;
    said();
    return true;
  }
  // A plain request's word that the page `page` is there, or `gone`; with `away`, its window went on to another app and
  // its tab `tab` stays this server's that long. The windows there are.
  std::size_t asked(const std::string& page, bool gone, const std::string& tab, std::chrono::seconds away) {
    std::lock_guard lock(mutex_);
    const bool socket = std::ranges::any_of(open_, [&](const auto& o) { return o.second.page == page; });
    bool changed = false;
    if (gone) {
      changed = asked_.erase(page) > 0;
      if (away.count() > 0 && !tab.empty()) {
        away_[tab] = std::chrono::steady_clock::now() + away;
        changed = true;
      }
    } else {
      changed = away_.erase(tab) > 0;
      if (!socket && asked_.insert_or_assign(page, std::chrono::steady_clock::now()).second) changed = true;
    }
    if (changed) said();
    return count();
  }
  // Whether a window's time away is over; wait_on() gives those a little longer.
  bool away_over() {
    std::lock_guard lock(mutex_);
    const auto now = std::chrono::steady_clock::now();
    return std::ranges::any_of(away_, [&](const auto& a) { return a.second < now; });
  }
  void wait_on() {
    std::lock_guard lock(mutex_);
    const auto now = std::chrono::steady_clock::now();
    for (auto& [tab, until] : away_)
      if (until < now) until = now + kLookAgain;
  }
  void forget_silent() {
    std::lock_guard lock(mutex_);
    const auto now = std::chrono::steady_clock::now();
    const auto silent = std::erase_if(asked_, [&](const auto& a) { return a.second < now - kSaidFor; });
    const auto over = std::erase_if(away_, [&](const auto& a) { return a.second < now; });
    if (silent + over > 0) said();
  }

 private:
  // a hidden tab's timers may run once a minute
  static constexpr std::chrono::seconds kSaidFor{150};
  static constexpr std::chrono::seconds kLookAgain{5};
  struct Socket {
    std::string page;
    std::shared_ptr<ix::WebSocket> ws;
  };
  std::size_t count() const { return open_.size() + asked_.size(); }
  void said() {
    StationManager::session_windows(static_cast<int>(count() + away_.size()));
    const std::string windows = nlohmann::json{{"windows", count()}}.dump();
    for (const auto& [id, socket] : open_) socket.ws->sendText(windows);
  }

  ix::HttpServer& server_;
  std::mutex mutex_;
  std::map<std::string, Socket> open_;
  std::map<std::string, std::chrono::steady_clock::time_point> asked_;
  std::map<std::string, std::chrono::steady_clock::time_point> away_;  // by tab: until when
};

constexpr const char* kWindowPath = "/__paperboat/window";
// Where Julix shares into the page's server (paperboatd's list names the server); the page itself is never a station.
constexpr const char* kSharePath = "/__paperboat/share";

int serve_files(const fs::path& dir, int port, const std::string& host, const fs::path& folder, const fs::path& open) {
  server_id();  // before anything is started: a restart's id leaves the environment
  toolkit::paperboat_in_background();  // long-lived: a slow paperboat never holds a page
  ix::initNetSystem();
  // A shared hub's server: closing a window ends nothing there. The share is what lives and dies, and it starts a
  // guest's stations itself, so this server holds no session and counts no window.
  const bool shared = std::getenv("PAPERBOAT_GATEWAY_TOKEN") != nullptr;
  if (const std::string why = shared ? std::string() : StationManager::cant_hold(); !why.empty()) {  // before any start
    std::cerr << "error: " << why << '\n';
    return 1;
  }
  std::error_code ec;
  if (!folder.empty()) {
    if (!fs::is_directory(folder, ec)) {
      std::cerr << "error: " << folder.string() << " is not a folder\n";
      return 1;
    }
    // `paperboat example open` started this server: its folder is that example (paperboat/docs/apps.md)
    if (const char* id = std::getenv("PAPERBOAT_EXAMPLE"); id && *id) examples::opened_at(fs::absolute(folder, ec));
    platform::keep_tools_out_of(fs::absolute(folder, ec));  // before anything runs a tool for it
    const json at = workspace::place_of(fs::absolute(folder, ec));
    if (at.contains("problem")) {  // a hub whose hub.toml can't be read
      std::cerr << "error: " << at["problem"].get<std::string>() << '\n';
      return 1;
    }
    current_workspace = at;
    files::no_links_in(current_workspace["root"].get<std::string>());
    workspace::remember(current_workspace["kind"], current_workspace["root"].get<std::string>(),
                        current_workspace.value("hub", ""));
    clear_old_trash(current_workspace);
  }
  // A station package named on the command line (`simplicial <path>.pst`): the first plain load of the page (a request
  // for `/` that accepts HTML) is sent to `/?open=:<its path in the workspace>`, the address a window on a file has, so
  // that window opens on its station's page. Other requests for `/` (a readiness probe) leave it for the window.
  std::string launch;
  if (!open.empty()) {
    const auto rel = hubs::path_in(fs::path(current_workspace.value("root", "")), fs::absolute(open, ec));
    if (!rel || !rel->ends_with(".pst")) {
      std::cerr << "error: " << open.string() << " is not a station package (.pst) in " << folder.string() << '\n';
      return 1;
    }
    launch = "/?open=" + web::percent_encoded(":" + *rel);
  } else if (!folder.empty() && current_workspace.value("kind", "") == "hub") {
    // A copy of an example inside a hub (`paperboat example copy --open`): the window is the hub's, so the page is told
    // the copy's folder as it is told a file, with a slash at its end, and opens it as a window on that folder does.
    constexpr std::string_view kManifest = "example.toml";
    const auto rel = hubs::path_in(fs::path(current_workspace.value("root", "")), fs::absolute(folder, ec) / kManifest);
    if (rel && rel->size() > kManifest.size())  // the hub itself may be an example: a window on it is the hub's
      launch = "/?open=" + web::percent_encoded(":" + rel->substr(0, rel->size() - kManifest.size()));
  }
  std::atomic<bool> launched = launch.empty();
  const fs::path root = fs::weakly_canonical(dir, ec);
  ix::HttpServer server(port, host);
  // on another address (--host) it is meant to be reached: any program is answered there
  const auto refused = [port, asks = from_here(host)](ix::ConnectionState& conn) {
    return asks ? not_ours(conn, port) : std::string();
  };
  // Julix's variables (server/share.ts) without a station: Julix finds this server by its record, as it finds a
  // station, and sends `variables.set` with its `source` on a WebSocket; the page reads them here
  // (/__paperboat/variables.remote) and hands them to its station, a later one too.
  std::mutex live_mutex;
  LiveLists live;
  // the event sockets' relays, by their connection
  std::mutex events_mutex;
  std::map<std::string, std::unique_ptr<EventRelay>> events;
  // Every route, in the order they are tried (answer): Julix's variables, the hubs' and their subjects', then what
  // runs and the toolkits' web parts. A path none takes is a file of the page.
  std::vector<Route> routes = {{"/__paperboat/variables.remote", Match::exact, Guard::page, [&](const Ask&) {
                                  std::lock_guard lock(live_mutex);
                                  return respond(200, "application/json",
                                                 json{{"source", live.label}, {"variables", live.merged}}.dump());
                                }}};
  for (auto& route : hub_routes()) routes.push_back(std::move(route));
  routes.push_back(pbr_route(port));
  PageWindows windows(server);
  routes.push_back({kWindowPath, Match::exact, Guard::page,
                    [&windows, shared](const Ask& a) {
                      const std::string page = query(a.request->uri, "page");
                      if (a.request->method != "POST" || !from_page(a.request) || page.empty() || page.size() > 64)
                        return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
                      if (shared) return respond(200, "application/json", "{}");
                      const auto away =
                          query(a.request->uri, "away").empty() ? std::chrono::seconds(0) : kept_for_another_app();
                      const std::size_t count = windows.asked(page, !query(a.request->uri, "gone").empty(),
                                                              query(a.request->uri, "tab"), away);
                      return respond(200, "application/json", nlohmann::json{{"windows", count}}.dump());
                    },
                    true});
  routes.insert(routes.end(), {{"/__paperboat/stations", Match::exact, Guard::page, station_list, false},
                               {"/__paperboat/status", Match::exact, Guard::page, station_status, false},
                               {kToolkits, Match::exact, Guard::page, toolkit_list, true},
                               {kToolkitFiles, Match::prefix, Guard::page, toolkit_file, true}});
  server.setOnClientMessageCallback(guarded_ws([&](std::shared_ptr<ix::ConnectionState> conn, ix::WebSocket& ws,
                                                   const ix::WebSocketMessagePtr& msg) {
    const std::string& id = conn->getId();
    if (msg->type == ix::WebSocketMessageType::Open)
      if (const std::string no = refused(*conn); !no.empty()) return ws.close(4403, no);
    if (msg->type == ix::WebSocketMessageType::Open) {
      const std::string path = msg->openInfo.uri.substr(0, msg->openInfo.uri.find('?'));
      if (path == kWindowPath) {
        const auto asked =
            std::make_shared<ix::HttpRequest>(msg->openInfo.uri, "GET", "HTTP/1.1", "", msg->openInfo.headers);
        const GatewayContext gateway = gateway_context(asked, conn->getRemoteIp());
        if (gateway.rejected || (gateway.active ? gateway.person_id.empty() : !this_computer(msg->openInfo.headers)))
          return ws.close(4403, "not from this server's page");
        if (!shared) windows.came(id, query(msg->openInfo.uri, "page"), query(msg->openInfo.uri, "tab"), ws);
        return;
      }
      if (path == kPbrEvents || path == kSettingsEvents) {
        if (auto relay = events_on(server, ws, routes, path, msg->openInfo, conn->getRemoteIp())) {
          std::lock_guard lock(events_mutex);
          events.emplace(id, std::move(relay));
        }
        return;
      }
    }
    if (msg->type == ix::WebSocketMessageType::Close) {
      if (windows.went(id)) return;
      std::unique_ptr<EventRelay> gone;  // ended outside the lock: its end waits for its thread
      std::lock_guard lock(events_mutex);
      if (const auto it = events.find(id); it != events.end()) {
        gone = std::move(it->second);
        events.erase(it);
        return;
      }
    }
    // Julix comes to the record's path; anything else is a page taking this server for its station: it isn't one, and
    // the close lets the page say so (Choose a station)
    if (msg->type == ix::WebSocketMessageType::Open && msg->openInfo.uri != kSharePath)
      return ws.close(4404, "not a station");
    // what Julix shares is this computer's own (#174)
    if (msg->type == ix::WebSocketMessageType::Open &&
        (std::getenv("PAPERBOAT_GATEWAY_TOKEN") || !from_here(conn->getRemoteIp()) ||
         !this_computer(msg->openInfo.headers)))
      return ws.close(4403, "only for this computer");
    std::lock_guard lock(live_mutex);
    if (msg->type == ix::WebSocketMessageType::Close) {
      live.drop(id);
    } else if (msg->type == ix::WebSocketMessageType::Message) {
      const json m = json::parse(msg->str, nullptr, false);
      if (m.is_object() && m.value("type", "") == "variables.set" && m.contains("source") && m["source"].is_string() &&
          !m["source"].get<std::string>().empty())
        live.set(id, m.value("variables", json::array()), m["source"].get<std::string>());
    }
  }));
  OwnScratchpad scratchpad(port, shared);
  StationManager::serving_page(port);  // before anything lists stations
  server.setOnConnectionCallback(guarded_http([&root, &routes, &launch, &launched, &refused, &scratchpad](
                                                  const ix::HttpRequestPtr& request,
                                                  const std::shared_ptr<ix::ConnectionState>& conn) {
    if (std::string no = refused(*conn); !no.empty()) return respond(403, "text/plain", std::move(no));
    const GatewayContext gateway = gateway_context(request, conn->getRemoteIp());
    if (gateway.rejected) {
      auto no = refuse(403, say("simplicial.msg.not-here"));
      // this server goes by each person's right: the share that reads it here never starts it again for a change
      no->headers["X-Paperboat-Rights"] = "1";
      return no;
    }
    std::string path = decode(request->uri.substr(0, request->uri.find('?')));
    // Loopback revocation endpoint for Paperboat's shared-hub gateway (paperboat#724).
    if (path == "/_paperboat/revoke") {
      if (!gateway.active) return refuse(403, say("simplicial.msg.not-here"));
      if (request->method != "POST") return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
      return revoke_live(request->body);
    }
    if (gateway.active) {
      if (gateway.hub_id.empty() || gateway.person_id.empty() || gateway.session_id.empty())
        return refuse(403, say("simplicial.msg.not-here"));
    } else if (!this_computer(request->headers)) {
      return refuse(403, say("simplicial.msg.not-here"));
    }
    if (auto answered = answer(routes, path, request, conn->getRemoteIp(), gateway)) return answered;
    // the redirect is spent only by a page load: a probe of `/` before it (not an HTML request) is answered as ever
    if (!gateway.active && request->method == "GET" && request->uri == "/" && asks_for_html(request) &&
        !launched.exchange(true)) {
      auto to = respond(302, "text/plain", "");
      to->headers["Location"] = launch;
      return to;
    }
    if (gateway.active && path.starts_with("/__paperboat/")) return refuse(403, say("simplicial.msg.not-shared"));
    std::error_code e;
    fs::path file = fs::weakly_canonical(root / (path.size() > 1 ? path.substr(1) : "index.html"), e);
    const auto inside = file.lexically_relative(root);
    if (e || inside.empty() || *inside.begin() == "..") return refuse(404, say("simplicial.msg.not-found"));
    if (!fs::is_regular_file(file)) {
      // the docs beside the page (web/dist/docs) are files: a missing one is missing, not a route of the app's
      if (*inside.begin() == "docs") return refuse(404, say("simplicial.msg.not-found"));
      file = root / "index.html";  // the app's own routes
    }
    std::ifstream in(file, std::ios::binary);
    if (!in) return refuse(404, say("simplicial.msg.not-found"));
    std::stringstream body;
    body << in.rdbuf();
    std::string text = body.str();
    if (file.filename() == "index.html") {
      if (const auto at = text.find("<html"); at != std::string::npos) {
        if (gateway.active) {
          std::string attrs = " data-guest=\"1\"";
          const auto station = request->headers.find("X-Paperboat-Station");
          if (station != request->headers.end() && station->second.find_first_not_of("0123456789") == std::string::npos)
            attrs += " data-station=\"" + station->second + "\"";
          if (!gateway.base_path.empty()) attrs += " data-base=\"" + escape_html_attr(gateway.base_path) + "\"";
          if (!gateway.hub_base.empty()) attrs += " data-hub-base=\"" + escape_html_attr(gateway.hub_base) + "\"";
          text.insert(at + 5, attrs);
        } else {
          // the page's first frame in the user's theme (a picked light or dark; system: the browser's own), before its script
          const json s = workspace::settings(paperboat_cli());
          const std::string theme = s.contains("theme") && s["theme"].is_string() ? s["theme"].get<std::string>() : "";
          if (theme == "light" || theme == "dark") text.insert(at + 5, " data-theme=\"" + theme + "\"");
          // the same way as a shared hub's page is told its own
          if (const int own = scratchpad.port()) text.insert(at + 5, " data-station=\"" + std::to_string(own) + "\"");
        }
      }
    }
    return respond(200, content_type(file), text);
  }));
  server.setCloseOnExec();  // no command keeps the port taken (serve.cpp)
  if (auto [ok, error] = server.listen(); !ok) {
    std::cerr << "error: cannot serve the web app on port " << port << ": " << error << '\n';
    return 1;
  }
  // this server's session, which paperboatd ends when its last window has closed; Julix finds the server there
  static std::atomic<bool> idle = false;
  if (!shared) StationManager::hold_session(port, folder, [] { idle = true; });
  scratchpad.port();  // started before the first page asks for it
  server.start();
  // its own stop. The handler only notes the signal: it may allocate nothing and take no lock (#190)
  static std::atomic<bool> stopped = false;
  static_assert(std::atomic<bool>::is_always_lock_free);
  for (const int sig : {SIGINT, SIGTERM}) std::signal(sig, [](int) { stopped = true; });
  std::cout << "Simplicial web app on http://localhost:" << port << "/  (Ctrl+C stops it)" << std::endl;
  while (!stopped) {
    ProcessRunner::reap_detached();  // the stations it started that were stopped
    if (windows.away_over() && StationManager::session_running()) windows.wait_on();
    windows.forget_silent();
    if (idle.exchange(false)) {  // a person started this server, so it stays; what its pages started goes
      scratchpad.rest();
      for (const int pid : StationManager::session_processes()) ProcessRunner::kill_pid(pid, SIGTERM, 10000);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  // a background install's CLI first (by its pid; it runs in a group of its own, so nothing else ends it), then the
  // server goes, with no waiting on its threads
  ProcessRunner::end_background();
  scratchpad.end();
  std::_Exit(0);
}

}  // namespace paperboat::core
