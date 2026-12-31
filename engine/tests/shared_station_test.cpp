// A shared hub's station, run as its own process behind the gateway's token. One person's connection ends in the
// middle of a run that sends a lot (it breaks, they close it, or the gateway drops it when they sign out), many times;
// another person's run starts every time. And two people, as the gateway says who they are, on one flow's run.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0  // macOS: SO_NOSIGPIPE below
#endif

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "paperboat/core/process.hpp"
#include "paperboat/core/station_manager.hpp"
#include "test_port.hpp"

namespace core = paperboat::core;
namespace fs = std::filesystem;
using json = nlohmann::json;
using namespace std::chrono_literals;

namespace {

constexpr const char* kToken = "gateway-test-token";

// A WebSocket to the station as the gateway opens one, by hand: a test has to stop reading it and to break it.
class Wire {
 public:
  // `headers`: more of the gateway's, each ending in CRLF.
  explicit Wire(int port, const std::string& headers = {}) {
    fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    const int small = 16 * 1024;  // a reader that stops is noticed at once
    ::setsockopt(fd_, SOL_SOCKET, SO_RCVBUF, &small, sizeof small);
#ifdef SO_NOSIGPIPE
    const int one = 1;
    ::setsockopt(fd_, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<std::uint16_t>(port));
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) return;
    write("GET / HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) +
          "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
          "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nX-Paperboat-Station-Token: " +
          kToken + "\r\n" + headers + "\r\n");
    std::size_t end = std::string::npos;
    while ((end = in_.find("\r\n\r\n")) == std::string::npos)
      if (!read(5s)) return;
    open_ = in_.starts_with("HTTP/1.1 101");
    in_.erase(0, end + 4);
  }
  Wire(const Wire&) = delete;
  Wire& operator=(const Wire&) = delete;
  ~Wire() { drop(); }

  bool open() const { return open_; }
  void send(const json& message) { frame(0x1, message.dump()); }

  // The next message of one of `types` within `limit`, the others passed over; nullopt for none.
  std::optional<json> next(const std::vector<std::string>& types, std::chrono::milliseconds limit) {
    const auto until = std::chrono::steady_clock::now() + limit;
    for (;;) {
      while (auto message = take()) {
        const std::string type = message->value("type", "");
        for (const auto& want : types)
          if (type == want) return message;
      }
      const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(until - std::chrono::steady_clock::now());
      if (left <= 0ms || !read(left)) return std::nullopt;
    }
  }

  // The network breaks: the station's next read or send finds the connection reset.
  void reset() {
    const linger now{1, 0};
    ::setsockopt(fd_, SOL_SOCKET, SO_LINGER, &now, sizeof now);
    drop();
  }
  // The other side closes it: a close frame, then what is still on the way is read until the station closes too.
  void hang_up() {
    frame(0x8, std::string("\x03\xe8", 2));
    const auto until = std::chrono::steady_clock::now() + 5s;
    while (std::chrono::steady_clock::now() < until && read(1s)) in_.clear();
    drop();
  }
  // What the gateway does when someone signs out: it destroys its end, with no word to the station.
  void drop() {
    if (fd_ >= 0) ::close(fd_);
    fd_ = -1;
  }

 private:
  void write(const std::string& bytes) {
    for (std::size_t at = 0; at < bytes.size();) {
      const ssize_t n = ::send(fd_, bytes.data() + at, bytes.size() - at, MSG_NOSIGNAL);
      if (n <= 0) return;
      at += static_cast<std::size_t>(n);
    }
  }
  bool read(std::chrono::milliseconds limit) {
    pollfd ready{fd_, POLLIN, 0};
    if (::poll(&ready, 1, static_cast<int>(limit.count())) <= 0) return false;
    char buffer[65536];
    const ssize_t n = ::recv(fd_, buffer, sizeof buffer, 0);
    if (n <= 0) return false;
    in_.append(buffer, static_cast<std::size_t>(n));
    return true;
  }
  void frame(int opcode, const std::string& payload) {
    std::string out(1, static_cast<char>(0x80 | opcode));
    if (payload.size() < 126) {
      out += static_cast<char>(0x80 | payload.size());
    } else {
      out += static_cast<char>(0x80 | 127);
      for (int shift = 56; shift >= 0; shift -= 8)
        out += static_cast<char>((static_cast<std::uint64_t>(payload.size()) >> shift) & 0xff);
    }
    out.append(4, '\0');  // the mask a client owes, of zeros: the payload as it is
    write(out + payload);
  }
  // One whole message off what has been read, nullopt until there is one.
  std::optional<json> take() {
    for (;;) {
      if (in_.size() < 2) return std::nullopt;
      const auto byte = [this](std::size_t i) { return static_cast<std::uint8_t>(in_[i]); };
      std::uint64_t size = byte(1) & 0x7f;
      std::size_t head = 2;
      if (size >= 126) {
        const std::size_t bytes = size == 126 ? 2 : 8;
        if (in_.size() < head + bytes) return std::nullopt;
        size = 0;
        for (std::size_t i = 0; i < bytes; ++i) size = size << 8 | byte(head + i);
        head += bytes;
      }
      if (in_.size() < head + size) return std::nullopt;
      const int opcode = byte(0) & 0x0f;
      const bool last = byte(0) & 0x80;
      const std::string payload = in_.substr(head, size);
      in_.erase(0, head + size);
      if (opcode > 0x2) continue;  // close, ping, pong
      text_ += payload;
      if (!last) continue;
      json message = json::parse(text_, nullptr, false);
      text_.clear();
      return message;
    }
  }

