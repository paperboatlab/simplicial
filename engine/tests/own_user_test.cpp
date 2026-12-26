// Whose connection a server here has: a station and the page server answer the programs of the user they run as, and a
// second user's with one sentence. A program of its own, so that the Mac job of a release builds little else
// (release.yml). The second user is sudo's (GitHub's machines), else podman's; without either the cases are skipped.

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

#include <unistd.h>

#include <catch2/catch_test_macros.hpp>

namespace fs = std::filesystem;

namespace {

const std::string kAnothers = "This Simplicial belongs to another user of this computer.\n";

int run(const std::string& command) { return std::system(command.c_str()); }

// What comes before a command to run it as root, as the user who called sudo, and as one more user ("": this one).
// Under podman this user is root, and the two others are of the users it has for its containers.
struct Users {
  bool sudo = run("sudo -n -u nobody true >/dev/null 2>&1") == 0;
  bool podman = !sudo && run("podman unshare setpriv --reuid=33 --clear-groups true >/dev/null 2>&1") == 0;
  std::string root = sudo ? "sudo -n " : "podman unshare ";
  std::string caller = sudo ? "" : "podman unshare setpriv --reuid=33 --clear-groups ";
  std::string caller_id = sudo ? std::to_string(::getuid()) : "33";
  std::string other = sudo ? "sudo -n -u nobody " : "podman unshare setpriv --reuid=34 --clear-groups ";
  // the other's number, for a program that isn't in podman's own numbers
  std::string other_id = sudo ? "id -u nobody" : "podman unshare awk '$1 == 1 { print $2 + 33 }' /proc/self/uid_map";
};
const Users& users() {
  static const Users all;
  if (!all.sudo && !all.podman) SKIP("neither sudo nor podman lets this be another user");
  return all;
}

// A folder of the test's own, in which root may write.
struct Folder {
  fs::path path;
  const std::string as_root = users().root;  // asked as it is made: what removes it mustn't skip
  Folder() {
    static int made = 0;
    path = fs::temp_directory_path() / ("pb_user_" + std::to_string(::getpid()) + "_" + std::to_string(++made));
    fs::create_directories(path);
  }
  ~Folder() { (void)run(as_root + "rm -rf '" + path.string() + "'"); }
  Folder(const Folder&) = delete;
  Folder& operator=(const Folder&) = delete;
};

std::string text_of(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

std::string output_of(const std::string& command) {
  const Folder tmp;
  CHECK(run(command + " > '" + (tmp.path / "output").string() + "'") == 0);
  return text_of(tmp.path / "output");
}

// A server of the engine's, run by the user that `as` makes, with `env` (NAME=value …), from here until it is gone.
struct Running {
  int port;
  std::string as;
  Folder dir;
  Running(std::string as_, const std::string& env, const std::string& command) : as(std::move(as_)) {
    static int next = 26500 + ::getpid() % 400;
    port = next++;
    const std::string own = dir.path.string();
    (void)run(as + "env PAPERBOAT_HOME='" + own + "/home' PAPERBOAT_RUNTIME_DIR='" + own +
              "/run' PAPERBOAT_BIN=false " + env + " sh -c 'echo $$ > \"" + own + "/pid\"; exec " + command +
              " --port " + std::to_string(port) + "' > '" + own + "/log' 2>&1 &");
    for (int i = 0; i < 200 && !open(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    INFO(text_of(dir.path / "log"));
    REQUIRE(open());
  }
  ~Running() {
    (void)run(as + "kill " + text_of(dir.path / "pid"));
    for (int i = 0; i < 200 && open(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
  Running(const Running&) = delete;
  Running& operator=(const Running&) = delete;
  bool open() const { return run("bash -c ': <>/dev/tcp/127.0.0.1/" + std::to_string(port) + "' 2>/dev/null") == 0; }

  // What it answers, until it closes, to a GET of `path` by the user that `by` makes. A `socket` is opened and, behind
  // the handshake, closed.
  std::string answer(const std::string& by, const std::string& path, bool socket = false) const {
    std::string bytes = "GET " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\n";
    if (socket)
      bytes +=
          "Upgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
          "Sec-WebSocket-Version: 13\r\n\r\n" +
          std::string("\x88\x80\0\0\0\0", 6);
    else bytes += "Connection: close\r\n\r\n";
    const Folder tmp;
    std::ofstream(tmp.path / "bytes", std::ios::binary) << bytes;
    return output_of(by + "bash -c 'exec 3<>/dev/tcp/127.0.0.1/" + std::to_string(port) +
                     " && cat >&3 && cat <&3' < '" + (tmp.path / "bytes").string() + "'");
  }
};

void check_answered(const Running& station, const std::string& by) {
  INFO("asked by: " << by);
  CHECK(station.answer(by, "/variables.remote").starts_with("HTTP/1.1 200 OK"));
  CHECK(station.answer(by, "/", true).find("\"hello\"") != std::string::npos);
}

void check_refused(const Running& station, const std::string& by) {
  INFO("asked by: " << by);
  const std::string page = station.answer(by, "/variables.remote");
  CHECK(page.starts_with("HTTP/1.1 403"));
  CHECK(page.ends_with("\r\n\r\n" + kAnothers));
  // its socket: no hello, nor the open flow
  const std::string socket = station.answer(by, "/", true);
  CHECK(socket.ends_with(kAnothers));
  CHECK(socket.find("\"hello\"") == std::string::npos);
}

}  // namespace

TEST_CASE("a station answers the user it runs as, and a second user of the computer with one sentence") {
  const Users& who = users();  // first: a skip finds nothing made
  const std::string their_id = output_of(who.other_id);
  // SUDO_UID says something only to a station that runs as root
  const Running station("", "SUDO_UID=" + their_id.substr(0, their_id.find('\n')), PAPERBOAT_TEST_STATION);
  check_answered(station, "");
  check_refused(station, who.other);
}

TEST_CASE("a station started with sudo also answers the user who called sudo") {
  const Users& who = users();
  const std::string said = "SUDO_UID=" + who.caller_id;
  {
    const Running station(who.root, who.sudo ? "" : said, PAPERBOAT_TEST_STATION);  // sudo says it itself
    check_answered(station, who.root);
    check_answered(station, who.caller);
    check_refused(station, who.other);
  }
  for (const std::string bad : {"SUDO_UID=", "SUDO_UID=0", "SUDO_UID=-1", "SUDO_UID=root"}) {
    INFO(bad);
    check_refused(Running(who.root, bad, PAPERBOAT_TEST_STATION), who.caller);
  }
  check_refused(Running(who.root, said + "x", PAPERBOAT_TEST_STATION), who.caller);
}

TEST_CASE("the page server answers the user it runs as, and a second user of the computer with one sentence") {
  const Users& who = users();
  const Folder root;
  fs::create_directories(root.path / "web" / "dist");
  fs::create_directories(root.path / "engine" / "toolkit");
  std::ofstream(root.path / "commands.toml") << "";
  std::ofstream(root.path / "web" / "dist" / "index.html") << "<!doctype html>";
  const std::string env = "PAPERBOAT_ROOT='" + root.path.string() + "' PAPERBOAT_NO_SCRATCHPAD=1";
  const std::string start = std::string(PAPERBOAT_TEST_CLI) + " web start --folder \"" + root.path.string() + "\"";
  const auto check = [](const Running& server, const std::string& by, bool answered) {
    INFO("asked by: " << by);
    for (const std::string route : {"/", "/__paperboat/workspace"}) {
      INFO(route);
      const std::string answer = server.answer(by, route);
      CHECK(answer.starts_with(answered ? "HTTP/1.1 200 OK" : "HTTP/1.1 403"));
      CHECK(answer.ends_with("\r\n\r\n" + kAnothers) != answered);
    }
    CHECK(server.answer(by, "/__paperboat/share", true).ends_with(kAnothers) != answered);
  };
  {
    const Running server("", env, start);
    check(server, "", true);
    check(server, who.other, false);
  }
  {  // on every address (--host), where it is meant to be reached
    const Running server("", env, start + " --host 0.0.0.0");
    check(server, who.other, true);
  }
  {  // root's, which would write files as root: root's programs only
    const Running server(who.root, env + " SUDO_UID=" + who.caller_id, start);
    check(server, who.root, true);
    check(server, who.caller, false);
  }
}
