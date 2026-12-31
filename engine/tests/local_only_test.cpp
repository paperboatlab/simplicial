// What only this computer may ask (#136, #173, #174): a station's WebSocket refuses another site's page (its
// Origin), and the page server's routes refuse a name that isn't this computer's (DNS rebinding) and its share
// socket another site's page.

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <catch2/catch_test_macros.hpp>
#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>
#include <nlohmann/json.hpp>

#include "paperboat/core/process.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/write_failure.hpp"
#include "rig.hpp"
#include "test_port.hpp"

namespace core = paperboat::core;
namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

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

// The whole answer (status line, headers, body) to `method path` from this computer's page (its own header).
std::string answer_of(int port, const std::string& method, const std::string& path, const std::string& body = "") {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  std::string out;
  if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
    const std::string req = method + " " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) +
                            "\r\nX-Paperboat-Page: 1\r\nContent-Length: " + std::to_string(body.size()) +
                            "\r\nConnection: close\r\n\r\n" + body;
    (void)::send(fd, req.data(), req.size(), 0);
    char buf[4096];
    for (ssize_t n; (n = ::recv(fd, buf, sizeof buf, 0)) > 0;) out.append(buf, static_cast<std::size_t>(n));
  }
  ::close(fd);
  return out;
}

// The whole answer to a GET of `path` with these `headers` (each "Name: value\r\n"), asked as this computer's own name.
// `keeps`: by a client that keeps its connections, so it asks for no close.
std::string get_with(int port, const std::string& path, const std::string& headers, bool keeps = false) {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  std::string out;
  if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
    const std::string req = "GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\n" + headers +
                            (keeps ? "\r\n" : "Connection: close\r\n\r\n");
    (void)::send(fd, req.data(), req.size(), 0);
    char buf[4096];
    for (ssize_t n; (n = ::recv(fd, buf, sizeof buf, 0)) > 0;) out.append(buf, static_cast<std::size_t>(n));
  }
  ::close(fd);
  return out;
}

// Whether an answer's headers say that its connection closes (#712).
bool says_close(const std::string& answer) {
  return answer.substr(0, answer.find("\r\n\r\n") + 2).find("\r\nConnection: close\r\n") != std::string::npos;
}

// What paperboat's `app open` does to wait for the server (start_session's listening()): connects to the port and
// closes it, asking nothing.
bool connects(int port) {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  const bool ok = ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
  ::close(fd);
  return ok;
}

// A WebSocket to `url` from `origin` ("": no Origin, a program), asking by the name `host` ("": the url's): whether
// the server answered it (a message came) and the code it closed with (0: still open).
struct Opened {
  bool answered = false;
  int closed = 0;
};
Opened open_from(const std::string& url, const std::string& origin, const std::string& host = "") {
  ix::WebSocket ws;
  ws.setUrl(url);
  ws.disableAutomaticReconnection();
  ix::WebSocketHttpHeaders headers;
  if (!origin.empty()) headers["Origin"] = origin;
  if (!host.empty()) headers["Host"] = host;
  ws.setExtraHeaders(headers);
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
  for (const std::string ok :
       {"", "http://127.0.0.1:30471", "http://localhost:51301", "http://[::1]:8080", "http://localhost"}) {
    INFO(ok);
    const auto got = open_from(url, ok);
    CHECK(got.answered);
    CHECK(got.closed == 0);
  }
  for (const std::string refused : {"https://evil.example", "http://localhost.evil.example",
                                    "http://127.0.0.1.evil.example:80", "null", "file://"}) {
    INFO(refused);
    const auto got = open_from(url, refused);
    CHECK_FALSE(got.answered);  // no hello, nor the open flow
    CHECK(got.closed == 4403);
  }
  // nor by another site's name that its DNS rebinds to 127.0.0.1 (the browser then sends that site's origin as its own)
  const auto rebound = open_from(url, "", "evil.example:" + std::to_string(port));
  CHECK_FALSE(rebound.answered);
  CHECK(rebound.closed == 4403);

  // its HTTP routes likewise: the live variables, its page's bridge
  const std::string here = "127.0.0.1:" + std::to_string(port);
  for (const std::string route : {"/variables.remote", "/paperboat/station.js"}) {
    INFO(route);
    CHECK(status_of(port, route, here) == "HTTP/1.1 200 OK");
    CHECK(status_of(port, route, "evil.example:" + std::to_string(port)).starts_with("HTTP/1.1 403"));
  }
}

// A server gives each connection one answer and closes it. The answer says so: a client that keeps its connections
// (Node's default agent) else sends its next request on the closing one, and now and then loses it (#712).
TEST_CASE("every answer of a station says that its connection closes") {
  ix::initNetSystem();
  static const core::Station station{.engine = "test", .catalog = &rig::catalog()};
  const int port = test_port();
  core::Server server(station, port);
  REQUIRE(server.start().empty());
  for (const std::string path : {"/variables.remote", "/paperboat/station.js", "/nothing-here"}) {
    INFO(path);
    CHECK(says_close(get_with(port, path, "", /*keeps=*/true)));
  }
  // a refusal too
  const std::string refused = get_with(port, "/variables.remote", "X-Paperboat-Server: another\r\n", /*keeps=*/true);
  CHECK(refused.starts_with("HTTP/1.1 409"));
  CHECK(says_close(refused));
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
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string()}, root,
      {{"PAPERBOAT_ROOT", root.string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", "false"}},
      root / "web.log");
  REQUIRE(pid > 0);
  const std::string here = "127.0.0.1:" + std::to_string(port);
  for (int i = 0; i < 100 && status_of(port, "/", here).empty(); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

  // every route: what each one answers this computer's names, and a 403 to another site's name that its DNS rebinds
  // to 127.0.0.1 (the browser takes the page server for that site's own, and lets the site read what it answers)
  const std::vector<std::string> routes = {"/",
                                           "/index.html",
                                           "/__paperboat/variables.remote",
                                           "/__paperboat/status",
                                           "/__paperboat/stations",
                                           "/__paperboat/toolkits",
                                           "/__paperboat/workspace",
                                           "/__paperboat/recent",
                                           "/__paperboat/settings",
                                           "/__paperboat/settings/events",
                                           "/__paperboat/hubs",
                                           "/__paperboat/list",
                                           "/__paperboat/examples",
                                           "/__paperboat/station/log?port=1",
                                           "/__paperboat/station/find?name=x",
                                           "/__paperboat/hub/files?folder=" + root.string(),
                                           "/__paperboat/hub/apps",
                                           "/__paperboat/hub/sessions",
                                           "/__paperboat/app/reopen",
                                           "/__paperboat/package/check",
                                           "/__paperboat/package/install",
                                           "/__paperboat/package/make",
                                           "/__paperboat/package/pack",
                                           "/__paperboat/subsystems"};
  for (const auto& route : routes) {
    INFO(route);
    for (const std::string& ok : {here, "localhost:" + std::to_string(port), "[::1]:" + std::to_string(port)})
      CHECK_FALSE(status_of(port, route, ok).starts_with("HTTP/1.1 403"));
    for (const std::string& rebound :
         {"evil.example:" + std::to_string(port), std::string("localhost.evil.example"), std::string()})
      CHECK(status_of(port, route, rebound).starts_with("HTTP/1.1 403"));
    CHECK(says_close(get_with(port, route, "", /*keeps=*/true)));  // and each answer says so (#712)
  }

  const std::string share = "ws://" + here + "/__paperboat/share";
  CHECK(open_from(share, "").closed == 0);  // Julix
  CHECK(open_from(share, "https://evil.example").closed == 4403);
  CHECK(open_from(share, "", "evil.example:" + std::to_string(port)).closed == 4403);

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
}

TEST_CASE("the docs beside the page are files: a missing one is a 404, not the app's page") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_docs_files_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist" / "docs" / "reader");
  fs::create_directories(root / "engine" / "toolkit");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "web" / "dist" / "docs" / "reader" / "contents.json") << "{}";
  const int port = test_port();
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string()}, root,
      {{"PAPERBOAT_ROOT", root.string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", "false"}},
      root / "web.log");
  REQUIRE(pid > 0);
  const std::string here = "127.0.0.1:" + std::to_string(port);
  for (int i = 0; i < 100 && status_of(port, "/", here).empty(); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

  CHECK(status_of(port, "/docs/reader/contents.json", here).starts_with("HTTP/1.1 200"));
  CHECK(status_of(port, "/docs/reader/help.json", here).starts_with("HTTP/1.1 404"));
  CHECK(status_of(port, "/docs/", here).starts_with("HTTP/1.1 404"));
  CHECK(status_of(port, "/a/route/of/the/app", here).starts_with("HTTP/1.1 200"));

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
}

// `simplicial <path>.pst` (web start --open): the first load of the page by a browser is sent to the package's page, once.
// What the server is asked before that is not the window: paperboat's `app open` waits by connecting to the port, a
// script by a GET of `/` that says no Accept or `*/*`, and none of them spends the one redirect.
TEST_CASE(
    "a package named on the command line takes the first page load of a browser, whatever probed the server first") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_launch_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  fs::create_directories(root / "stations");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "stations" / "x y.pst") << "a package";
  const int port = test_port();
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string(), "--open",
       (root / "stations" / "x y.pst").string()},
      root, {{"PAPERBOAT_ROOT", root.string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", "false"}},
      root / "web.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && !connects(port); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  REQUIRE(connects(port));

  const std::string browser = "Accept: text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8\r\n";
  // the probes first: a connect that asks nothing, a GET with no Accept (curl, a readiness loop), `*/*` (fetch), JSON
  const std::string plain = get_with(port, "/", "");
  CHECK(plain.starts_with("HTTP/1.1 200"));
  CHECK(get_with(port, "/", "Accept: */*\r\n").starts_with("HTTP/1.1 200"));
  CHECK(get_with(port, "/", "Accept: application/json\r\n").starts_with("HTTP/1.1 200"));
  CHECK(get_with(port, "/__paperboat/workspace", "X-Paperboat-Page: 1\r\n" + browser).starts_with("HTTP/1.1 200"));
  CHECK(get_with(port, "/?a=1", browser).starts_with("HTTP/1.1 200"));  // not the plain address
  // then the window's load: sent to the package, as the address a window on a file has (its path in the folder)
  const std::string first = get_with(port, "/", browser);
  CHECK(first.starts_with("HTTP/1.1 302"));
  CHECK(first.find("Location: /?open=%3Astations/x%20y.pst\r\n") != std::string::npos);
  // once: a window opened or reloaded later is the page's own
  CHECK(get_with(port, "/", browser).starts_with("HTTP/1.1 200"));

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
}

// A copy of an example inside a hub (`paperboat example copy --open`) gets a server started on the copy, whose window is
// the hub's: the first page load is told the copy's folder, with a slash, as it is told a file (web/src/App.tsx).
TEST_CASE("a copy of an example inside a hub takes the first page load to its folder, and no other folder does") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_copy_in_hub_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  fs::create_directories(root / "hub" / "mine" / "a copy");
  fs::create_directories(root / "hub" / "notes");
  fs::create_directories(root / "hub" / ".paperboat");
  std::ofstream(root / "hub" / ".paperboat" / "hub.toml") << "id = \"lab\"\nname = \"Lab\"\n";
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "hub" / "mine" / "a copy" / "example.toml") << "name = \"Lab\"\n";
  const fs::path cli = root.string() + "-paperboat";  // not in a folder it serves
  std::ofstream(cli) << "#!/bin/sh\nexit 1\n";
  fs::permissions(cli, fs::perms::owner_all);
  const std::string browser = "Accept: text/html\r\n";
  const auto first_load = [&](const fs::path& folder) {
    const int port = test_port();
    const int pid = core::ProcessRunner::run_detached(
        {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", folder.string()}, root,
        {{"PAPERBOAT_ROOT", root.string()},
         {"PAPERBOAT_NO_SCRATCHPAD", "1"},
         {"PAPERBOAT_BIN", cli.string()},
         {"PAPERBOAT_HOME", (root / "home").string()},
         {"PAPERBOAT_RUNTIME_DIR", (root / "run").string()}},
        root / "web.log");
    REQUIRE(pid > 0);
    for (int i = 0; i < 100 && !connects(port); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    REQUIRE(connects(port));
    const std::string first = get_with(port, "/", browser);
    const std::string again = get_with(port, "/", browser);
    CHECK(again.starts_with("HTTP/1.1 200"));  // once
    core::ProcessRunner::kill_pid(pid);
    return first;
  };

  const std::string copy = first_load(root / "hub" / "mine" / "a copy");
  CHECK(copy.starts_with("HTTP/1.1 302"));
  CHECK(copy.find("Location: /?open=%3Amine/a%20copy/\r\n") != std::string::npos);
  CHECK(first_load(root / "hub" / "notes").starts_with("HTTP/1.1 200"));  // a folder of the hub that is no example
  std::ofstream(root / "hub" / "example.toml") << "name = \"Lab\"\n";
  CHECK(first_load(root / "hub").starts_with("HTTP/1.1 200"));  // a hub that is an example: its window is the hub's

  fs::remove_all(root);
  fs::remove(cli);
}

TEST_CASE("web start --daemon says when what it started refused --open, and succeeds once the page is served") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_daemon_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "x.pst") << "a package";
  std::ofstream(root / "x.psf") << "{}";
  const int port = test_port();
  const auto start = [&](const std::string& open, const std::string& host = "127.0.0.1") {
    return core::ProcessRunner::run_sync(
        {PAPERBOAT_TEST_CLI, "web", "start", "--daemon", "--port", std::to_string(port), "--host", host, "--folder",
         root.string(), "--open", (root / open).string()},
        root,
        {{"PAPERBOAT_ROOT", root.string()},
         {"PAPERBOAT_RUNTIME_DIR", (root / "run").string()},
         {"PAPERBOAT_NO_SCRATCHPAD", "1"},
         {"PAPERBOAT_BIN", "false"}},
        std::chrono::seconds(60));
  };
  for (int again = 0; again < 2; ++again) {  // the log goes on from the last one: only this start's words
    const auto refused = start("x.psf");
    CHECK(refused.exit_code == 1);
    CHECK(refused.stderr_text ==
          "error: " + (root / "x.psf").string() + " is not a station package (.pst) in " + root.string() + "\n");
    CHECK(refused.stdout_text.find("in the background") == std::string::npos);
    CHECK_FALSE(connects(port));
  }
  const auto up = start("x.pst");
  CHECK(up.exit_code == 0);
  CHECK(connects(port));
  const auto end = [](const std::string& said) {
    const auto at = said.find("(PID ");
    REQUIRE(at != std::string::npos);
    core::ProcessRunner::kill_pid(std::stoi(said.substr(at + 5)));
  };
  end(up.stdout_text);