  int fd_ = -1;
  bool open_ = false;
  std::string in_, text_;
};

// The solver station as `paperboat share` runs one: a process of its own, its connections only the gateway's. It
// asks git for toolkits' versions; here git is a stand-in that takes a moment and reaches nothing.
struct Station {
  fs::path dir;
  int port = test_port();
  int pid = -1;

  static fs::path fresh() {
    const fs::path at =
        fs::weakly_canonical(fs::temp_directory_path()) / ("pb-shared-station-" + std::to_string(::getpid()));
    fs::remove_all(at);
    fs::create_directories(at);
    return at;
  }
  // `env`: more of its environment, over what it has of its own; `hub`: the folder it is of, a fresh one if not given.
  explicit Station(const std::vector<std::pair<std::string, std::string>>& env = {}, const fs::path& hub = {})
      : dir(hub.empty() ? fresh() : hub) {
    std::ofstream(dir / "git") << "#!/bin/sh\nsleep 0.05\n";
    fs::permissions(dir / "git", fs::perms::owner_all);
    const std::string path = std::getenv("PATH") ? std::getenv("PATH") : "/usr/bin:/bin";
    std::vector<std::pair<std::string, std::string>> all = {
        {"PAPERBOAT_STATION_TOKEN", kToken}, {"PATH", dir.string() + ":" + path}, {"PAPERBOAT_BIN", "false"}};
    for (const auto& given : env) {
      std::erase_if(all, [&](const auto& own) { return own.first == given.first; });
      all.push_back(given);
    }
    pid = core::ProcessRunner::run_detached({PAPERBOAT_SOLVER_STATION, "--port", std::to_string(port)}, dir, all,
                                            dir / "station.log");
    for (int i = 0; i < 200 && !Wire(port).open(); ++i) std::this_thread::sleep_for(50ms);
  }
  ~Station() {
    if (pid > 0) core::ProcessRunner::kill_pid(pid);
    std::error_code ignored;
    fs::remove_all(dir, ignored);
  }
};

// The station's starter graph, from the handshake.
json starter(Wire& wire) {
  const auto load = wire.next({"graph.load"}, 10s);
  return load ? load->value("graph", json()) : json();
}

json run_of(const json& graph, double duration) {
  return {{"type", "graph.run"}, {"graph", graph}, {"settings", {{"duration", duration}, {"dt", 0.001}}}};
}

// One person's run, its connection ended by `end` in the middle of it, 25 times over; the other person's run starts
// and finishes every time.
void next_run_starts_after(void (Wire::*end)()) {
  Station station;
  REQUIRE(station.pid > 0);
  Wire second(station.port);
  REQUIRE(second.open());
  const json graph = starter(second);
  REQUIRE(graph.is_object());

  for (int round = 0; round < 25; ++round) {
    CAPTURE(round);
    {
      Wire first(station.port);
      REQUIRE(first.open());
      REQUIRE(first.next({"graph.load"}, 10s));
      first.send(run_of(graph, 10000));  // no end in a test's time, as fast as it can
      REQUIRE(first.next({"signals", "signal"}, 10s));
      first.send({{"type", "toolkit.versions"}});  // answered from a thread of its own, which sends too
      // every other time they stop reading first, so the run is inside a send when the connection ends
      if (round % 2 == 0) std::this_thread::sleep_for(100ms);
      (first.*end)();
    }
    second.send(run_of(graph, 0.05));
    const auto finished = second.next({"run.finished"}, 10s);
    REQUIRE(finished);
    REQUIRE(finished->value("status", "") == "done");
  }
  CHECK(core::ProcessRunner::is_alive(station.pid));
}

