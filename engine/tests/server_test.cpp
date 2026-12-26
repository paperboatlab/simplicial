// The server's shared live variables (Julix's, julix#44): every Julix window on the computer connects to a
// running station, so each connection's list is kept apart and the page sees them merged; an empty list (a Julix
// Start page, a fresh session) or a closed connection takes away only that connection's. The server writes its record,
// so a Julix running on this computer joins in: the names are ones no session of its has.

#include <cerrno>
#include <chrono>
#include <csignal>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <catch2/catch_test_macros.hpp>
#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXSocket.h>
#include <ixwebsocket/IXWebSocket.h>
#include <nlohmann/json.hpp>

#include "paperboat/core/server.hpp"
#include "paperboat/core/station_manager.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
using json = nlohmann::json;

namespace {

// A socket to the server that keeps the last variables.remote it heard.
struct Client {
  ix::WebSocket ws;
  std::mutex mutex;
  json remote;  // null until one arrives
  bool open = false;
  bool hello = false;  // the station's hello came: its session is there

  explicit Client(int port) {
    ws.setUrl("ws://127.0.0.1:" + std::to_string(port));
    ws.disableAutomaticReconnection();
    ws.setOnMessageCallback([this](const ix::WebSocketMessagePtr& m) {
      std::lock_guard lock(mutex);
      if (m->type == ix::WebSocketMessageType::Open) open = true;
      if (m->type != ix::WebSocketMessageType::Message) return;
      const json msg = json::parse(m->str, nullptr, false);
      if (msg.is_object() && msg.value("type", "") == "variables.remote") remote = msg;
      if (msg.is_object() && msg.value("type", "") == "hello") hello = true;
    });
    ws.start();
    REQUIRE(wait([this] { return open; }));
  }
  ~Client() { ws.stop(); }

  bool wait(const std::function<bool()>& ready) {
    for (int i = 0; i < 1000; ++i) {
      {
        std::lock_guard lock(mutex);
        if (ready()) return true;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
  }
  void set(const json& variables) {
    ws.sendText(json{{"type", "variables.set"}, {"source", "julix"}, {"variables", variables}}.dump());
  }
  // The shared value of `name` once it is `want` (null: once it is gone).
  bool sees(const std::string& name, const json& want) {
    return wait([&] {
      if (!remote.is_object()) return false;
      json got = nullptr;
      for (const auto& v : remote["variables"])
        if (v.value("name", "") == name) got = v["value"];
      return got == want;
    });
  }
};

}  // namespace

TEST_CASE("live variables from several clients are merged; an empty list or a close takes only that client's") {
  ix::initNetSystem();
  static const core::Station station{.engine = "test", .catalog = &rig::catalog()};
  // below the ephemeral range (32768+) and clear of Paperboat's own ports (30471, 513xx, 592xx)
  const int port = 22000 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 900);
  core::Server server(station, port);
  REQUIRE(server.start().empty());
  {
    Client page(port);
    auto julix = std::make_unique<Client>(port);
    julix->set(json::array({{{"name", "server_test_k"}, {"type", "number"}, {"value", 2.5}}}));
    CHECK(page.sees("server_test_k", 2.5));

    // a second Julix with nothing to share, connecting later, leaves k as it is
    Client empty(port);
    empty.set(json::array());
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK(page.sees("server_test_k", 2.5));

    // another with its own: both are shared, and a name in the later list wins
    Client other(port);
    other.set(json::array({{{"name", "server_test_m"}, {"type", "number"}, {"value", 1}},
                           {{"name", "server_test_k"}, {"type", "number"}, {"value", 9}}}));
    CHECK(page.sees("server_test_m", 1));
    CHECK(page.sees("server_test_k", 9));
    other.set(json::array());
    CHECK(page.sees("server_test_m", nullptr));
    CHECK(page.sees("server_test_k", 2.5));

    // a page opened now gets them on connect
    Client late(port);
    CHECK(late.sees("server_test_k", 2.5));

    // the Julix that sent k quits: k goes
    julix.reset();
    CHECK(page.sees("server_test_k", nullptr));
  }
}

namespace {
// A page that reads its handshake and then nothing: its window is frozen, or its computer sleeps.
struct Frozen {
  int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  explicit Frozen(int port) {
    const int small = 4096;
    ::setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &small, sizeof small);
    const timeval ten{10, 0};
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &ten, sizeof ten);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    REQUIRE(::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0);
    const std::string req = "GET / HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) +
                            "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
                            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n";
    REQUIRE(::send(fd, req.data(), req.size(), 0) == static_cast<ssize_t>(req.size()));
    REQUIRE(read_to("\"variables.remote\"").find("\"hello\"") != std::string::npos);  // the last of the handshake
  }
  ~Frozen() { ::close(fd); }
  // What it is sent up to `end` ("" when that never comes).
  std::string read_to(const std::string& end) const {
    std::string in;
    std::string chunk(1 << 16, '\0');
    for (;;) {
      const ssize_t n = ::recv(fd, chunk.data(), chunk.size(), 0);
      if (n < 0 && errno == EINTR) continue;  // a signal: a child of this process has ended
      if (n <= 0) break;
      const std::size_t from = in.size() > end.size() ? in.size() - end.size() : 0;
      in.append(chunk, 0, static_cast<std::size_t>(n));
      if (in.find(end, from) != std::string::npos) return in;
    }
    return {};
  }
};
}  // namespace