#ifdef __linux__  // where all of 127/8 is this computer's: an address that isn't 127.0.0.1 is served as soon as it is
  const auto before = std::chrono::steady_clock::now();
  const auto other = start("x.pst", "127.0.0.2");
  CHECK(other.exit_code == 0);
  CHECK(std::chrono::steady_clock::now() - before < std::chrono::seconds(10));  // not the whole wait for it (15 s)
  end(other.stdout_text);
#endif
  fs::remove_all(root);
}

// `paperboat open <folder>` and `open <file.pst>` serve as `simplicial` does with them (bin/simplicial): the app server
// in that folder, the package's page on the first load. A server already there is never stopped for it.
TEST_CASE("open serves a folder or a station package as simplicial does, and takes no server's port") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_open_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  fs::create_directories(root / "lab" / "stations");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "lab" / "stations" / "x.pst") << "a package";
  const std::vector<std::pair<std::string, std::string>> env = {{"PAPERBOAT_ROOT", root.string()},
                                                                {"PAPERBOAT_NO_SCRATCHPAD", "1"},
                                                                {"PAPERBOAT_BIN", "false"},
                                                                {"PAPERBOAT_HOME", (root / "home").string()},
                                                                {"PAPERBOAT_RUNTIME_DIR", (root / "run").string()}};
  const auto open = [&](const std::string& what, int port) {
    const int pid = core::ProcessRunner::run_detached(
        {PAPERBOAT_TEST_CLI, "open", what, "--port", std::to_string(port)}, root, env, root / "web.log");
    for (int i = 0; i < 100 && !connects(port); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    return pid;
  };
  const std::string browser = "Accept: text/html\r\n";

  const int port = test_port();
  const int folder = open("lab", port);  // as typed: a folder's name from where one is
  REQUIRE(folder > 0);
  REQUIRE(connects(port));
  CHECK(get_with(port, "/", browser).starts_with("HTTP/1.1 200"));
  CHECK(answer_of(port, "GET", "/__paperboat/workspace").find((fs::canonical(root) / "lab").string()) !=
        std::string::npos);

  // a second open asked for that port is refused, and the first server still answers
  const auto second = core::ProcessRunner::run_sync({PAPERBOAT_TEST_CLI, "open", "lab", "--port", std::to_string(port)},
                                                    root, env, std::chrono::seconds(30));
  CHECK(second.exit_code == 1);
  CHECK(second.stderr_text.find("in use") != std::string::npos);
  CHECK(get_with(port, "/", browser).starts_with("HTTP/1.1 200"));
  core::ProcessRunner::kill_pid(folder);

  const int other = port + 1;
  const int package = open("lab/stations/x.pst", other);
  REQUIRE(package > 0);
  REQUIRE(connects(other));
  const std::string first = get_with(other, "/", browser);
  CHECK(first.starts_with("HTTP/1.1 302"));
  CHECK(first.find("Location: /?open=%3Ax.pst\r\n") != std::string::npos);
  core::ProcessRunner::kill_pid(package);
  fs::remove_all(root);
}