// The gateway's `POST /_paperboat/revoke` (paperboat#777), with `token`; the answer's status.
int revoke(int port, const std::string& session, const std::string& token) {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<std::uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  std::string answer;
  if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
    const std::string body = json{{"sessionId", session}}.dump();
    const std::string request = "POST /_paperboat/revoke HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) +
                                "\r\nX-Paperboat-Station-Token: " + token +
                                "\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(body.size()) +
                                "\r\nConnection: close\r\n\r\n" + body;
    (void)::send(fd, request.data(), request.size(), MSG_NOSIGNAL);
    char buffer[1024];
    const ssize_t n = ::recv(fd, buffer, sizeof buffer, 0);
    if (n > 0) answer.assign(buffer, static_cast<std::size_t>(n));
  }
  ::close(fd);
  return answer.starts_with("HTTP/1.1 ") ? std::atoi(answer.c_str() + 9) : 0;
}

std::string person(const std::string& session, const std::string& name, int color) {
  return "X-Paperboat-Session-Id: " + session + "\r\nX-Paperboat-Person-Name: " + name +
         "\r\nX-Paperboat-Person-Color: " + std::to_string(color) + "\r\n";
}

}  // namespace

namespace {

// What a station hears of paperboatd: its control socket, with one listener, told what a test says.
class Daemon {
 public:
  explicit Daemon(const fs::path& run) {
    fs::create_directories(run);
    const std::string at = (run / "control.sock").string();
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    REQUIRE(at.size() < sizeof addr.sun_path);
    std::strncpy(addr.sun_path, at.c_str(), sizeof addr.sun_path - 1);
    fd_ = ::socket(AF_UNIX, SOCK_STREAM, 0);
    REQUIRE(::bind(fd_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0);
    REQUIRE(::listen(fd_, 8) == 0);
  }
  Daemon(const Daemon&) = delete;
  Daemon& operator=(const Daemon&) = delete;
  ~Daemon() {
    if (listener_ >= 0) ::close(listener_);
    for (const int other : others_) ::close(other);
    ::close(fd_);
  }
  bool heard() {  // the station asked for the news; what else connects (its entry in the list of what runs) is left
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < until) {
      pollfd ready{fd_, POLLIN, 0};
      if (::poll(&ready, 1, 100) <= 0) continue;
      const int at = ::accept(fd_, nullptr, nullptr);
      if (at < 0) return false;
      char buffer[256] = {};
      pollfd said{at, POLLIN, 0};
      if (::poll(&said, 1, 1000) > 0 && ::recv(at, buffer, sizeof buffer - 1, 0) > 0 &&
          std::string_view(buffer).find("subscribe") != std::string_view::npos) {
        listener_ = at;
        return true;
      }
      others_.push_back(at);
    }
    return false;
  }
  void say(const json& event) const {
    const std::string line = event.dump() + "\n";
    REQUIRE(::send(listener_, line.data(), line.size(), MSG_NOSIGNAL) == static_cast<ssize_t>(line.size()));
  }

 private:
  int fd_ = -1, listener_ = -1;
  std::vector<int> others_;
};

// The host of a station whose hub is `hub`: its Paperboat, beside the hub, with a toolkit of each kind. `lists`: it says
// what a guest may be told of (`paperboat list --guest`), else it is 0.15.1, which answers in these words, with 2.
struct Host {
  fs::path hub = Station::fresh(), dir = hub.string() + "-host";
  json toolkits = json::array(), rows = json::array();