// One thread says the shared variables, and what paperboatd says, to every page. It waited for a page that read nothing:
// no other heard more of either, for as long as that page was there.
TEST_CASE("a page that reads nothing keeps no other from Julix's variables, and gets the newest when it reads again") {
  ix::initNetSystem();
  static const core::Station station{.engine = "test", .catalog = &rig::catalog()};
  const int port = 22000 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 900);
  core::Server server(station, port);
  REQUIRE(server.start().empty());
  auto frozen = std::make_unique<Frozen>(port);
  Client page(port), julix(port);
  constexpr int kLists = 200;  // of 100 kB: more than the frozen page's connection holds
  std::jthread sending([&julix] {
    for (int n = 1; n <= kLists; ++n)
      julix.set(
          json::array({{{"name", "server_test_n"}, {"type", "number"}, {"value", n}},
                       {{"name", "server_test_text"}, {"type", "string"}, {"value", std::string(100'000, '.')}}}));
  });
  const bool all = page.sees("server_test_n", kLists);
  CHECK(all);
  if (all) {
    const std::string later = frozen->read_to("\"value\":" + std::to_string(kLists) + "}");
    REQUIRE(!later.empty());
    std::size_t lists = 0;
    for (std::size_t at = 0; (at = later.find("\"variables.remote\"", at)) != std::string::npos; ++at) ++lists;
    CHECK(lists < kLists);  // not each of them: the newest took the place of those that waited
  }
  frozen.reset();
}

namespace {
// What the server answers a raw HTTP GET of `path` ("" when it closed without one).
std::string raw_get(int port, const std::string& path) {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  std::string out;
  if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
    const std::string req =
        "GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\nConnection: close\r\n\r\n";
    (void)::send(fd, req.data(), req.size(), 0);
    char buf[512];
    for (ssize_t n; (n = ::recv(fd, buf, sizeof buf, 0)) > 0;) out.append(buf, static_cast<std::size_t>(n));
  }
  ::close(fd);
  return out;
}
}  // namespace

TEST_CASE("a request or message the station can't take is refused, and the station keeps serving") {
  ix::initNetSystem();
  static const core::Station station{.engine = "test", .catalog = &rig::catalog()};
  const int port = 22000 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 900);
  core::Server server(station, port);
  REQUIRE(server.start().empty());
  // a bad escape in the path (any web page can ask for one: <img src="http://localhost:<port>/%zz">)
  CHECK(raw_get(port, "/%zz").starts_with("HTTP/1.1 404"));
  {
    Client client(port);
    // its session is there before anything is sent: a message before it would go nowhere and prove nothing
    REQUIRE(client.wait([&] { return client.hello; }));
    // fields of the wrong type
    for (const char* bad : {R"({"type": 1})", R"({"type": "input", "key": 2, "down": true})",
                            R"({"type": "toolkit.install", "name": ["x"]})"}) {
      client.ws.sendText(bad);
      // each is taken in turn (without the guard, the first ends the station, and this test binary with it)
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
  }
  Client after(port);  // still there
  CHECK(raw_get(port, "/variables.remote").starts_with("HTTP/1.1 200"));
}

// A send that finds its page gone closes the page's connection, on the sending thread, while the page's own may be about
// to read it by its number. Let go then, the number was the next connection's, and that thread read a new page's request,
// which never arrived (engine/cmake/patch-ixwebsocket.cmake).
TEST_CASE("a closed connection's number is no other's while its thread may still use it") {
  int ends[2];
  REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, ends) == 0);
  const timeval ten{10, 0};
  ::setsockopt(ends[1], SOL_SOCKET, SO_RCVTIMEO, &ten, sizeof ten);
  auto page = std::make_unique<ix::Socket>(ends[0]);
  page->close();
  char byte = 0;
  CHECK(::recv(ends[1], &byte, 1, 0) == 0);  // the other end hears of it at once
  CHECK(page->recv(&byte, 1) < 0);  // and it is read no more
  const int next = ::socket(AF_UNIX, SOCK_STREAM, 0);
  CHECK(next != ends[0]);
  ::close(next);
  page.reset();
  CHECK(::fcntl(ends[0], F_GETFD) == -1);
  ::close(ends[1]);
}

TEST_CASE("a station that can't take its port leaves the record of the station that runs there") {
  ix::initNetSystem();
  static const core::Station station{.engine = "test", .catalog = &rig::catalog()};
  const int port = 23000 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 900);
  const auto record = core::StationManager::runtime_record_path(port);
  // the station that runs there: something listens, and the record is another process's
  const int taken = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in at{};
  at.sin_family = AF_INET;
  at.sin_port = htons(static_cast<uint16_t>(port));
  at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  REQUIRE(::bind(taken, reinterpret_cast<const sockaddr*>(&at), sizeof at) == 0);
  REQUIRE(::listen(taken, 1) == 0);
  core::RunningStation other;
  other.port = port;
  other.pid = ::getppid();
  core::StationManager::register_running_station(other);
  {
    core::Server server(station, port);
    CHECK_FALSE(server.start().empty());
  }
  CHECK(std::filesystem::exists(record));
  ::close(taken);
  {
    core::Server server(station, port);
    REQUIRE(server.start().empty());
  }
  CHECK_FALSE(std::filesystem::exists(record));  // its own goes with it
}

// posix_spawn and a plain fork give a child every descriptor that isn't close-on-exec: a command that outlives the
// station would keep its port taken, and the next station couldn't serve there.
TEST_CASE("a command started while the station serves doesn't hold its port") {
  ix::initNetSystem();
  static const core::Station station{.engine = "test", .catalog = &rig::catalog()};
  const int port = 21000 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 900);
  pid_t child = 0;
  {
    core::Server server(station, port);
    REQUIRE(server.start().empty());
    char sleep[] = "sleep", seconds[] = "30";
    char* argv[] = {sleep, seconds, nullptr};
    char* env[] = {nullptr};
    REQUIRE(::posix_spawnp(&child, "sleep", nullptr, nullptr, argv, env) == 0);
  }  // the station ends, the command goes on

  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  const int reuse = 1;
  ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  CHECK(::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0);
  CHECK(::listen(fd, 1) == 0);
  ::close(fd);
  ::kill(child, SIGKILL);
  ::waitpid(child, nullptr, 0);
}