// `paperboat open <flow>.psf`: a window on the flow in the Simplicial `paperboat app open` runs on its hub or folder
// (started when none does, none stopped), as a file picked in the hub tree opens; the page starts its station, which the
// command counts as a start the person asked for.
TEST_CASE("open puts a window on a flow in the Simplicial of its hub, and says where") {
  const fs::path base = fs::temp_directory_path() / ("pb_open_flow_" + std::to_string(::getpid()));
  fs::remove_all(base);
  const fs::path hub = base / "hub", station = hub / "stations" / "probe";
  fs::create_directories(hub / ".paperboat");
  fs::create_directories(hub / "flows");
  fs::create_directories(station);
  std::ofstream(hub / ".paperboat" / "hub.toml") << "";
  std::ofstream(station / "station.toml") << "[station]\nformat = 0\nname = \"probe\"\nlanguage = \"python\"\n"
                                             "run = \"server.py\"\n";
  std::ofstream(station / "server.py") << "\n";
  std::ofstream(hub / "flows" / "step 1.psf")
      << R"({"paperboat":1,"station":{"name":"probe","path":"../stations/probe"},"flow":{"nodes":[],"edges":[]}})";
  const fs::path cli = base / "paperboat", launcher = base / "launcher", said = base / "said", window = base / "window";
  std::ofstream(cli) << "#!/bin/sh\necho \"$*\" >> " << said.string()
                     << "\n[ \"$1 $2 $3\" = \"app open simplicial\" ] || exit 1\n"
                        "echo '{\"url\":\"http://127.0.0.1:30999/\"}'\n";
  std::ofstream(launcher) << "#!/bin/sh\nprintf '%s\\n' \"$@\" > " << window.string() << ".part && mv "
                          << window.string() << ".part " << window.string() << '\n';
  fs::permissions(cli, fs::perms::owner_all);
  fs::permissions(launcher, fs::perms::owner_all);

  const auto ran = core::ProcessRunner::run_sync({PAPERBOAT_TEST_CLI, "open", "flows/step 1.psf"}, hub,
                                                 {{"PAPERBOAT_BIN", cli.string()},
                                                  {"PAPERBOAT_LAUNCHER", launcher.string()},
                                                  {"PAPERBOAT_HOME", (base / "home").string()},
                                                  {"PAPERBOAT_RUNTIME_DIR", (base / "run").string()}},
                                                 std::chrono::seconds(60));
  INFO(ran.stdout_text << ran.stderr_text);
  const std::string url = "http://127.0.0.1:30999/?open=%3Aflows/step%201.psf";
  CHECK(ran.exit_code == 0);
  CHECK(ran.stdout_text.find(url) != std::string::npos);
  for (int i = 0; i < 100 && !fs::exists(window); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  const auto text = [](const fs::path& file) {
    std::ifstream in(file);
    return std::string(std::istreambuf_iterator<char>(in), {});
  };
  CHECK(text(window) == "--open\n" + url + "\n--title\nSimplicial\n");
  // the CLI was asked for the hub's Simplicial and nothing else: nothing is stopped or replaced
  CHECK(text(said).find("app open simplicial " + fs::canonical(hub).string() + " --no-open --json\n") !=
        std::string::npos);
  CHECK(text(said).find("stop") == std::string::npos);
  CHECK(text(base / "home" / "simplicial-started.json").find(fs::canonical(station).string()) != std::string::npos);
  fs::remove_all(base);
}

// The hub's other apps (paperboat-ui#129, simplicial#223): the installed apps and what runs, as the CLI lists them,
// and another app's page at a file of the hub tree (`app open <app> <root> --no-open`, `?open=` the file's path).
TEST_CASE("the page server lists the CLI's apps and sessions, and opens a file of the folder in another app") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_hub_apps_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  fs::create_directories(root / "ws" / "notes");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "ws" / "notes" / "step 1.md") << "# Step\n";
  const fs::path cli = root.string() + "-paperboat";  // not in the folder it serves
  const fs::path said = root / "said";
  std::ofstream(cli)
      << "#!/bin/sh\necho \"$*\" >> " << said.string() << "\ncase \"$1 $2\" in\n"
      << "  \"app list\") echo '[{\"name\":\"malachite\",\"label\":\"Malachite\",\"opens\":[\"md\"],\"installed\":{}}]' ;;\n"
      << "  \"session list\") echo '[{\"id\":\"malachite-1\",\"app\":\"malachite\",\"url\":\"http://127.0.0.1:30474/\",\"project\":\"/w\"}]' ;;\n"
      << "  \"app open\") [ \"$3\" = malachite ] && echo '{\"url\":\"http://127.0.0.1:30474\"}' ;;\n"
      << "  *) exit 1 ;;\nesac\n";
  fs::permissions(cli, fs::perms::owner_all);
  const int port = test_port();
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string()}, root,
      {{"PAPERBOAT_ROOT", root.string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", cli.string()}},
      root / "web.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && status_of(port, "/", "127.0.0.1:" + std::to_string(port)).empty(); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

  CHECK(answer_of(port, "GET", "/__paperboat/hub/apps").find(R"("name":"malachite")") != std::string::npos);
  CHECK(answer_of(port, "GET", "/__paperboat/hub/sessions").find(R"("project":"/w")") != std::string::npos);
  const std::string folder = "folder=" + (root / "ws").string();
  const std::string opened =
      answer_of(port, "POST", "/__paperboat/hub/open?" + folder + "&path=notes%2Fstep%201.md&app=malachite");
  CHECK(opened.starts_with("HTTP/1.1 200"));
  CHECK(opened.find(R"({"url":"http://127.0.0.1:30474/?open=notes/step%201.md"})") != std::string::npos);
  // a GET, a name that isn't an app's, a file outside the folder or not there: refused, and the CLI never asked
  CHECK(answer_of(port, "GET", "/__paperboat/hub/open?" + folder + "&path=notes%2Fstep%201.md&app=malachite")
            .starts_with("HTTP/1.1 405"));
  CHECK(answer_of(port, "POST", "/__paperboat/hub/open?" + folder + "&path=notes%2Fstep%201.md&app=..%2Fx")
            .starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/hub/open?" + folder + "&path=..%2Fcommands.toml&app=malachite")
            .starts_with("HTTP/1.1 400"));
  const std::string gone = answer_of(port, "POST", "/__paperboat/hub/open?" + folder + "&path=gone.md&app=malachite");
  CHECK(gone.starts_with("HTTP/1.1 400"));
  // the refusal's id in the catalogue (web/src/messages.ts) beside its words: the page's toast links its docs
  CHECK(gone.find("X-Paperboat-Msg: simplicial.msg.request") != std::string::npos);
  CHECK(gone.find("an app and a file in the hub or folder") != std::string::npos);
  // another app on what the window has open, else on its Start page (Ctrl K's row for an app)
  CHECK(answer_of(port, "POST", "/__paperboat/app/open?app=malachite").find(R"({"url":"http://127.0.0.1:30474/"})") !=
        std::string::npos);
  CHECK(answer_of(port, "GET", "/__paperboat/app/open?app=malachite").starts_with("HTTP/1.1 405"));
  CHECK(answer_of(port, "POST", "/__paperboat/app/open?app=--start").starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/app/open?app=julix").starts_with("HTTP/1.1 502"));
  CHECK(answer_of(port, "POST", "/__paperboat/workspace", "{}").starts_with("HTTP/1.1 200"));
  CHECK(answer_of(port, "POST", "/__paperboat/app/open?app=malachite").starts_with("HTTP/1.1 200"));
  // the CLI asked once, with --no-open: the page goes there itself (a morph, or a window as the setting says), never a
  // window the CLI opens (QA of Morph mode, B3)
  std::ifstream in(said);
  std::string line;
  int opens = 0, windows = 0;
  std::vector<std::string> apps;
  while (std::getline(in, line)) {
    if (line.starts_with("app open") && line.find((root / "ws").string()) == std::string::npos) apps.push_back(line);
    opens += line.starts_with("app open malachite " + (root / "ws").string() + " --no-open");
    windows += line == "app open malachite " + (root / "ws").string();
  }
  CHECK(opens == 1);
  CHECK(windows == 0);
  const std::string on = fs::canonical(root).string();
  CHECK(apps == std::vector<std::string>{"app open malachite " + on + " --no-open --json",
                                         "app open julix " + on + " --no-open --json",
                                         "app open malachite --start --no-open --json"});

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
  fs::remove(cli);
}

// What a .pss needs (paperboat#259, #282): the page asks the CLI (`package check --needs`, the one version rule) and
// installs what it offers (`package install <package>@<version>`); a refusal is the CLI's words; only from the page.
// The install goes on in the background, as a station's start does: answered at once with its id, its latest line
// and its end read from GET ?id= (a request never waits on a build that can take minutes).
TEST_CASE("the page server checks a file's needs with the CLI and installs what it offers, in the background") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_needs_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  const fs::path cli = root.string() + "-paperboat";  // not in the folder it serves
  const fs::path said = root / "said";
  std::ofstream(cli)
      << "#!/bin/sh\nprintf '%s\\n' \"$*\" >> " << said.string() << "\ncase \"$1 $2 $3\" in\n"
      << "  \"package check --needs\") echo '[{\"kind\":\"toolkit\",\"name\":\"control\",\"range\":\"^0.3.1\",\"state\":\"missing\",\"have\":null,"
      << "\"from\":null,\"install\":{\"package\":\"control\",\"version\":\"0.3.1\",\"update\":false}}]' ;;\n"
      << "  \"package install control@0.3.1\") echo 'building control 0.3.1'; sleep 1; exit 0 ;;\n"
      << "  \"package install slow@0.0.1\") while [ ! -e " << (root / "go").string()
      << " ]; do sleep 0.1; done; exit 0 ;;\n"
      << "  \"package install quick@\"*) exit 0 ;;\n"
      << "  \"package install mpc@0.2.0\") echo 'mpc can'\"'\"'t be installed: ControlSystems 1.10 needs Polynomials 4' >&2; exit 1 ;;\n"
      << "  *) exit 1 ;;\nesac\n";
  fs::permissions(cli, fs::perms::owner_all);
  const int port = test_port();
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string()}, root,
      {{"PAPERBOAT_ROOT", root.string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", cli.string()}},
      root / "web.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && status_of(port, "/", "127.0.0.1:" + std::to_string(port)).empty(); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

  const std::string needs = R"([{"kind":"toolkit","name":"control","range":"^0.3.1"}])";
  const std::string checked = answer_of(port, "POST", "/__paperboat/package/check", needs);
  CHECK(checked.starts_with("HTTP/1.1 200"));
  CHECK(checked.find(R"("install":{"package":"control","update":false,"version":"0.3.1"})") != std::string::npos);
  CHECK(answer_of(port, "POST", "/__paperboat/package/check", "control").starts_with("HTTP/1.1 400"));
  // an install's state: {state: working|done|failed, line, error}, polled until it ends (10 s at most here)
  const auto id_of = [](const std::string& answer) {
    const json j = json::parse(answer.substr(answer.find("\r\n\r\n") + 4), nullptr, false);
    return j.is_object() && j.contains("id") ? std::to_string(j["id"].get<int>()) : std::string();
  };
  const auto state_of = [&](const std::string& id) {
    const std::string a = answer_of(port, "GET", "/__paperboat/package/install?id=" + id);
    return json::parse(a.substr(a.find("\r\n\r\n") + 4), nullptr, false);
  };
  const auto ended = [&](const std::string& id) {
    json s;
    for (int i = 0; i < 100; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(100)))
      if (s = state_of(id); s.is_object() && s.value("state", "") != "working") break;
    return s;
  };
  const std::string started = answer_of(port, "POST", "/__paperboat/package/install?package=control&version=0.3.1");
  CHECK(started.starts_with("HTTP/1.1 202"));  // at once, while the CLI still works
  const std::string id = id_of(started);
  REQUIRE_FALSE(id.empty());
  json seen;
  for (int i = 0; i < 50; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(20)))
    if (seen = state_of(id); seen.value("line", "") != "") break;
  CHECK(seen.value("state", "") == "working");
  CHECK(seen.value("line", "") == "building control 0.3.1");
  // the same install asked again while it runs is the same one, not a second CLI
  CHECK(id_of(answer_of(port, "POST", "/__paperboat/package/install?package=control&version=0.3.1")) == id);
  CHECK(ended(id).value("state", "") == "done");
  const std::string refusing = id_of(answer_of(port, "POST", "/__paperboat/package/install?package=mpc&version=0.2.0"));
  REQUIRE_FALSE(refusing.empty());
  const json refused = ended(refusing);
  CHECK(refused.value("state", "") == "failed");
  CHECK(refused.value("error", "").find("ControlSystems 1.10 needs Polynomials 4") != std::string::npos);
  CHECK(answer_of(port, "GET", "/__paperboat/package/install?id=99999").starts_with("HTTP/1.1 404"));
  CHECK(answer_of(port, "GET", "/__paperboat/package/install?id=x").starts_with("HTTP/1.1 400"));
  // a GET that would install, or words that would be an option or a path: refused, and the CLI never asked
  CHECK(
      answer_of(port, "GET", "/__paperboat/package/install?package=control&version=0.3.1").starts_with("HTTP/1.1 400"));
  CHECK(
      answer_of(port, "POST", "/__paperboat/package/install?package=--from&version=0.3.1").starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/package/install?package=control&version=..%2Fx")
            .starts_with("HTTP/1.1 400"));
  std::ifstream in(said);
  std::vector<std::string> lines;
  for (std::string line; std::getline(in, line);)
    if (line.starts_with("package ")) lines.push_back(line);  // the server asks other things as it starts (hub list, …)
  CHECK(lines == std::vector<std::string>{"package check --needs " + needs + " --json", "package install control@0.3.1",
                                          "package install mpc@0.2.0"});

  // the oldest that has ended makes room for a new one, never one that still works: its page asks for it (#341)
  const std::string slow = id_of(answer_of(port, "POST", "/__paperboat/package/install?package=slow&version=0.0.1"));
  REQUIRE_FALSE(slow.empty());
  for (int i = 0; i < 40; ++i) {
    const std::string quick = "/__paperboat/package/install?package=quick&version=0.0." + std::to_string(i);
    ended(id_of(answer_of(port, "POST", quick)));
  }
  CHECK(answer_of(port, "GET", "/__paperboat/package/install?id=" + id).starts_with("HTTP/1.1 404"));
  const json still = state_of(slow);
  std::ofstream(root / "go") << "";
  REQUIRE(still.is_object());
  CHECK(still.value("state", "") == "working");
  CHECK(ended(slow).value("state", "") == "done");

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
  fs::remove(cli);
}

TEST_CASE(
    "updating an app with --reopen: needs_app 409, app/reopen, package/plan fallback, and package/install --reopen") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_reopen_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  const fs::path cli = root.string() + "-paperboat";
  const fs::path said = root / "said";
  const fs::path old_flag = root / "old";
  std::ofstream(cli)
      << "#!/bin/sh\n"
      << "printf '%s\\n' \"$*\" >> " << said.string() << "\n"
      << "case \"$1 $2\" in\n"
      << "  \"example open\") echo '{\"error\":\"needs newer app\",\"needs_app\":{\"app\":\"simplicial\",\"label\":\"Simplicial\",\"needed\":\"0.20.0\",\"have\":\"0.19.0\",\"action\":\"update\",\"example\":\"Pendulum\"}}'; exit 2 ;;\n"
      << "  \"app update\"|\"app install\")\n"
      << "    if [ -e " << old_flag.string()
      << " ]; then echo '{\"msg\":\"paperboat.msg.unknown-flag\",\"error\":\"unknown flag --reopen\"}'; exit 2; fi\n"
      << "    case \" $* \" in\n"
      << "      *\" --dry-run \"*) echo '{\"app\":\"simplicial\",\"ends\":[{\"kind\":\"people\",\"words\":\"2 people are in Lab; what runs there ends\"}]}'; exit 0 ;;\n"
      << "      *) echo '{\"handed\":true}'; exit 0 ;;\n"
      << "    esac ;;\n"
      << "  \"package install\")\n"
      << "    case \" $* \" in\n"
      << "      *\" --dry-run \"*)\n"
      << "        case \" $* \" in\n"
      << "          *\" --reopen \"*)\n"
      << "            if [ -e " << old_flag.string()
      << " ]; then echo '{\"msg\":\"paperboat.msg.unknown-flag\",\"error\":\"unknown flag --reopen\"}'; exit 2; fi\n"
      << "            echo '{\"app_updates\":[{\"app\":\"simplicial\",\"label\":\"Simplicial\",\"from\":\"0.19.0\",\"to\":\"0.20.0\"}],\"ends\":[{\"kind\":\"people\",\"words\":\"2 people are in Lab; what runs there ends\"}]}'; exit 0 ;;\n"
      << "          *) echo '{\"app_updates\":[{\"app\":\"simplicial\",\"label\":\"Simplicial\",\"from\":\"0.19.0\",\"to\":\"0.20.0\"}]}'; exit 0 ;;\n"
      << "        esac ;;\n"
      << "      *) echo 'handed'; exit 0 ;;\n"
      << "    esac ;;\n"
      << "  *) exit 1 ;;\n"
      << "esac\n";
  fs::permissions(cli, fs::perms::owner_all);
  const int port = test_port();
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string()}, root,
      {{"PAPERBOAT_ROOT", root.string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", cli.string()}},
      root / "web.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && status_of(port, "/", "127.0.0.1:" + std::to_string(port)).empty(); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

  const auto body_of = [](const std::string& answer) { return answer.substr(answer.find("\r\n\r\n") + 4); };
  // example open forwards needs_app with 409
  const std::string ex = answer_of(port, "POST", "/__paperboat/example/open?id=Rigs%2FPendulum");
  CHECK(ex.starts_with("HTTP/1.1 409"));
  CHECK(json::parse(body_of(ex), nullptr, false)["needs_app"]["app"] == "simplicial");

  // app reopen dry run and run with --example, plus validation
  const std::string dry = answer_of(port, "POST", "/__paperboat/app/reopen?action=update&app=simplicial&dry=1");
  CHECK(dry.starts_with("HTTP/1.1 200"));
  CHECK(json::parse(body_of(dry), nullptr, false)["ends"].size() == 1);
  const std::string ran =
      answer_of(port, "POST", "/__paperboat/app/reopen?action=update&app=simplicial&example=Rigs%2FPendulum");
  CHECK(ran.starts_with("HTTP/1.1 200"));
  CHECK(json::parse(body_of(ran), nullptr, false)["handed"] == true);
  CHECK(
      answer_of(port, "GET", "/__paperboat/app/reopen?action=update&app=simplicial&dry=1").starts_with("HTTP/1.1 405"));
  CHECK(answer_of(port, "POST", "/__paperboat/app/reopen?action=remove&app=simplicial").starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/app/reopen?action=update&app=--bad").starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/app/reopen?action=update&app=simplicial&example=--bad")
            .starts_with("HTTP/1.1 400"));

  // package plan with reopen=1 returns ends
  const std::string plan = answer_of(port, "POST", "/__paperboat/package/plan?package=control&version=0.3.1&reopen=1");
  CHECK(plan.starts_with("HTTP/1.1 200"));
  CHECK(json::parse(body_of(plan), nullptr, false)["ends"].size() == 1);

  // package install with reopen=1 passes --reopen
  const std::string inst =
      answer_of(port, "POST", "/__paperboat/package/install?package=control&version=0.3.1&reopen=1");
  REQUIRE(inst.starts_with("HTTP/1.1 202"));
  const std::string id = std::to_string(json::parse(body_of(inst))["id"].get<int>());
  for (int i = 0; i < 50; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(50))) {
    const auto s =
        json::parse(body_of(answer_of(port, "GET", "/__paperboat/package/install?id=" + id)), nullptr, false);
    if (s.is_object() && s.value("state", "") != "working") {
      CHECK(s.value("state", "") == "done");
      break;
    }
  }

  // older Paperboat: app/reopen fails (502), package/plan retries without --reopen (no ends)
  std::ofstream(old_flag) << "";
  CHECK(answer_of(port, "POST", "/__paperboat/app/reopen?action=update&app=simplicial&dry=1")
            .starts_with("HTTP/1.1 502"));
  const std::string old_plan =
      answer_of(port, "POST", "/__paperboat/package/plan?package=control&version=0.3.1&reopen=1");
  CHECK(old_plan.starts_with("HTTP/1.1 200"));
  const json old_doc = json::parse(body_of(old_plan), nullptr, false);
  CHECK(old_doc["app_updates"].size() == 1);
  CHECK_FALSE(old_doc.contains("ends"));

  std::ifstream in(said);
  std::vector<std::string> lines;
  for (std::string line; std::getline(in, line);)
    if (line.starts_with("app ") || line.starts_with("package ")) lines.push_back(line);
  CHECK(lines == std::vector<std::string>{
                     "app update simplicial --reopen --dry-run --json",
                     "app update simplicial --reopen --example Rigs/Pendulum --json",
                     "package install control@0.3.1 --reopen --dry-run --json",
                     "package install control@0.3.1 --reopen",
                     "app update simplicial --reopen --dry-run --json",
                     "package install control@0.3.1 --reopen --dry-run --json",
                     "package install control@0.3.1 --dry-run --json",
                 });

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
  fs::remove(cli);
}

// A background install never takes the page server's signals (#282): the server stopped (SIGTERM) while
// `package install` runs stops that install, by its pid, and then goes as it always did. It used to hand its SIGTERM
// to the install and keep running, the install's CLI going on without it. On Linux its signal handler is watched too: it
// may allocate nothing (#190).
TEST_CASE("the page server stopped during an install stops the install and goes") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_install_stop_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  const fs::path cli = root.string() + "-paperboat";  // not in the folder it serves
  const fs::path child = root / "child";
  // its install says its pid and holds (a build), until it is stopped or a minute goes by
  std::ofstream(cli)
      << "#!/bin/sh\ncase \"$1 $2\" in\n"
      << "  \"package install\") echo $$ > " << child.string()
      << "; echo 'building control 0.3.1'; i=0; while [ $i -lt 600 ]; do sleep 0.1; i=$((i+1)); done; exit 0 ;;\n"
      << "  *) exit 1 ;;\nesac\n";
  fs::permissions(cli, fs::perms::owner_all);
  const int port = test_port();
  std::vector<std::pair<std::string, std::string>> env = {
      {"PAPERBOAT_ROOT", root.string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", cli.string()}};
#ifdef PAPERBOAT_SIGNAL_GUARD
  env.emplace_back("LD_PRELOAD", PAPERBOAT_SIGNAL_GUARD);
#endif
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string()}, root, env,
      root / "web.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && status_of(port, "/", "127.0.0.1:" + std::to_string(port)).empty(); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

  CHECK(answer_of(port, "POST", "/__paperboat/package/install?package=control&version=0.3.1")
            .starts_with("HTTP/1.1 202"));
  int install = 0;
  for (int i = 0; i < 100 && install <= 0; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(100)))
    if (std::ifstream in(child); in) in >> install;
  REQUIRE(install > 0);
  REQUIRE(core::ProcessRunner::is_alive(install));
  ::kill(pid, SIGTERM);  // the server's own stop: what a session's end or `kill` sends
  // gone: reaped (the server is this test's child), or ended and waiting to be (a zombie, which kill(0) still finds)
  const auto gone = [](int p) {
    int status = 0;
    if (::waitpid(p, &status, WNOHANG) == p) return true;
    std::ifstream stat("/proc/" + std::to_string(p) + "/stat");
    std::string id, name, state;
    if (stat >> id >> name >> state) return state == "Z";
    return !core::ProcessRunner::is_alive(p);
  };
  int ended = -1;  // the server's wait status
  bool server_gone = false, install_gone = false;
  for (int i = 0; i < 50 && !(server_gone && install_gone);
       ++i, std::this_thread::sleep_for(std::chrono::milliseconds(100))) {
    server_gone = server_gone || ::waitpid(pid, &ended, WNOHANG) == pid;
    install_gone = install_gone || gone(install);
  }
  CHECK(server_gone);
  CHECK(install_gone);
  CHECK(WIFEXITED(ended));
  CHECK(WEXITSTATUS(ended) == 0);  // 70: its signal handler allocated (signal_guard.c)

  core::ProcessRunner::kill_pid(install, SIGKILL, 200);
  core::ProcessRunner::kill_pid(pid, SIGKILL, 200);
  fs::remove_all(root);
  fs::remove(cli);
}