  explicit Host(bool lists) {
    fs::remove_all(dir);
    fs::create_directories(dir / "app" / "engine" / "toolkit");
    std::ofstream(dir / "app" / "commands.toml") << "";
    toolkit("control", true, true);
    toolkit("meshop", true, false);
    toolkit("bench", true, true);
    toolkit("thesis", false, true);
    toolkit("private-index", false, false);
    toolkit("in-hub-toml", false, true);
    toolkit("in-a-subsystem", false, true);
    rows.push_back({{"id", "runtime:julia"}, {"kind", "runtime"}, {"installed", true}});
    fs::create_directories(hub / ".paperboat");
    std::ofstream(hub / ".paperboat" / "hub.toml") << "[packages]\nin-hub-toml = \"^1.0\"\n";
    fs::create_directories(hub / "parts");
    std::ofstream(hub / "parts" / "arm.pss") << json{{"toolkits", json::array({{{"name", "in-a-subsystem"}}})}};
    std::ofstream(dir / "no-command.json") << R"({
  "error": "no command 'list' · paperboat help lists them",
  "msg": "paperboat.msg.no-command"
}
)";
    std::ofstream(dir / "paperboat")
        << "#!/bin/sh\ncase \"$*\" in\n  \"toolkit list --json\") echo '" << toolkits.dump() << "' ;;\n"
        << (lists ? "  \"list --guest " + hub.string() + " --json\") echo '" + rows.dump() + "' ;;\n" : "")
        << "  *) cat '" << (dir / "no-command.json").string() << "'; exit 2 ;;\nesac\n";
    fs::permissions(dir / "paperboat", fs::perms::owner_all);
  }
  Host(const Host&) = delete;
  Host& operator=(const Host&) = delete;
  ~Host() {
    std::error_code ignored;
    fs::remove_all(dir, ignored);
  }
  std::vector<std::pair<std::string, std::string>> env() const {
    return {{"PAPERBOAT_BIN", (dir / "paperboat").string()},
            {"PAPERBOAT_ROOT", (dir / "app").string()},
            {"PAPERBOAT_RUNTIME_DIR", (dir / "run").string()}};
  }

 private:
  // `told`: Paperboat has it in a guest's list, a row for its package as for any that brings one thing
  void toolkit(const std::string& name, bool told, bool installed) {
    toolkits.push_back({{"name", name}, {"kind", "optional"}, {"repo", ""}, {"commits", json::object()}});
    if (told)
      rows.push_back({{"id", "package:" + name}, {"kind", "package"}, {"package", name}, {"installed", installed}});
    if (!installed) return;
    fs::create_directories(dir / "app" / "engine" / "toolkit" / name);
    std::ofstream(dir / "app" / "engine" / "toolkit" / name / "toolkit.toml") << "version = \"1.2.3\"\n";
  }
};

std::vector<std::string> names(const json& toolkits) {
  std::vector<std::string> out;
  for (const auto& t : toolkits)
    if (!t.value("builtin", false)) out.push_back(t.value("name", ""));
  std::ranges::sort(out);
  return out;
}

}  // namespace

TEST_CASE("a shared station's people hear of Paperboat's toolkits, the hub's own and those its files ask for") {
  const Host host(true);
  Daemon daemon(host.dir / "run");
  Station station(host.env(), host.hub);
  REQUIRE(station.pid > 0);
  Wire ada(station.port);
  REQUIRE(ada.open());
  const std::vector<std::string> all = {"bench", "control", "in-a-subsystem", "in-hub-toml", "meshop"};
  const auto hello = ada.next({"hello"}, 10s);
  REQUIRE(hello);
  CHECK(names(hello->at("toolkits")) == all);
  ada.send({{"type", "toolkit.versions"}});
  const auto versions = ada.next({"toolkits.status"}, 10s);
  REQUIRE(versions);
  CHECK(names(versions->at("toolkits")) == all);

  // The host changes things: what isn't the guests' to hear of is passed over in silence
  REQUIRE(daemon.heard());
  const auto changed = [](const char* how, const std::vector<std::string>& toolkits) {
    json event = {{"event", "packages.changed"},
                  {"from", "launcher"},
                  {"added", json::array()},
                  {"removed", json::array()},
                  {"packages", json::array()}};
    for (const auto& name : toolkits) {
      event[how].push_back({{"kind", "toolkit"}, {"name", name}, {"version", "1.2.3"}});
      event["packages"].push_back({{"name", name}, {"version", "1.2.3"}, {"was", "1.2.2"}});
    }
    return event;
  };
  daemon.say(changed("added", {"thesis"}));
  daemon.say(changed("removed", {"private-index"}));
  daemon.say(changed("added", {"thesis", "control"}));
  const auto news = ada.next({"toolkits.status"}, 15s);
  REQUIRE(news);
  const json control = {{"kind", "toolkit"}, {"name", "control"}, {"version", "1.2.3"}};
  CHECK(
      news->at("changed") ==
      json{{"added", json::array({control})}, {"removed", json::array()}, {"package", nullptr}, {"from", "launcher"}});
  CHECK(names(news->at("toolkits")) == all);
  daemon.say(changed("removed", {"bench"}));
  const auto bench = ada.next({"toolkits.status"}, 15s);
  REQUIRE(bench);
  CHECK(bench->at("changed").at("package") == json{{"name", "bench"}, {"version", "1.2.3"}, {"was", "1.2.2"}});

  // and of its engine: how a runtime of Paperboat's does, not why, nor what it ran for
  const std::string secret = "/home/ada/thesis";
  daemon.say({{"event", "packages.native_only"},
              {"runtime", "julia@1.11.9"},
              {"project", secret},
              {"packages", json::array({"Thesis"})},
              {"message", "Thesis was added"}});
  daemon.say({{"event", "runtime.pulling"}, {"runtime", "fortran@1.0"}});
  daemon.say({{"event", "runtime.pull_failed"}, {"runtime", "julia@1.11.9"}, {"error", secret}});
  daemon.say({{"event", "engine.start_failed"}, {"engine", "podman"}, {"machine", "ada"}, {"error", secret}});
  const auto pull = ada.next({"engine.event"}, 10s), start = ada.next({"engine.event"}, 10s);
  REQUIRE((pull && start));
  CHECK(pull->at("event") == json{{"event", "runtime.pull_failed"}, {"runtime", "julia@1.11.9"}});
  CHECK(start->at("event") == json{{"event", "engine.start_failed"}, {"engine", "podman"}});
}

