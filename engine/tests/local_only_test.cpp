// What only this computer may ask (#136, #173, #174): a station's WebSocket refuses another site's page (its
// Origin), and the page server's routes refuse a name that isn't this computer's (DNS rebinding) and its share
// socket another site's page.

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <catch2/catch_test_macros.hpp>
#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>

#include "paperboat/core/process.hpp"
#include "paperboat/core/server.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace fs = std::filesystem;

namespace {

int test_port() { return 22000 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 900); }

// The status line the server answers a GET of `path` with, asked as `host` ("" when nothing answers).
std::string status_of(int port, const std::string& path, const std::string& host) {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  std::string out;
  if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
    const std::string req = "GET " + path + " HTTP/1.1\r\nHost: " + host + "\r\nConnection: close\r\n\r\n";
    (void)::send(fd, req.data(), req.size(), 0);
    char buf[512];
    for (ssize_t n; (n = ::recv(fd, buf, sizeof buf, 0)) > 0;) out.append(buf, static_cast<std::size_t>(n));
  }
  ::close(fd);
  return out.substr(0, out.find("\r\n"));
}

// A WebSocket to `url` from `origin` ("": no Origin, a program): whether the server answered it (a message came) and
// the code it closed with (0: still open).
struct Opened {
  bool answered = false;
  int closed = 0;
};
Opened open_from(const std::string& url, const std::string& origin) {
  ix::WebSocket ws;
  ws.setUrl(url);
  ws.disableAutomaticReconnection();
  if (!origin.empty()) ws.setExtraHeaders({{"Origin", origin}});
  std::mutex mutex;
  Opened got;
  ws.setOnMessageCallback([&](const ix::WebSocketMessagePtr& m) {
    std::lock_guard lock(mutex);
    if (m->type == ix::WebSocketMessageType::Message) got.answered = true;
    if (m->type == ix::WebSocketMessageType::Close) got.closed = m->closeInfo.code;
  });
  ws.start();
  // an answer, or a close, within 10 s (a station under load builds its hello slowly); then a little longer, for a
  // close that follows an open
  for (int i = 0; i < 1000; ++i) {
    {
      std::lock_guard lock(mutex);
      if (got.answered || got.closed) break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  Opened seen;
  {
    std::lock_guard lock(mutex);
    seen = got;
  }
  ws.stop();  // its own close comes in too: not the server's
  return seen;
}

}  // namespace

TEST_CASE("a station's WebSocket takes a page on this computer or a program, not another site's page") {
  ix::initNetSystem();
  static const core::Station station{.engine = "test", .catalog = &rig::catalog()};
  const int port = test_port();
  core::Server server(station, port);
  REQUIRE(server.start().empty());
  const std::string url = "ws://127.0.0.1:" + std::to_string(port);
  for (const std::string ok : {"", "http://127.0.0.1:30471", "http://localhost:51301", "http://[::1]:8080", "http://localhost"}) {
    INFO(ok);
    const auto got = open_from(url, ok);
    CHECK(got.answered);
    CHECK(got.closed == 0);
  }
  for (const std::string refused : {"https://evil.example", "http://localhost.evil.example", "http://127.0.0.1.evil.example:80", "null", "file://"}) {
    INFO(refused);
    const auto got = open_from(url, refused);
    CHECK_FALSE(got.answered);  // no hello, nor the open flow
    CHECK(got.closed == 4403);
  }
}

#ifdef PAPERBOAT_TEST_CLI
TEST_CASE("the page server answers its routes only to this computer's name, and shares only with this computer") {
  ix::initNetSystem();
  // an app folder of its own: the page (any index.html), and the marks of an engine root
  const fs::path root = fs::temp_directory_path() / ("pb_local_only_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  const int port = test_port();
  const int pid = core::ProcessRunner::run_detached({PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string()},
                                                    root, {{"PAPERBOAT_ROOT", root.string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", "false"}},
                                                    root / "web.log");
  REQUIRE(pid > 0);
  const std::string here = "127.0.0.1:" + std::to_string(port);
  for (int i = 0; i < 100 && status_of(port, "/", here).empty(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));

  for (const std::string ok : {here, "localhost:" + std::to_string(port), "[::1]:" + std::to_string(port)}) {
    INFO(ok);
    CHECK(status_of(port, "/__paperboat/workspace", ok) == "HTTP/1.1 200 OK");
  }
  // a site whose name its DNS rebinds to 127.0.0.1: the browser takes the page server for that site's own
  for (const std::string rebound : {"evil.example:" + std::to_string(port), std::string("localhost.evil.example"), std::string()}) {
    INFO(rebound);
    CHECK(status_of(port, "/__paperboat/workspace", rebound).starts_with("HTTP/1.1 403"));
  }
  CHECK(status_of(port, "/", "evil.example") == "HTTP/1.1 200 OK");  // the page itself is no secret

  const std::string share = "ws://" + here + "/__paperboat/share";
  CHECK(open_from(share, "").closed == 0);  // Julix
  CHECK(open_from(share, "https://evil.example").closed == 4403);

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
}
#endif