// Make a package from these… (paperboat#259, #282): the page names files of its folder or hub and the server runs
// `paperboat package make` on them, a dry run for what the dialog shows, then the make itself (into the hub when the page
// works in one, else a folder the user typed). Install it for me now is `package install --from` the made folder, in the
// background as any install; Save as .pbpkg… is `package pack`. A refusal is the CLI's words; only from the page, and
// only the folder's own files.
TEST_CASE("the page server makes a package from the folder's files, installs it and packs it, with the CLI") {
  ix::initNetSystem();
  const fs::path root = fs::weakly_canonical(fs::temp_directory_path()) / ("pb_make_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  fs::create_directories(root / "lib");
  fs::create_directories(root / "out" / "mytools");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "lib" / "tank.pss") << "{}";
  std::ofstream(root / "lib" / "level controller.pss") << "{}";
  std::ofstream(root / "lib" / "pump.pss") << R"({"toolkits":[{"name":"control","version":"^0.3.1"}]})";
  std::ofstream(root / "lib" / "valve.pss")
      << R"({"toolkits":[{"name":"control","version":"^0.3.1"},{"name":"lab-blocks"},{"version":"^1.0.0"},"odd"]})";
  std::ofstream(root / "out" / "mytools" / "paperboat-package.toml") << "paperboat-package = 1\n";
  fs::create_directories(root / "out" / "unwell");
  std::ofstream(root / "out" / "unwell" / "paperboat-package.toml") << "paperboat-package = 1\n";
  fs::create_directories(root / "elsewhere");  // a package this server's make didn't write
  std::ofstream(root / "elsewhere" / "paperboat-package.toml") << "paperboat-package = 1\n";
  fs::create_directory_symlink(root / "out" / "mytools", root / "linked");  // the made folder by another path
  const fs::path cli = root.string() + "-paperboat";  // not in the folder it serves
  const fs::path said = root / "said";
  std::ofstream(cli)
      << "#!/bin/sh\nprintf '%s\\n' \"$*\" >> " << said.string()
      << "\ncase \"$1 $2 $3\" in\n"
      // a refusal, as the CLI answers one with --json: on stdout, its lines whole, and nothing on stderr
      << "  \"package make taken\") printf '%s\\n' "
         "'{\"error\":\"a package folder taken is already there\\nmake it elsewhere\",\"msg\":null}'; exit 2 ;;\n"
      << "  \"package make needy\") echo '{\"name\":\"needy\",\"folder\":\"/x/needy\",\"files\":[],\"addons\":[],"
         "\"unpackaged\":[{\"kind\":\"toolkit\",\"name\":\"lab-blocks\",\"why\":\"in no package\"}]}' ;;\n"
      // a Paperboat before 0.17.0
      << "  \"package make older\") echo '{\"error\":\"no --needs here\",\"msg\":\"paperboat.msg.unknown-flag\"}'; "
         "exit 2 ;;\n"
      << "  \"package make unwell\") echo '{\"name\":\"unwell\",\"folder\":\"" << (root / "out" / "unwell").string()
      << "\",\"files\":1,\"hub\":null}' ;;\n"
      << "  \"package make given\") echo '{\"name\":\"given\",\"folder\":\"/x/given\",\"files\":[],\"addons\":[],\"installed\":{\"name\":\"given\",\"version\":\"2.0.0\",\"source\":\"index:paperboat-index\",\"hub\":null}}' ;;\n"
      << "  \"package make dotted\") echo '{\"name\":\"dotted\",\"folder\":\"/x/folder/./dotted/\",\"files\":[],\"addons\":[]}' ;;\n"
      << "  \"package make control\") echo '{\"name\":\"control\",\"folder\":\"/x/control\",\"files\":[],\"addons\":[],\"installed\":{\"name\":\"control\",\"version\":\"1.2.0\",\"source\":\"index:paperboat-index\",\"hub\":null}}' ;;\n"
      << "  \"package make mytools\") case \"$*\" in *--dry-run*) echo '{\"name\":\"mytools\",\"folder\":\"/x/mytools\",\"files\":[],\"addons\":[],\"installed\":null}' ;;\n"
      << "    *) echo '{\"name\":\"mytools\",\"folder\":\"" << (root / "out" / "mytools").string()
      << "\",\"files\":2,\"hub\":null}' ;; esac ;;\n"
      << "  \"package install --from\") case \"$4\" in */unwell) printf '%s\\n' "
         "'{\"error\":\"julia failed (exit 1):\\nno such file\",\"msg\":null}'; exit 2 ;; esac;\n"
      << "    echo 'installing mytools 0.1.0' >&2; echo '{'; echo '  \"installed\": [{\"kind\":\"subsystem-library\",\"name\":\"mytools\"}],'; echo '  \"pending\": [],'; echo '  \"skipped\": []'; echo '}' ;;\n"
      << "  \"package pack " << (root / "out" / "mytools").string() << "\") echo 'packed "
      << (root / "mytools-0.1.0.pbpkg").string() << "' ;;\n"
      << "  *) exit 1 ;;\nesac\n";
  fs::permissions(cli, fs::perms::owner_all);
  const int port = test_port();
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string()}, root,
      {{"PAPERBOAT_ROOT", root.string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", cli.string()}},
      root / "web.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && status_of(port, "/", "127.0.0.1:" + std::to_string(port)).empty(); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  const auto body_of = [](const std::string& answer) { return answer.substr(answer.find("\r\n\r\n") + 4); };
  const std::string out = (root / "out").string(), made = (root / "out" / "mytools").string();

  // the dry run: what the dialog shows, the CLI's JSON as it is
  const std::string dry =
      answer_of(port, "POST", "/__paperboat/package/make",
                R"({"name":"mytools","files":["lib/tank.pss","lib/level controller.pss"],"dry":true})");
  CHECK(dry.starts_with("HTTP/1.1 200"));
  CHECK(body_of(dry).find(R"("folder":"/x/mytools")") != std::string::npos);
  // the folder as the CLI worked it out, with a `./` in it (#356): said as it is typed, without
  const std::string dotted =
      answer_of(port, "POST", "/__paperboat/package/make", R"({"name":"dotted","files":["lib/tank.pss"],"dry":true})");
  CHECK(dotted.starts_with("HTTP/1.1 200"));
  CHECK(json::parse(body_of(dotted), nullptr, false).value("folder", "") == "/x/folder/dotted");
  // the name taken: the package of that name you have, as the CLI says it, for the dialog's warning; none, null
  CHECK(json::parse(body_of(dry), nullptr, false).value("installed", json(0)).is_null());
  const json control = json::parse(body_of(answer_of(port, "POST", "/__paperboat/package/make",
                                                     R"({"name":"control","files":["lib/tank.pss"],"dry":true})")),
                                   nullptr, false);
  CHECK(control.value("name", "") == "control");
  REQUIRE(control.is_object());
  CHECK((control.contains("installed") && control["installed"].is_object() &&
         control["installed"].value("source", "") == "index:paperboat-index"));
  const json given = json::parse(body_of(answer_of(port, "POST", "/__paperboat/package/make",
                                                   R"({"name":"given","files":["lib/tank.pss"],"dry":true})")),
                                 nullptr, false);
  CHECK(given.value("installed", json()) ==
        json{{"name", "given"}, {"version", "2.0.0"}, {"source", "index:paperboat-index"}, {"hub", nullptr}});
  // what the .pss files need, each toolkit once with the files that name it: Paperboat is told, and so is the dialog,
  // with Paperboat's words on one that is in no package
  const std::string pump = (root / "lib" / "pump.pss").string(), valve = (root / "lib" / "valve.pss").string();
  const auto needing = [&](const std::string& name) {
    const json body = {{"name", name}, {"files", {"lib/pump.pss", "lib/valve.pss"}}, {"dry", true}};
    return json::parse(body_of(answer_of(port, "POST", "/__paperboat/package/make", body.dump())), nullptr, false);
  };
  const json rows = {{{"kind", "toolkit"}, {"name", "control"}, {"range", "^0.3.1"}, {"files", {pump, valve}}},
                     {{"kind", "toolkit"}, {"name", "lab-blocks"}, {"range", ""}, {"files", {valve}}}};
  const json needy = needing("needy");
  CHECK(needy.value("needs", json()) == rows);
  CHECK(needy.value("unpackaged", json()) ==
        json::array({{{"kind", "toolkit"}, {"name", "lab-blocks"}, {"why", "in no package"}}}));
  // one that can't be told: says which Paperboat can
  const std::string older = answer_of(port, "POST", "/__paperboat/package/make",
                                      R"({"name":"older","files":["lib/pump.pss","lib/valve.pss"],"dry":true})");
  CHECK(older.starts_with("HTTP/1.1 502"));
  CHECK(body_of(older).find("install Paperboat 0.17.0 or newer") != std::string::npos);
  // the make: into the folder typed, with the licence
  const std::string make = answer_of(port, "POST", "/__paperboat/package/make",
                                     json{{"name", "mytools"},
                                          {"files", {"lib/tank.pss", "lib/level controller.pss"}},
                                          {"to", out},
                                          {"license", "CC-BY-4.0"}}
                                         .dump());
  CHECK(make.starts_with("HTTP/1.1 200"));
  CHECK(body_of(make).find(made) != std::string::npos);
  // refused by the CLI: its words
  const std::string taken = answer_of(port, "POST", "/__paperboat/package/make",
                                      json{{"name", "taken"}, {"files", {"lib/tank.pss"}}, {"to", out}}.dump());
  CHECK(taken.starts_with("HTTP/1.1 502"));
  CHECK(body_of(taken).find("a package folder taken is already there\nmake it elsewhere") != std::string::npos);
  // refused here, the CLI never asked: a file outside the folder or not there, a name that isn't a package's (or would
  // be an option), no files, no folder to make it in (the page isn't in a hub), a licence that would be an option, a GET
  CHECK(answer_of(port, "POST", "/__paperboat/package/make",
                  R"({"name":"mytools","files":["../commands.toml"],"dry":true})")
            .starts_with("HTTP/1.1 400"));
  CHECK(
      answer_of(port, "POST", "/__paperboat/package/make", R"({"name":"mytools","files":["lib/gone.pss"],"dry":true})")
          .starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/package/make", R"({"name":"--hub","files":["lib/tank.pss"],"dry":true})")
            .starts_with("HTTP/1.1 400"));
  CHECK(
      answer_of(port, "POST", "/__paperboat/package/make", R"({"name":"My Tools","files":["lib/tank.pss"],"dry":true})")
          .starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/package/make", R"({"name":"mytools","files":[],"dry":true})")
            .starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/package/make", R"({"name":"mytools","files":["lib/tank.pss"]})")
            .starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/package/make",
                  json{{"name", "mytools"}, {"files", {"lib/tank.pss"}}, {"to", out}, {"license", "--hub"}}.dump())
            .starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "GET", "/__paperboat/package/make").starts_with("HTTP/1.1 405"));

  // Install it for me now: from the made folder, in the background as any install
  const auto installed = [&](const std::string& from) {
    const std::string started = answer_of(port, "POST", "/__paperboat/package/install?from=" + from);
    CHECK(started.starts_with("HTTP/1.1 202"));
    const json id = json::parse(body_of(started), nullptr, false);
    REQUIRE(id.contains("id"));
    json now;
    for (int i = 0; i < 100; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(100)))
      if (now = json::parse(
              body_of(answer_of(port, "GET", "/__paperboat/package/install?id=" + std::to_string(id["id"].get<int>()))),
              nullptr, false);
          now.value("state", "") != "working")
        break;
    return now;
  };
  const json state = installed(made);
  CHECK(state.value("state", "") == "done");
  // what it put in, from its --json answer read whole, for the made toast (QA on 0.3.1); its line is what it said
  CHECK(state.value("installed", -1) == 1);
  CHECK(state.value("line", "") == "installing mytools 0.1.0");
  // refused by the CLI: its words, every line
  const std::string unwell = (root / "out" / "unwell").string();
  CHECK(answer_of(port, "POST", "/__paperboat/package/make",
                  json{{"name", "unwell"}, {"files", {"lib/tank.pss"}}, {"to", out}}.dump())
            .starts_with("HTTP/1.1 200"));
  const json refused = installed(unwell);
  CHECK(refused.value("state", "") == "failed");
  CHECK(refused.value("error", "") == "julia failed (exit 1):\nno such file");
  CHECK(answer_of(port, "POST", "/__paperboat/package/install?from=" + out)
            .starts_with("HTTP/1.1 400"));  // not a package's folder
  // only a folder this server's make wrote (simplicial#341): another package's folder is refused, never installed
  CHECK(answer_of(port, "POST", "/__paperboat/package/install?from=" + (root / "elsewhere").string())
            .starts_with("HTTP/1.1 400"));

  // Save as .pbpkg…
  const std::string packed =
      answer_of(port, "POST", "/__paperboat/package/pack", json{{"folder", made}, {"to", root.string()}}.dump());
  CHECK(packed.starts_with("HTTP/1.1 200"));
  CHECK(body_of(packed).find("mytools-0.1.0.pbpkg") != std::string::npos);
  CHECK(answer_of(port, "POST", "/__paperboat/package/pack", json{{"folder", out}, {"to", root.string()}}.dump())
            .starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/package/pack", json{{"folder", made}, {"to", "relative"}}.dump())
            .starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/package/pack",
                  json{{"folder", (root / "elsewhere").string()}, {"to", root.string()}}.dump())
            .starts_with("HTTP/1.1 400"));
  CHECK(answer_of(port, "POST", "/__paperboat/package/pack",
                  json{{"folder", (root / "linked").string()}, {"to", root.string()}}.dump())
            .starts_with("HTTP/1.1 200"));

  std::ifstream in(said);
  std::vector<std::string> lines;
  for (std::string line; std::getline(in, line);)
    if (line.starts_with("package ")) lines.push_back(line);
  const std::string tank = (root / "lib" / "tank.pss").string(),
                    level = (root / "lib" / "level controller.pss").string(),
                    needs = R"( --needs [{"kind":"toolkit","name":"control","range":"^0.3.1"},)"
                            R"({"kind":"toolkit","name":"lab-blocks","range":""}])";
  CHECK(lines == std::vector<std::string>{
                     "package make mytools " + tank + " " + level + " --dry-run --json",
                     "package make dotted " + tank + " --dry-run --json",
                     "package make control " + tank + " --dry-run --json",
                     "package make given " + tank + " --dry-run --json",
                     "package make needy " + pump + " " + valve + " --dry-run --json" + needs,
                     "package make older " + pump + " " + valve + " --dry-run --json" + needs,
                     "package make mytools " + tank + " " + level + " --to " + out + " --license CC-BY-4.0 --json",
                     "package make taken " + tank + " --to " + out + " --json",
                     "package install --from " + made + " --json",
                     "package make unwell " + tank + " --to " + out + " --json",
                     "package install --from " + unwell + " --json",
                     "package pack " + made + " --to " + root.string(),
                     "package pack " + made + " --to " + root.string(),  // the made folder by its symlink: its own path
                 });

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
  fs::remove(cli);
}