TEST_CASE("with a Paperboat that has no list, a shared station's people hear of its runtimes and the hub's toolkits") {
  const Host host(false);
  Daemon daemon(host.dir / "run");
  Station station(host.env(), host.hub);
  REQUIRE(station.pid > 0);
  Wire ada(station.port);
  REQUIRE(ada.open());
  const auto hello = ada.next({"hello"}, 10s);
  REQUIRE(hello);
  CHECK(names(hello->at("toolkits")) == std::vector<std::string>{"in-a-subsystem", "in-hub-toml"});
  CHECK(hello->at("toolkits").at(0).at("builtin") == true);

  // a runtime that ships with Paperboat is told of, one the host made isn't
  ada.send({{"type", "toolkit.versions"}});  // answered, she is one of those the news goes to
  REQUIRE(ada.next({"toolkits.status"}, 10s));
  REQUIRE(daemon.heard());
  daemon.say({{"event", "runtime.pulling"}, {"runtime", "fortran@1.0"}});
  daemon.say(
      {{"event", "runtime.pulling"}, {"runtime", "julia@1.11.9"}, {"backend", "podman"}, {"project", "/home/ada"}});
  const auto pull = ada.next({"engine.event"}, 10s);
  REQUIRE(pull);
  CHECK(pull->at("event") == json{{"event", "runtime.pulling"}, {"runtime", "julia@1.11.9"}, {"backend", "podman"}});
}

TEST_CASE("a shared station's people see one run, and signing out ends it") {
  Station station;
  REQUIRE(station.pid > 0);
  Wire ada(station.port, person("s-ada", "Ada%20L", 1)), bo(station.port, person("s-bo", "Bo", 2));
  REQUIRE((ada.open() && bo.open()));
  const json graph = starter(ada);
  for (Wire* wire : {&ada, &bo}) wire->send({{"type", "flow.watch"}, {"flow", "swing.psf"}});
  json run = run_of(graph, 10000);
  run["flow_file"] = "swing.psf";
  run["settings"]["speed"] = 1;
  std::this_thread::sleep_for(200ms);  // Bo's flow.watch is heard first: a socket each
  ada.send(run);

  const auto started = bo.next({"run.started"}, 10s);
  REQUIRE(started);
  CHECK(started->at("by").at("name") == "Ada L");
  CHECK(started->at("by").at("color") == 1);
  CHECK(started->dump().find("s-ada") == std::string::npos);  // a session is the gateway's to know
  REQUIRE(bo.next({"signals", "signal"}, 10s));

  ada.drop();  // a lost network: the run goes on
  REQUIRE(bo.next({"signals", "signal"}, 10s));
  CHECK(revoke(station.port, "s-ada", "wrong") == 403);
  CHECK(revoke(station.port, "s-ada", kToken) == 200);
  const auto finished = bo.next({"run.finished"}, 10s);  // well within the 30 s a lost connection has
  REQUIRE(finished);
  CHECK(finished->at("status") == "cancelled");
  CHECK(core::ProcessRunner::is_alive(station.pid));
}

TEST_CASE("a shared station's next run starts after a connection breaks in the middle of a run") {
  next_run_starts_after(&Wire::reset);
}

TEST_CASE("a shared station's next run starts after the other side closes in the middle of a run") {
  next_run_starts_after(&Wire::hang_up);
}

TEST_CASE("a shared station's next run starts after someone signs out in the middle of a run") {
  next_run_starts_after(&Wire::drop);
}