TEST_CASE("the page server gives the library shelf the subsystems packages installed (paperboat#259)") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_shelf_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  fs::create_directories(root / "home" / "subsystems" / "mytools");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "home" / "subsystems" / "mytools" / "tank.pss")
      << R"({"paperboat": 1, "kind": "subsystem", "name": "tank"})";
  const int port = test_port();
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", root.string()}, root,
      {{"PAPERBOAT_ROOT", root.string()},
       {"PAPERBOAT_NO_SCRATCHPAD", "1"},
       {"PAPERBOAT_HOME", (root / "home").string()},
       {"PAPERBOAT_BIN", "/nonexistent/paperboat"}},
      root / "web.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && status_of(port, "/", "127.0.0.1:" + std::to_string(port)).empty(); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  const std::string shelf = answer_of(port, "GET", "/__paperboat/subsystems");
  CHECK(shelf.starts_with("HTTP/1.1 200"));
  CHECK(shelf.find(
            R"([{"file":"tank.pss","package":"mytools","pss":{"kind":"subsystem","name":"tank","paperboat":1}}])") !=
        std::string::npos);
  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
}

// A write goes only into the folder or hub this window has open (simplicial#435): the file route resolves `folder=`
// or `hub=` against it and refuses any other place, a folder inside it or around it, one named through `..` or a
// link that leads out, and a path that leaves it; a read is as before. Nothing refused is written.
TEST_CASE("the page server writes a file only in the folder or hub the window has open") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_write_here_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  fs::create_directories(root / "home");
  fs::create_directories(root / "ws" / "sub");
  fs::create_directories(root / "other");
  fs::create_directories(root / "hub" / ".paperboat");
  std::ofstream(root / "hub" / ".paperboat" / "hub.toml") << "id = \"h1\"\nname = \"Notes\"\n";
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "other" / "kept.psf") << "{\"kept\": true}";
  fs::create_directory_symlink(root / "ws", root / "ws-link");  // the open folder by another name
  fs::create_directory_symlink(root / "other", root / "other-link");  // another folder by a name of its own
  fs::create_directory_symlink(root / "other", root / "ws" / "out");  // a link in the open folder that leads out
  const fs::path cli = root / "paperboat";
  std::ofstream(cli) << "#!/bin/sh\ncase \"$1 $2\" in\n"
                     << "  \"hub list\") echo '[{\"id\":\"h1\",\"name\":\"Notes\",\"path\":\""
                     << (root / "hub").string() << "\"}]' ;;\n"
                     << "  *) exit 1 ;;\nesac\n";
  fs::permissions(cli, fs::perms::owner_all);
  const int port = test_port();
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", (root / "ws").string()}, root,
      {{"PAPERBOAT_ROOT", root.string()},
       {"PAPERBOAT_NO_SCRATCHPAD", "1"},
       {"PAPERBOAT_HOME", (root / "home").string()},
       {"PAPERBOAT_BIN", cli.string()}},
      root / "web.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && status_of(port, "/", "127.0.0.1:" + std::to_string(port)).empty(); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  const auto write = [&](const std::string& where, const std::string& path) {
    return answer_of(port, "POST", "/__paperboat/hub/file?" + where + "&path=" + path, "{}");
  };
  const auto refused = [](const std::string& answer) {
    return answer.starts_with("HTTP/1.1 403") &&
           answer.find("X-Paperboat-Msg: simplicial.msg.not-this-folder") != std::string::npos;
  };
  const std::string ws = "folder=" + (root / "ws").string();

  // the open folder, also by a link to it: written
  CHECK(write(ws, "a.psf").starts_with("HTTP/1.1 200"));
  CHECK(fs::is_regular_file(root / "ws" / "a.psf"));
  CHECK(write("folder=" + (root / "ws-link").string(), "b.psf").starts_with("HTTP/1.1 200"));
  CHECK(fs::is_regular_file(root / "ws" / "b.psf"));
  CHECK(write(ws, "sub/c.psf").starts_with("HTTP/1.1 200"));

  // another folder: by its name, through `..`, through a link, inside the open one or around it; and a hub not open
  for (const std::string& where :
       {"folder=" + (root / "other").string(), "folder=" + (root / "ws" / ".." / "other").string(),
        "folder=" + (root / "other-link").string(), "folder=" + (root / "ws" / "out").string(),
        "folder=" + (root / "ws" / "sub").string(), "folder=" + root.string(), std::string("hub=h1")}) {
    INFO(where);
    CHECK(refused(write(where, "x.psf")));
    CHECK(refused(write(where, "screenshots%2Fx.scene.toml")));
  }
  CHECK_FALSE(fs::exists(root / "other" / "x.psf"));
  CHECK_FALSE(fs::exists(root / "ws" / "sub" / "x.psf"));
  CHECK_FALSE(fs::exists(root / "x.psf"));
  CHECK_FALSE(fs::exists(root / "hub" / "x.psf"));
  CHECK_FALSE(fs::exists(root / "other" / "screenshots"));
  // a relative folder: never a place
  CHECK(write("folder=ws", "x.psf").starts_with("HTTP/1.1 4"));
  CHECK_FALSE(fs::exists(root / "ws" / "x.psf"));
  // a path that leaves the open folder, by `..` or by its link out: refused, the file there as it was
  CHECK(write(ws, "..%2Fother%2Fkept.psf").starts_with("HTTP/1.1 4"));
  CHECK(write(ws, "out%2Fkept.psf").starts_with("HTTP/1.1 4"));
  CHECK(write(ws, "out%2Fscreenshots%2Fx.scene.toml").starts_with("HTTP/1.1 4"));
  std::ifstream kept(root / "other" / "kept.psf");
  CHECK(std::string(std::istreambuf_iterator<char>(kept), {}) == "{\"kept\": true}");

  std::ofstream(root / "ws" / "note.md") << "# Read me";
  const auto preview = "/__paperboat/hub/preview?" + ws + "&path=";
  CHECK(answer_of(port, "GET", preview + "note.md").ends_with("# Read me"));
  CHECK(answer_of(port, "POST", preview + "note.md", "changed").starts_with("HTTP/1.1 405"));
  CHECK(answer_of(port, "GET", preview + "out%2Fkept.psf").starts_with("HTTP/1.1 404"));
  CHECK(refused(
      answer_of(port, "GET", "/__paperboat/hub/preview?folder=" + (root / "other").string() + "&path=kept.psf")));

  // a read is as before: a flow in another folder still reads
  CHECK(answer_of(port, "GET", "/__paperboat/hub/file?folder=" + (root / "other").string() + "&path=kept.psf")
            .starts_with("HTTP/1.1 200"));

  // a file a window's address names (`stay`) leaves the open folder open: its path there, by any name of the folder;
  // none for a file elsewhere, or behind a link that leads out
  const auto stay = [&](const fs::path& file) {
    return answer_of(port, "POST", "/__paperboat/workspace", R"({"stay":true,"file":")" + file.string() + "\"}");
  };
  const std::string ws_root = "\"root\":\"" + fs::canonical(root / "ws").string() + "\"";
  for (const fs::path& folder : {root / "ws", root / "ws-link"}) {
    const std::string in = stay(folder / "sub" / "c.psf");
    INFO(in);
    CHECK(in.find(R"("path":"sub/c.psf")") != std::string::npos);
    CHECK(in.find(ws_root) != std::string::npos);
  }
  for (const fs::path& file : {root / "other" / "kept.psf", root / "ws" / "out" / "kept.psf"}) {
    const std::string out = stay(file);
    INFO(out);
    CHECK(out.starts_with("HTTP/1.1 200"));
    CHECK(out.find("\"path\"") == std::string::npos);
    CHECK(out.find(ws_root) != std::string::npos);
  }
  CHECK(stay(root / "ws" / "none.psf").starts_with("HTTP/1.1 404"));

  // the window opens the hub: its files are written, the folder's no more
  CHECK(answer_of(port, "POST", "/__paperboat/workspace", R"({"hub":"h1"})").starts_with("HTTP/1.1 200"));
  CHECK(write("hub=h1", "n.psf").starts_with("HTTP/1.1 200"));
  CHECK(fs::is_regular_file(root / "hub" / "n.psf"));
  CHECK(write("folder=" + (root / "hub").string(), "m.psf").starts_with("HTTP/1.1 200"));
  CHECK(refused(write(ws, "y.psf")));
  // nothing open (Close folder): nothing is written
  CHECK(answer_of(port, "POST", "/__paperboat/workspace", "{}").starts_with("HTTP/1.1 200"));
  CHECK(refused(write("hub=h1", "z.psf")));
  CHECK(refused(write(ws, "z.psf")));
  // two windows that open a file each at the same time: the first one's folder stays
  CHECK(stay(root / "other" / "kept.psf").find(R"("path":"kept.psf")") != std::string::npos);
  CHECK(stay(root / "ws" / "a.psf").find("\"path\"") == std::string::npos);
  CHECK_FALSE(fs::exists(root / "hub" / "z.psf"));
  CHECK_FALSE(fs::exists(root / "ws" / "z.psf"));

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
}
// A hub whose hub.toml can't be read or is empty (paperboat#751): opened by no way in, with the reason, and nothing kept
// of it; the hub that is open stays open under its name.
TEST_CASE("a hub whose hub.toml can't be read isn't opened, and one that is open stays (paperboat#751)") {
  ix::initNetSystem();
  const fs::path root =
      fs::weakly_canonical(fs::temp_directory_path()) / ("pb_unread_hub_" + std::to_string(::getpid()));
  fs::remove_all(root);
  for (const char* dir : {"web/dist", "engine/toolkit", "ws", "home", "furuta/flows"})
    fs::create_directories(root / dir);
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(root / "furuta" / "flows" / "swing.psf") << "{}";
  const fs::path cli = root / "paperboat", hub = root / "furuta";
  std::ofstream(cli) << "#!/bin/sh\n[ \"$1 $2\" = \"hub list\" ] && cat '" << (root / "hubs.json").string() << "'\n";
  fs::permissions(cli, fs::perms::owner_all);
  std::ofstream(root / "hubs.json") << json::array({{{"id", "h1"}, {"name", "Furuta Lab"}, {"path", hub.string()}}});
  fs::create_directories(hub / ".paperboat");
  const std::string why = "hub.toml can't be read: the file is empty";
  const auto written = [&](bool readable) {  // or emptied, as a sync client's placeholder
    std::ofstream(hub / ".paperboat" / "hub.toml") << (readable ? "id = \"h1\"\nname = \"Furuta Lab\"\n" : "");
  };
  const std::vector<std::pair<std::string, std::string>> env = {{"PAPERBOAT_ROOT", root.string()},
                                                                {"PAPERBOAT_NO_SCRATCHPAD", "1"},
                                                                {"PAPERBOAT_HOME", (root / "home").string()},
                                                                {"PAPERBOAT_BIN", cli.string()}};
  const int port = test_port();
  const auto start = [&](const fs::path& folder) {
    return std::vector<std::string>{PAPERBOAT_TEST_CLI,   "web",      "start",        "--port",
                                    std::to_string(port), "--folder", folder.string()};
  };

  written(false);
  // a start on it says why and ends
  const auto refused = core::ProcessRunner::run_sync(start(hub), root, env, std::chrono::seconds(30));
  CHECK(refused.exit_code == 1);
  CHECK(refused.stderr_text.find("error: ") != std::string::npos);
  CHECK(refused.stderr_text.find(why) != std::string::npos);

  const int pid = core::ProcessRunner::run_detached(start(root / "ws"), root, env, root / "web.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && !connects(port); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  const std::vector<json> ways = {
      {{"hub", "h1"}}, {{"folder", hub.string()}}, {{"file", (hub / "flows" / "swing.psf").string()}}};
  const auto enter = [&](const json& way) { return answer_of(port, "POST", "/__paperboat/workspace", way.dump()); };
  for (const json& way : ways) {
    const std::string said = enter(way);
    INFO(way.dump() << ": " << said);
    CHECK(said.starts_with("HTTP/1.1 502"));
    CHECK(said.find("X-Paperboat-Msg: simplicial.msg.hub-unreadable") != std::string::npos);
    CHECK(said.find(why) != std::string::npos);
  }
  CHECK(answer_of(port, "GET", "/__paperboat/workspace").find((root / "ws").string()) != std::string::npos);
  CHECK(answer_of(port, "GET", "/__paperboat/recent").find(hub.string()) == std::string::npos);

  // open, and then its hub.toml can't be read: it stays the hub it is, by every way in
  written(true);
  CHECK(enter(ways[0]).starts_with("HTTP/1.1 200"));
  written(false);
  for (const json& way : ways) {
    const std::string said = enter(way);
    INFO(way.dump() << ": " << said);
    CHECK(said.starts_with("HTTP/1.1 200"));
    CHECK(said.find(R"("hub":"h1")") != std::string::npos);
    CHECK(said.find(R"("name":"Furuta Lab")") != std::string::npos);
    CHECK(said.find("\"problem\"") == std::string::npos);
  }

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
}

// Save and Save as, a flow, a subsystem file and a screenshot, by one route (#608): the page server never writes over a
// read-only file, nor over a new name taken meanwhile; a refused or failed save leaves the file as it was, no temporary
// file, and says nothing of one.
TEST_CASE("saving keeps a file's mode, refuses a read-only one and names no temporary file (#608)") {
  ix::initNetSystem();
  const fs::path root = fs::temp_directory_path() / ("pb_save_files_" + std::to_string(::getpid()));
  fs::remove_all(root);
  fs::create_directories(root / "web" / "dist");
  fs::create_directories(root / "engine" / "toolkit");
  fs::create_directories(root / "ws" / "locked");
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
  const auto serve = [&](int at) {
    const int pid = core::ProcessRunner::run_detached(
        {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(at), "--folder", (root / "ws").string()}, root,
        {{"PAPERBOAT_ROOT", root.string()},
         {"PAPERBOAT_NO_SCRATCHPAD", "1"},
         {"PAPERBOAT_HOME", (root / "home").string()},
         {"PAPERBOAT_BIN", "/nonexistent/paperboat"}},
        root / "web.log");
    REQUIRE(pid > 0);
    for (int i = 0; i < 100 && status_of(at, "/", "127.0.0.1:" + std::to_string(at)).empty(); ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    return pid;
  };
  const int port = test_port();
  const int pid = serve(port);
  const auto said = [](const std::string& answer, int status, const std::string& id) {
    return answer.starts_with("HTTP/1.1 " + std::to_string(status)) &&
           answer.find("X-Paperboat-Msg: " + id) != std::string::npos;
  };
  const auto text = [](const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
  };
  const auto post = [&](const std::string& path, const std::string& body) {
    return answer_of(port, "POST", "/__paperboat/hub/file?folder=" + (root / "ws").string() + "&path=" + path, body);
  };
  const auto left_over = [](const fs::path& folder) {  // a temporary file of a save
    return std::ranges::any_of(fs::directory_iterator(folder),
                               [](const fs::directory_entry& e) { return e.path().extension() == ".saving"; });
  };
  std::ofstream(root / "usual") << "as any new file";
  const fs::perms usual = fs::status(root / "usual").permissions(),
                  mine = fs::perms::owner_read | fs::perms::owner_write;
  for (const std::string name : {"f.psf", "f.pss", "screenshots/f.scene.toml"}) {
    INFO(name);
    const fs::path at = root / "ws" / name;
    CHECK(post(name, "one").starts_with("HTTP/1.1 200"));
    CHECK((fs::status(at).permissions() == usual));
    for (const fs::perms kept : {mine, mine | fs::perms::owner_exec | fs::perms::group_exec}) {
      fs::permissions(at, kept);
      CHECK(post(name, "two").starts_with("HTTP/1.1 200"));
      CHECK(text(at) == "two");
      CHECK((fs::status(at).permissions() == kept));
    }
    const fs::perms locked = fs::perms::owner_read | fs::perms::group_read | fs::perms::others_read;
    fs::permissions(at, locked);
    const std::string refused = post(name, "three");
    CHECK(said(refused, 403, "simplicial.msg.file-read-only"));
    CHECK(refused.find(at.filename().string() + " is read-only") != std::string::npos);
    CHECK(text(at) == "two");
    CHECK((fs::status(at).permissions() == locked));
    CHECK_FALSE(left_over(at.parent_path()));
  }

  // create=1, an import whose picker didn't say Replace (#659) or a subsystem saved as a .pss: a file that is there is
  // refused and left
  for (const std::string name : {"in.psf", "in.pss"}) {
    const fs::path at = root / "ws" / "new" / name;
    CHECK(post("new%2F" + name + "&create=1", "imported").starts_with("HTTP/1.1 200"));
    CHECK(text(at) == "imported");
    CHECK(said(post("new%2F" + name + "&create=1", "another"), 409, "simplicial.msg.flow-exists"));
    CHECK(text(at) == "imported");
    CHECK_FALSE(left_over(at.parent_path()));
    CHECK(post("new%2F" + name, "replaced").starts_with("HTTP/1.1 200"));
    CHECK(text(at) == "replaced");
  }
  // compare=1, a window's Save: over the flow as the window opened it, and over no other, whose words say so. Written in
  // another way it is the same flow. Gone, it is written anew
  {
    const fs::path at = root / "ws" / "opened.psf";
    const json opened = {{"paperboat", 1}, {"flow", {{"nodes", json::array()}}}};
    const auto write = [&](const std::string& body) { std::ofstream(at, std::ios::trunc) << body; };
    const auto over = [&](const json& before, const std::string& body) {
      return post("opened.psf&compare=1", json{{"before", before}, {"text", body}}.dump());
    };
    write(opened.dump(2));
    CHECK(over(opened, R"({"paperboat": 1})").starts_with("HTTP/1.1 200"));
    CHECK(text(at) == R"({"paperboat": 1})");
    write("another program's");
    const std::string refused = over({{"paperboat", 1}}, "mine");
    CHECK(said(refused, 409, "simplicial.msg.flow-changed"));
    CHECK(refused.ends_with("\r\n\r\nThis flow changed on disk. Save a copy or reopen it.\n"));
    CHECK(text(at) == "another program's");
    write(R"({"paperboat": 1, "flow": {}})");
    CHECK(said(over({{"paperboat", 1}}, "mine"), 409, "simplicial.msg.flow-changed"));
    CHECK(text(at) == R"({"paperboat": 1, "flow": {}})");
    fs::remove(at);
    CHECK(over({{"paperboat", 1}}, "mine").starts_with("HTTP/1.1 200"));
    CHECK(text(at) == "mine");
    CHECK_FALSE(left_over(at.parent_path()));
  }
  // two servers on one hub asked for the same new name at once: one says it is saved, and the file is that one's
  const int second = port + 1000;
  const int other = serve(second);
  for (int i = 0; i < 40; ++i) {
    const std::string name = "both" + std::to_string(i) + (i % 2 ? ".pss" : ".psf");
    const std::string route = "/__paperboat/hub/file?folder=" + (root / "ws").string() + "&create=1&path=" + name;
    auto theirs = std::async(std::launch::async, [&] { return answer_of(second, "POST", route, "theirs"); });
    const std::string ours = answer_of(port, "POST", route, "ours");
    const bool won = ours.starts_with("HTTP/1.1 200");
    CHECK(said(won ? theirs.get() : ours, 409, "simplicial.msg.flow-exists"));
    CHECK(text(root / "ws" / name) == (won ? "ours" : "theirs"));
  }
  CHECK_FALSE(left_over(root / "ws"));
  core::ProcessRunner::kill_pid(other);

  // a failed write says why, in the user's words: no temporary file, and none left behind
  if (::geteuid() != 0) {  // root writes anywhere
    fs::permissions(root / "ws" / "locked", fs::perms::owner_read | fs::perms::owner_exec);
    const std::string failed = post("locked%2Ff.psf", "{}");
    CHECK(said(failed, 500, "simplicial.msg.folder-read-only"));
    CHECK(failed.find(root.string()) == std::string::npos);
    fs::permissions(root / "ws" / "locked", fs::perms::owner_all);
    CHECK(fs::is_empty(root / "ws" / "locked"));
  }

  core::ProcessRunner::kill_pid(pid);
  fs::remove_all(root);
}

// Why a write failed (write_failure.hpp, #574): the words for what the system answered.
TEST_CASE("a write that fails says the folder is read-only, the disk is full, or what the system says") {
  const fs::path dir = fs::temp_directory_path() / ("pb_write_failure_" + std::to_string(::getpid()));
  fs::create_directories(dir);
  // a file where a folder should be: "not a directory" on every system, the last folder as one above it
  std::ofstream(dir / "file") << "x";
  CHECK(core::make_folders(dir / "file") == std::errc::not_a_directory);
  CHECK(core::make_folders(dir / "file" / "below") == std::errc::not_a_directory);
  CHECK_FALSE(core::make_folders(dir / "a" / "b"));
  CHECK(fs::is_directory(dir / "a" / "b"));
  fs::remove_all(dir);

  const auto words = [](std::error_code why) { return std::string(core::cant_write("x.pbr", why).what()); };
  CHECK(words(std::make_error_code(std::errc::permission_denied)) == "Couldn't save x.pbr: this folder is read-only");
  CHECK(words(std::make_error_code(std::errc::read_only_file_system)) ==
        "Couldn't save x.pbr: this folder is read-only");
  CHECK(words(std::make_error_code(std::errc::no_space_on_device)) == "Couldn't save x.pbr: the disk is full");
  CHECK(words(std::make_error_code(std::errc::io_error)) ==
        "Couldn't save x.pbr: " + std::make_error_code(std::errc::io_error).message());
  CHECK(words({}) == "Couldn't save x.pbr: the write failed");
}
#endif
