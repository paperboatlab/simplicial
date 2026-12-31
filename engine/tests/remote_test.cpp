// Julia and Python stations out of process (remote.cpp): a runtime's definitions read into the
// engine's, and, where PAPERBOATD names a paperboatd, each test station run headless through it.

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cerrno>
#include <condition_variable>
#include <csignal>
#include <map>
#include <memory>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <regex>
#include <sstream>
#include <string>
#include <thread>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
#include <mutex>
#include <optional>
#include <poll.h>
#include <vector>

#include <nlohmann/json.hpp>

#include "paperboat/core/process.hpp"
#include "paperboat/core/remote.hpp"
#include "paperboat/core/run.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "page_post.hpp"
#include "test_port.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;
using nlohmann::json;
namespace core = paperboat::core;
namespace fs = std::filesystem;

TEST_CASE("a runtime's definition reads into the engine's in each shorthand") {
  const auto def = core::remote_block_def("scale", nlohmann::ordered_json::parse(R"({
    "label": "Scale", "kind": "function", "description": "times a gain",
    "inputs": ["u", {"id": "w", "type": "vector", "dimension": 3}],
    "outputs": ["y"],
    "params": {"gain": 2, "on": true, "name": "x", "mode": {"default": "fast", "type": "enum", "options": ["slow", "fast"]}}
  })"));
  CHECK(def.type == "scale");
  CHECK(def.label == "Scale");
  REQUIRE(def.inputs.size() == 2);
  CHECK(def.inputs[1].type == "vector");
  CHECK(def.inputs[1].dimension == 3u);
  REQUIRE(def.params.size() == 4);
  CHECK(def.params[0].id == "gain");  // in the order given
  CHECK(def.params[0].default_value == 2.0);
  CHECK(def.params[1].type == "boolean");
  CHECK(def.params[2].type == "text");
  CHECK(def.params[2].default_text == "x");
  CHECK(def.params[3].type == "enum");
  CHECK(def.params[3].default_text == "fast");

  // Julia's Dict has no order: params as [id, default] pairs or {id, ...} objects.
  const auto pairs = core::remote_block_def(
      "p", nlohmann::ordered_json::parse(R"({"params": [["b", 1.0], {"id": "a", "default": 3}]})"));
  REQUIRE(pairs.params.size() == 2);
  CHECK(pairs.params[0].id == "b");
  CHECK(pairs.params[1].default_value == 3.0);
  CHECK(pairs.label == "p");

  const auto object = core::remote_object_def("mass", nlohmann::ordered_json::parse(R"({
    "base": "model", "props": {"m": 1}, "links": ["wall"],
    "block": {"inputs": ["f"], "outputs": ["x", {"id": "A0", "pin": "analog_in"}]}
  })"));
  CHECK(object.props.size() == 1);
  CHECK(object.links == std::vector<std::string>{"wall"});
  REQUIRE(object.block);
  CHECK(object.block->type == "mass");
  CHECK(object.block->kind == paperboat::toolkit::Kind::Probe);
  CHECK(object.block->outputs[0].pin.empty());
  CHECK(object.block->outputs[1].pin == "analog_in");

  CHECK_THROWS_WITH(core::remote_block_def("bad", nlohmann::ordered_json::parse(R"({"kind": "sink"})")),
                    ContainsSubstring("bad: kind"));
  CHECK_THROWS_WITH(core::remote_block_def("bad", nlohmann::ordered_json::parse(R"({"inputs": [3]})")),
                    ContainsSubstring("bad: inputs"));
  CHECK_THROWS_WITH(core::remote_block_def("bad", nlohmann::ordered_json::parse(R"({"params": [3]})")),
                    ContainsSubstring("bad: params"));
}

TEST_CASE("an output that a Python or Julia block's definition doesn't have is refused by name") {
  const auto def = core::remote_block_def(
      "heater", nlohmann::ordered_json::parse(R"({"inputs": ["u"], "outputs": ["power", {"id": "limits"}]})"));
  const auto out = core::remote_outputs(def, {{"power", 2.5}, {"limits", {0, 1}}});
  CHECK(paperboat::toolkit::get_or(out, "power") == 2.5);
  CHECK(out.size() == 2);
  CHECK(core::remote_outputs(def, {{"power", 1}}).size() == 1);  // one it leaves out reads as it did
  CHECK(core::remote_outputs(def, json()).empty());
  CHECK_THROWS_WITH(core::remote_outputs(def, {{"powr", 1}}),
                    "heater gives \"powr\", an output that its definition doesn't have (power?)");
  CHECK_THROWS_WITH(core::remote_outputs(def, {{"power", 1}, {"temperature", 1}}),
                    "heater gives \"temperature\", an output that its definition doesn't have");
  // a monitor gives what it shows
  const auto shows = core::remote_block_def("shows", nlohmann::ordered_json::parse(R"({"kind": "monitor"})"));
  CHECK(core::remote_outputs(shows, {{"value", 1}}).size() == 1);
  CHECK_THROWS_WITH(core::remote_outputs(shows, {{"text", 1}}), ContainsSubstring("shows gives \"text\""));
}

namespace {

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

bool receive_exact(int fd, char* out, std::size_t size, std::chrono::milliseconds timeout) {
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (size) {
    const auto left =
        std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
    if (left <= std::chrono::milliseconds::zero()) return false;
    pollfd ready{fd, POLLIN, 0};
    const int polled = ::poll(&ready, 1, static_cast<int>(left.count()));
    if (polled <= 0) return false;
    const ssize_t got = ::recv(fd, out, size, 0);
    if (got <= 0) return false;
    out += got;
    size -= static_cast<std::size_t>(got);
  }
  return true;
}

bool receive_line(int fd, std::string& line, std::chrono::milliseconds timeout = std::chrono::seconds(3)) {
  line.clear();
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  for (;;) {
    const auto left =
        std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
    if (left <= std::chrono::milliseconds::zero()) return false;
    pollfd ready{fd, POLLIN, 0};
    const int polled = ::poll(&ready, 1, static_cast<int>(left.count()));
    if (polled <= 0) return false;
    char c = 0;
    if (::recv(fd, &c, 1, 0) != 1) return false;
    if (c == '\n') return true;
    line += c;
  }
}

bool send_bytes(int fd, std::string_view text) {
  while (!text.empty()) {
    const ssize_t sent = ::send(fd, text.data(), text.size(), MSG_NOSIGNAL);
    if (sent <= 0) return false;
    text.remove_prefix(static_cast<std::size_t>(sent));
  }
  return true;
}

void suppress_sigpipe(int fd) {
#ifdef SO_NOSIGPIPE
  int one = 1;
  ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#else
  (void)fd;
#endif
}

// A connection a stand-in daemon hands on: the socket, and the first line it said.
struct Said {
  int fd = -1;
  std::string line;
};

// A stand-in daemon's socket, which is paperboatd's list of what runs too, where each start's stage is: a connection that
// asks about that is answered here, and every other is handed on.
class Front {
 public:
  explicit Front(int listener) : accepts_([this, listener](std::stop_token stop) { accept_on(listener, stop); }) {}
  ~Front() { stop(); }

  // The first connection that says `op`; none after `wait`, or once stopped.
  Said take(const std::string& op, std::chrono::milliseconds wait) {
    std::unique_lock lock(mutex_);
    cv_.wait_for(lock, wait, [&] { return stopped_ || handed_.contains(op); });
    return handed_.contains(op) ? handed_.at(op) : Said{};
  }
  bool lists(std::size_t count, std::chrono::milliseconds wait) {
    std::unique_lock lock(mutex_);
    return cv_.wait_for(lock, wait, [&] { return listed_.size() == count; });
  }
  void stop() {
    std::lock_guard lock(mutex_);
    stopped_ = true;
    cv_.notify_all();
  }

 private:
  void accept_on(int listener, std::stop_token stop) {
    while (!stop.stop_requested()) {
      pollfd ready{listener, POLLIN, 0};
      if (::poll(&ready, 1, 50) <= 0) continue;
      const int fd = ::accept(listener, nullptr, nullptr);
      if (fd < 0) return;
      peers_.emplace_back([this, fd](std::stop_token end) { answer(fd, end); });
    }
  }
  void answer(int fd, std::stop_token end) {
    std::string line;
    while (!end.stop_requested()) {
      pollfd said{fd, POLLIN, 0};
      if (::poll(&said, 1, 50) <= 0) continue;
      if (!receive_line(fd, line)) break;
      const json m = json::parse(line, nullptr, false);
      const std::string op = m.is_object() ? m.value("op", "") : std::string();
      std::unique_lock lock(mutex_);
      if (op == "subscribe" || op == "acquire") {
        handed_.emplace(op, Said{fd, line});
        cv_.notify_all();
        return;  // the stand-in has it from here
      }
      const json args = m.value("args", json::object());
      json result = json::object();
      if (op == "hello") result = {{"features", {"holds"}}};
      if (op == "station.hold") listed_[args.value("port", 0)] = args;
      if (op == "station.drop") listed_.erase(args.value("port", 0));
      if (op == "station.list") {
        result = json::array();
        for (const auto& [port, entry] : listed_) result.push_back(entry);
      }
      cv_.notify_all();
      lock.unlock();
      send_bytes(fd, json{{"id", m.value("id", -1LL)}, {"ok", true}, {"result", result}}.dump() + "\n");
    }
    ::close(fd);
  }

  std::mutex mutex_;
  std::condition_variable cv_;
  bool stopped_ = false;
  std::map<std::string, Said> handed_;
  std::map<int, json> listed_;  // by port
  std::vector<std::jthread> peers_;
  std::jthread accepts_;  // last: joined before what it fills goes
};

std::string remote_frame(const json& message) {
  const std::string body = message.dump();
  const auto size = static_cast<std::uint32_t>(body.size());
  std::string frame{static_cast<char>(size), static_cast<char>(size >> 8), static_cast<char>(size >> 16),
                    static_cast<char>(size >> 24)};
  frame += body;
  return frame;
}

bool receive_remote_frame(int fd, json& message, std::chrono::milliseconds timeout = std::chrono::seconds(3)) {
  unsigned char size[4] = {};
  if (!receive_exact(fd, reinterpret_cast<char*>(size), sizeof size, timeout)) return false;
  const std::uint32_t count = std::uint32_t{size[0]} | std::uint32_t{size[1]} << 8 | std::uint32_t{size[2]} << 16 |
                              std::uint32_t{size[3]} << 24;
  std::string body(count, '\0');
  if (!receive_exact(fd, body.data(), body.size(), timeout)) return false;
  message = json::parse(body, nullptr, false);
  return !message.is_discarded();
}

// The paperboatd PAPERBOATD names, never one installed on this computer; empty without it. It and the podman it starts
// runtimes in are a sandbox's own, never the user's: refused outside one (scripts/test.sh runs in one: scripts/sandbox.sh --)
fs::path daemon() {
  const char* named = std::getenv("PAPERBOATD");
  if (!named || !*named) return {};
  if (std::system("'" SIMPLICIAL_SANDBOX "' --check") != 0)
    FAIL("PAPERBOATD is set but this is not a sandbox: run scripts/test.sh");
  return named;
}

// <build>/tests/paperboat_tests -> <build>/tools/simplicial-engine
fs::path engine() {
  return paperboat::platform::exe_path().parent_path().parent_path() / "tools" / "simplicial-engine";
}

fs::path fixtures() { return fs::path(__FILE__).parent_path() / "remote-stations"; }

}  // namespace

// Needs PAPERBOATD with its runtimes (an installed Paperboat's) and one it can start (podman, docker or the language on
// PATH): skipped without. A daemon of its own, in a short folder (a socket's path has a limit).
TEST_CASE("a Julia and a Python station run out of process and leave no runtime behind", "[remote]") {
  const fs::path paperboatd = daemon();
  if (paperboatd.empty()) SKIP("no PAPERBOATD: set it to a paperboatd (an installed one is not taken)");
  const fs::path home = fs::path("/tmp") / ("pbrt-" + std::to_string(getpid()));
  fs::remove_all(home);
  fs::create_directories(home / "run");
  const std::vector<std::pair<std::string, std::string>> env = {{"PAPERBOAT_RUNTIME_DIR", (home / "run").string()},
                                                                {"PAPERBOAT_HOME", (home / "home").string()},
                                                                {"PAPERBOATD", paperboatd.string()}};
  // Started here, so it ends here: the engine finds its socket and starts none of its own.
  const fs::path socket = home / "run" / "control.sock";
  const int daemon_pid = core::ProcessRunner::run_detached(
      {paperboatd.string(), "--socket", socket.string(), "--state", (home / "home" / "state").string()}, home, env,
      home / "paperboatd.log");
  REQUIRE(daemon_pid > 0);
  struct Stop {  // however the test ends: the daemon stops every runtime it started
    int pid;
    fs::path home;
    ~Stop() {
      core::ProcessRunner::kill_pid(pid, SIGTERM, 10000);
      fs::remove_all(home);
    }
  } stop{daemon_pid, home};
  for (int i = 0; i < 200 && !fs::exists(socket); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));

  for (const char* language : {"python", "julia"}) {
    DYNAMIC_SECTION(language) {
      const auto run =
          core::ProcessRunner::run_sync({engine().string(), "host", (fixtures() / language).string(), "--run"},
                                        fixtures(), env, std::chrono::minutes(10));
      INFO(run.stderr_text);
      // one built from Paperboat's source for the list of what runs (scripts/build_pbr_service.sh) has no runtime
      if (run.stderr_text.find("(known: none)") != std::string::npos) SKIP("this paperboatd has no runtime");
      REQUIRE(run.exit_code == 0);
      std::map<std::string, double> last;
      std::string status;
      json arm;  // the mesh from a file, as the scene first has it
      for (std::size_t at = 0; at < run.stdout_text.size();) {
        const std::size_t end = std::min(run.stdout_text.find('\n', at), run.stdout_text.size());
        const json m = json::parse(run.stdout_text.substr(at, end - at), nullptr, false);
        at = end + 1;
        if (!m.is_object()) continue;
        if (m.value("type", "") == "signal" && m["v"].is_number()) last[m["node"]] = m["v"];
        if (m.value("type", "") == "run.finished") status = m.value("status", "");
        if (m.contains("entities") && arm.is_null())
          for (const auto& e : m["entities"])
            if (e.value("src", "") == "meshes/arm.stl") arm = e;
      }
      CHECK(status == "done");
      CHECK_THAT(last["result"], WithinAbs(6.0, 1e-9));  // a block: 2 × 3
      CHECK_THAT(last["plot"], WithinAbs(std::cos(2.0 * 1.0), 1e-3));  // a model: cos(2t), k = 4, at t = 1 s
      CHECK_THAT(last["counted"], WithinAbs(100.0, 1e-9));  // "discrete": one more each of the 100 steps
      CHECK_THAT(last["summed"], WithinAbs(3.0, 1e-9));  // beside it, an Integrator on the run's rk4
      CHECK(arm.is_object());
      CHECK_FALSE(arm.contains("color"));  // the station gives none: the file's own

      // an object whose definition names a solver other than "discrete" isn't started, and is told why by name
      const fs::path stale = home / "stale";
      fs::remove_all(stale);
      fs::copy(fixtures() / language, stale, fs::copy_options::recursive);
      std::stringstream read;
      read << std::ifstream(stale / "descriptor.toml").rdbuf();
      std::string descriptor = read.str();
      descriptor.replace(descriptor.find("objects = ["), 11, "objects = [{ id = \"old\", type = \"old\" }, ");
      std::ofstream(stale / "descriptor.toml") << descriptor;
      const auto refused = core::ProcessRunner::run_sync({engine().string(), "host", stale.string(), "--run"}, stale,
                                                         env, std::chrono::minutes(10));
      CHECK(refused.exit_code != 0);
      CHECK_THAT(refused.stdout_text + refused.stderr_text,
                 ContainsSubstring("old: invalid graph: the run's solver integrates it now: delete the word"));

      // The runtime ends with the station: shutdown, then the container goes (--rm).
      std::smatch found;
      const std::string err = run.stderr_text;
      if (std::regex_search(err, found, std::regex(R"( on (podman|docker) \(([^)]+)\))"))) {
        const std::string backend = found[1], instance = found[2];
        const auto listed = [&](bool all) {
          std::vector<std::string> ps = {backend, "ps", "-q", "--filter", "name=^" + instance + "$"};
          if (all) ps.insert(ps.begin() + 2, "-a");
          return !core::ProcessRunner::run_sync(ps).stdout_text.empty();
        };
        bool kept = true;
        for (int i = 0; i < 100 && kept; ++i) {
          kept = listed(true);
          if (kept) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        // the station ends its runtime (release with stop, paperboat#66); an older paperboatd keeps it warm
        if (kept)
          WARN(instance << " is still there: this paperboatd keeps a released runtime warm for its idle timeout");
        else SUCCEED("the runtime and its container are gone");
      }
    }
  }
}

namespace {

// paperboatd's version (`paperboatd --version`: "paperboatd 0.2.0-beta.9") as {major, minor, patch, beta}; a release
// is beta 1000. Empty when it says none.
std::vector<int> daemon_version(const fs::path& paperboatd) {
  const auto r = core::ProcessRunner::run_sync({paperboatd.string(), "--version"});
  std::smatch m;
  if (!std::regex_search(r.stdout_text, m, std::regex(R"((\d+)\.(\d+)\.(\d+)(?:-beta\.(\d+))?)"))) return {};
  return {std::stoi(m[1]), std::stoi(m[2]), std::stoi(m[3]), m[4].matched ? std::stoi(m[4]) : 1000};
}

void write_file(const fs::path& p, const std::string& text) {
  fs::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}

std::string read_file(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Every file under `dir` and what it holds.
std::map<std::string, std::string> snapshot(const fs::path& dir) {
  std::map<std::string, std::string> out;
  for (const auto& e : fs::recursive_directory_iterator(dir))
    out[e.path().lexically_relative(dir).generic_string() + (e.is_directory() ? "/" : "")] =
        e.is_regular_file() ? read_file(e.path()) : "";
  return out;
}

}  // namespace

// An example's station asks for a read-only lease (paperboat#85): paperboatd (0.2.0-beta.9 or later) holds the runtime
// to it, here on the native backend (Landlock). Its code can write where it may (the lease's work folder, the user's
// cache) but not into the example, by absolute path: the runtime says why, and the example stays byte for byte as it
// was (git status clean). Its copy, the user's, is written as before. Needs paperboatd (PAPERBOATD) and python3.
TEST_CASE("an example's station can't write into the example, even natively by absolute path", "[remote]") {
  const fs::path paperboatd = daemon();
  if (paperboatd.empty()) SKIP("no PAPERBOATD: set it to a paperboatd (an installed one is not taken)");
  if (daemon_version(paperboatd) < std::vector<int>{0, 2, 0, 9})
    SKIP(paperboatd.string() << " is older than 0.2.0-beta.9: no read-only leases");
  if (!core::ProcessRunner::run_sync({"python3", "--version"}).ok()) SKIP("no python3 for the native backend");
  const fs::path home = fs::path("/tmp") / ("pbro-" + std::to_string(getpid()));
  fs::remove_all(home);
  fs::create_directories(home / "run");
  const fs::path root = home / "examples", example = root / "simplicial" / "00-writes",
                 cache = home / "home" / "cache" / "simplicial";
  fs::create_directories(cache);

  // the example: a block that writes where it may, then one that writes into the example by its absolute path
  write_file(example / "station.toml",
             "[station]\nformat = 0\nname = \"writes\"\nlanguage = \"python\"\nrun = \"station.py\"\n"
             "descriptor = \"descriptor.toml\"\n\n[run]\nduration = 0.05\n");
  write_file(
      example / "descriptor.toml",
      "domain = \"remote_writes\"\nimport = [\"base\", \"board\"]\n\n[graph]\nnodes = [\n"
      "  { id = \"keep\", type = \"keep\" },\n  { id = \"into\", type = \"into\" },\n"
      "  { id = \"result\", type = \"display\" },\n]\nedges = [\n"
      "  { from = [\"keep\", \"y\"], to = [\"into\", \"u\"] },\n  { from = [\"into\", \"y\"], to = [\"result\", \"in\"] },\n]\n");
  write_file(
      example / "station.py",
      "import os\nimport paperboat_runtime as pb\n\nCACHE = " + json(cache.string()).dump() +
          "\n\n\n"
          "class Keep:\n    def step(self, ctx, inputs):\n"
          "        with open(\"out.txt\", \"w\") as f:  # the working directory\n            f.write(\"work\\n\")\n"
          "        with open(os.path.join(CACHE, \"kept.txt\"), \"w\") as f:\n            f.write(\"cache\\n\")\n"
          "        return {\"y\": 1.0}\n\n\n"
          "class Into:\n    def step(self, ctx, inputs):\n"
          "        here = os.path.dirname(os.path.abspath(__file__))  # the example itself\n"
          "        with open(os.path.join(here, \"written.txt\"), \"w\") as f:\n            f.write(\"into the example\\n\")\n"
          "        return {\"y\": inputs.get(\"u\", 0.0)}\n\n\n"
          "pb.register(\"keep\", Keep, definition={\"label\": \"Keep\", \"outputs\": [\"y\"]})\n"
          "pb.register(\"into\", Into, definition={\"label\": \"Into\", \"inputs\": [\"u\"], \"outputs\": [\"y\"]})\n");
  const fs::path mine = home / "mine" / "00-writes";  // its copy, before the example is run
  fs::create_directories(mine.parent_path());
  fs::copy(example, mine, fs::copy_options::recursive);
  const auto git = [&](std::vector<std::string> a) {
    // no upkeep after the commit: it holds a lock file for a moment, which `before` would have and the example not
    a.insert(a.begin(), {"git", "-C", root.string(), "-c", "user.name=test", "-c", "user.email=test@localhost", "-c",
                         "maintenance.auto=false"});
    return core::ProcessRunner::run_sync(a);
  };
  const bool tracked = git({"init", "-q"}).ok() && git({"add", "-A"}).ok() && git({"commit", "-qm", "examples"}).ok();
  const auto before = snapshot(root);

  // the platform as `paperboat example open` leaves it: the example's id, and a CLI whose list has its root
  const fs::path cli = home / "paperboat";
  write_file(cli, "#!/bin/sh\n[ \"$1 $2\" = \"example list\" ] || exit 2\ncat <<'EOF'\n" +
                      json::array({{{"id", "simplicial/00-writes"},
                                    {"name", "00 Writes"},
                                    {"app", "simplicial"},
                                    {"path", example.string()},
                                    {"root", root.string()}}})
                          .dump() +
                      "\nEOF\n");
  fs::permissions(cli, fs::perms::owner_all);
  const std::vector<std::pair<std::string, std::string>> env = {{"PAPERBOAT_RUNTIME_DIR", (home / "run").string()},
                                                                {"PAPERBOAT_HOME", (home / "home").string()},
                                                                {"PAPERBOATD", paperboatd.string()},
                                                                {"PAPERBOAT_BIN", cli.string()}};
  auto as_example = env;
  as_example.emplace_back("PAPERBOAT_EXAMPLE", "simplicial/00-writes");

  // a daemon of its own, native only; started here, so it ends here (with every runtime it started)
  const fs::path socket = home / "run" / "control.sock";
  auto daemon_env = env;
  daemon_env.emplace_back("PAPERBOAT_BACKENDS", "native");
  const int daemon_pid = core::ProcessRunner::run_detached(
      {paperboatd.string(), "--socket", socket.string(), "--state", (home / "home" / "state").string()}, home,
      daemon_env, home / "paperboatd.log");
  REQUIRE(daemon_pid > 0);
  struct Stop {
    int pid;
    fs::path home;
    ~Stop() {
      core::ProcessRunner::kill_pid(pid, SIGTERM, 10000);
      fs::remove_all(home);
    }
  } stop{daemon_pid, home};
  for (int i = 0; i < 200 && !fs::exists(socket); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));

  const auto run = [&](const fs::path& station, const std::vector<std::pair<std::string, std::string>>& e) {
    const auto r = core::ProcessRunner::run_sync({engine().string(), "host", station.string(), "--run"}, home, e,
                                                 std::chrono::minutes(5));
    std::string status;
    for (std::size_t at = 0; at < r.stdout_text.size();) {
      const std::size_t end = std::min(r.stdout_text.find('\n', at), r.stdout_text.size());
      const json m = json::parse(r.stdout_text.substr(at, end - at), nullptr, false);
      at = end + 1;
      if (m.is_object() && m.value("type", "") == "run.finished") status = m.value("status", "");
    }
    return std::pair{status, r.stdout_text + r.stderr_text};
  };

  const auto [status, said] = run(example, as_example);
  INFO(said);
  if (said.find("cannot keep a read-only project read-only here") != std::string::npos)
    SKIP("no Landlock here (Linux 5.19+)");
  if (said.find("(known: none)") != std::string::npos) SKIP("this paperboatd has no runtime");
  CHECK(said.find(" on native (") != std::string::npos);
  CHECK(status == "failed");
  CHECK(said.find("written.txt") != std::string::npos);
  CHECK(said.find("is read-only: it is an example; copy it") != std::string::npos);
  CHECK(read_file(cache / "kept.txt") == "cache\n");  // the user's cache is written as ever
  CHECK(snapshot(root) == before);
  if (tracked) CHECK(git({"status", "--porcelain", "--ignored"}).stdout_text.empty());

  // the copy is the user's: no read-only lease, and the same code writes into it
  const auto [copied, copy_said] = run(mine, env);
  INFO(copy_said);
  CHECK(copied == "done");
  CHECK(read_file(mine / "written.txt") == "into the example\n");
  CHECK(snapshot(root) == before);
}

// paperboat#258: a toolkit installed, updated or removed anywhere reaches the station.
TEST_CASE("a package change: the toolkits it changed, by whom; any other change is none of Simplicial's",
          "[packages]") {
  using paperboat::core::toolkit_change;
  const json changed = {
      {"event", "packages.changed"},
      {"kinds", {"julia-package", "toolkit"}},
      {"from", "launcher"},
      {"added",
       {{{"kind", "julia-package"}, {"name", "ControlSystems"}, {"version", "1.10.2"}, {"owners", {"control"}}},
        {{"kind", "toolkit"}, {"name", "control"}, {"version", "0.3.1"}, {"owners", {"control"}}}}},
      {"removed", json::array()},
      {"packages", {{{"name", "control"}, {"version", "0.3.1"}, {"was", "0.3.0"}}}}};
  const auto c = toolkit_change(changed, {"toolkit"});
  REQUIRE(c);
  CHECK(*c == json{{"added", {{{"kind", "toolkit"}, {"name", "control"}, {"version", "0.3.1"}}}},
                   {"removed", json::array()},
                   {"package", {{"name", "control"}, {"version", "0.3.1"}, {"was", "0.3.0"}}},
                   {"from", "launcher"}});
  CHECK_FALSE(toolkit_change(changed, {"modelica-library"}));  // no kind of ours
  // a package's subsystems are no toolkit: the page tells the two apart by their kind
  json subsystems = changed;
  subsystems["added"][1]["kind"] = "subsystem-library";
  const auto s = toolkit_change(subsystems, {"toolkit", "subsystem-library"});
  REQUIRE(s);
  CHECK((*s)["added"] == json::array({{{"kind", "subsystem-library"}, {"name", "control"}, {"version", "0.3.1"}}}));
  json julia_only = changed;
  julia_only["added"].erase(1);
  CHECK_FALSE(toolkit_change(julia_only, {"toolkit"}));  // its kinds name toolkit, but none came or went
  CHECK_FALSE(toolkit_change({{"event", "packages.failed"}, {"package", "control"}, {"why", "x"}},
                             {"toolkit"}));  // changed nothing
  CHECK_FALSE(toolkit_change({{"event", "runtime.exited"}}, {"toolkit"}));
}

// paperboat#663: Podman starting, failed or lacking its machine reaches every page.
TEST_CASE("an engine event: what the page says in words, and a lease's why_native; no other news", "[packages]") {
  using paperboat::core::engine_event;
  for (const char* name :
       {"engine.starting", "engine.started", "engine.start_failed", "engine.machine_missing", "engine.machine_made",
        "runtime.pulling", "runtime.pull_failed", "packages.native_only", "runtime.emulated", "list.changed"}) {
    const json e = {{"event", name}, {"engine", "podman"}};
    CHECK(engine_event(e) == e);
  }
  const json native = {{"event", "runtime.started"}, {"runtime", "python"}, {"why_native", "no machine"}};
  CHECK(engine_event(native) == native);
  CHECK_FALSE(engine_event({{"event", "runtime.started"}, {"runtime", "python"}, {"why_native", ""}}));  // every start
  CHECK_FALSE(engine_event({{"event", "runtime.exited"}}));
  CHECK_FALSE(engine_event({{"event", "packages.changed"}}));
  CHECK_FALSE(engine_event(json::array()));
  CHECK_FALSE(engine_event({{"event", 3}}));
}

TEST_CASE("a remote startup reads events off the lease and releases it normally", "[remote]") {
  const fs::path home = fs::temp_directory_path() / ("simplicial-start-events-" + std::to_string(::getpid()));
  const fs::path runtime_dir = home / "runtime";
  const fs::path ipc = home / "lease";
  fs::remove_all(home);
  fs::create_directories(runtime_dir);
  fs::create_directories(ipc);

  const char* old_runtime = std::getenv("PAPERBOAT_RUNTIME_DIR");
  const std::string previous_runtime = old_runtime ? old_runtime : "";
  ::setenv("PAPERBOAT_RUNTIME_DIR", runtime_dir.c_str(), 1);
  struct RestoreRuntime {
    std::string previous;
    ~RestoreRuntime() {
      if (previous.empty()) ::unsetenv("PAPERBOAT_RUNTIME_DIR");
      else ::setenv("PAPERBOAT_RUNTIME_DIR", previous.c_str(), 1);
    }
  } restore{previous_runtime};
  const char* named = std::getenv("PAPERBOATD");
  const std::string previous_daemon = named ? named : "";
  ::setenv("PAPERBOATD", "/nonexistent", 1);
  struct RestoreDaemon {
    std::string previous;
    ~RestoreDaemon() {
      if (previous.empty()) ::unsetenv("PAPERBOATD");
      else ::setenv("PAPERBOATD", previous.c_str(), 1);
    }
  } restore_daemon{previous_daemon};

  constexpr int station_port = 51351;
  constexpr int other_port = 51352;
  paperboat::core::StartingStation active{.name = "fake-python",
                                          .dir = home,
                                          .port = station_port,
                                          .pid = static_cast<int>(::getpid()),
                                          .state = "starting",
                                          .stage = "waiting",
                                          .started_at_ms = 0,
                                          .updated_at_ms = 0,
                                          .error = {},
                                          .missing = {}};
  paperboat::core::StationManager::write_start_record(active);

  int hold[2] = {-1, -1};
  REQUIRE(::pipe(hold) == 0);
  const pid_t other_pid = ::fork();
  REQUIRE(other_pid >= 0);
  if (other_pid == 0) {
    ::close(hold[1]);
    char c = 0;
    while (::read(hold[0], &c, 1) > 0) {
    }
    _exit(0);
  }
  ::close(hold[0]);
  struct HeldChild {
    int pipe;
    pid_t pid;
    ~HeldChild() {
      if (pipe >= 0) ::close(pipe);
      if (pid > 0) ::waitpid(pid, nullptr, 0);
    }
  } held{hold[1], other_pid};
  paperboat::core::StartingStation concurrent{.name = "fake-julia",
                                              .dir = home,
                                              .port = other_port,
                                              .pid = static_cast<int>(other_pid),
                                              .state = "starting",
                                              .stage = "waiting",
                                              .started_at_ms = 0,
                                              .updated_at_ms = 0,
                                              .error = {},
                                              .missing = {}};
  paperboat::core::StationManager::write_start_record(concurrent);

  const fs::path control_path = runtime_dir / "control.sock";
  const int listener = ::socket(AF_UNIX, SOCK_STREAM, 0);
  REQUIRE(listener >= 0);
  sockaddr_un control_addr{};
  control_addr.sun_family = AF_UNIX;
  const std::string control_name = control_path.string();
  std::memcpy(control_addr.sun_path, control_name.c_str(), control_name.size() + 1);
  REQUIRE(::bind(listener, reinterpret_cast<sockaddr*>(&control_addr), sizeof control_addr) == 0);
  REQUIRE(::listen(listener, 4) == 0);

  const fs::path runtime_path = ipc / "runtime.sock";
  const int runtime_listener = ::socket(AF_UNIX, SOCK_STREAM, 0);
  REQUIRE(runtime_listener >= 0);
  sockaddr_un runtime_addr{};
  runtime_addr.sun_family = AF_UNIX;
  const std::string runtime_name = runtime_path.string();
  std::memcpy(runtime_addr.sun_path, runtime_name.c_str(), runtime_name.size() + 1);
  REQUIRE(::bind(runtime_listener, reinterpret_cast<sockaddr*>(&runtime_addr), sizeof runtime_addr) == 0);
  REQUIRE(::listen(runtime_listener, 1) == 0);

  Front front(listener);
  REQUIRE(front.lists(2, std::chrono::seconds(5)));  // both starts are listed, by the process that holds them

  std::mutex daemon_mutex;
  std::condition_variable daemon_cv;
  int event_fd = -1;
  bool acquire_seen = false;
  bool allow_acquire = false;
  bool flood_ready = false;
  bool flood_backpressure = false;
  bool partial_mode = false;
  bool partial_ready = false;
  bool acquire_reply_sent = false;
  bool flood_closed = false;
  bool flood_timed_out = false;
  std::size_t flood_bytes = 0;
  std::chrono::steady_clock::time_point acquire_reply_at{};
  std::chrono::steady_clock::duration close_after_reply{};
  bool released = false;
  std::string daemon_error;
  std::jthread event_writer;
  std::jthread daemon_thread([&] {
    int lease_fd = -1;
    int subscribed_fd = -1;
    auto fail = [&](std::string message) {
      std::lock_guard lock(daemon_mutex);
      if (daemon_error.empty()) daemon_error = std::move(message);
      daemon_cv.notify_all();
    };
    const Said events = front.take("subscribe", std::chrono::seconds(3));
    subscribed_fd = events.fd;
    if (subscribed_fd < 0) {
      fail("the runtime start did not open a separate event connection");
      return;
    }
    suppress_sigpipe(subscribed_fd);
    const int send_buffer = 8192;
    ::setsockopt(subscribed_fd, SOL_SOCKET, SO_SNDBUF, &send_buffer, sizeof send_buffer);
    std::string line;
    if (!send_bytes(subscribed_fd, "{\"id\":1,\"ok\":true,\"result\":{}}\n")) {
      fail("the subscription reply was not read");
      ::close(subscribed_fd);
      return;
    }
    {
      std::lock_guard lock(daemon_mutex);
      event_fd = subscribed_fd;
      daemon_cv.notify_all();
    }

    const Said first = front.take("acquire", std::chrono::seconds(3));
    lease_fd = first.fd;
    if (lease_fd < 0) {
      fail("the lease connection did not send acquire");
      ::close(subscribed_fd);
      return;
    }
    suppress_sigpipe(lease_fd);
    const json acquire = json::parse(first.line);
    {
      std::unique_lock lock(daemon_mutex);
      acquire_seen = true;
      daemon_cv.notify_all();
      daemon_cv.wait_for(lock, std::chrono::seconds(3), [&] { return allow_acquire; });
      if (!allow_acquire) {
        daemon_error = "the test did not release the slow acquire";
        daemon_cv.notify_all();
        ::close(lease_fd);
        ::close(subscribed_fd);
        return;
      }
      partial_mode = true;
      daemon_cv.notify_all();
      daemon_cv.wait_for(lock, std::chrono::seconds(2), [&] { return partial_ready; });
      if (!partial_ready) {
        daemon_error = "the event writer did not reach its split-frame stream";
        daemon_cv.notify_all();
        ::close(lease_fd);
        ::close(subscribed_fd);
        return;
      }
      acquire_reply_at = std::chrono::steady_clock::now();
      acquire_reply_sent = true;
    }
    const json lease = {
        {"id", "fake-lease"}, {"ipc", ipc.string()}, {"backend", "podman"}, {"instance", "fake-python"}};
    if (!send_bytes(lease_fd, json{{"id", acquire.value("id", -1LL)}, {"ok", true}, {"result", lease}}.dump() + "\n")) {
      fail("the acquire reply was not delivered");
      ::close(lease_fd);
      ::close(subscribed_fd);
      return;
    }
    event_writer.join();  // the subscriber must close while the writer is still active

    if (!receive_line(lease_fd, line)) {
      fail("the lease connection closed before release");
      ::close(lease_fd);
      ::close(subscribed_fd);
      return;
    }
    const json release = json::parse(line, nullptr, false);
    if (!release.is_object() || release.value("op", "") != "release" ||
        !send_bytes(lease_fd,
                    json{{"id", release.value("id", -1LL)}, {"ok", true}, {"result", json::object()}}.dump() + "\n")) {
      fail("the normal release request was not handled");
      ::close(lease_fd);
      ::close(subscribed_fd);
      return;
    }
    {
      std::lock_guard lock(daemon_mutex);
      released = true;
      daemon_cv.notify_all();
    }
    ::close(lease_fd);
    ::close(subscribed_fd);
  });

  std::jthread runtime_thread([&] {
    pollfd ready{runtime_listener, POLLIN, 0};
    if (::poll(&ready, 1, 5000) <= 0) return;
    const int fd = ::accept(runtime_listener, nullptr, nullptr);
    if (fd < 0) return;
    send_bytes(fd, remote_frame({{"type", "hello"}, {"runtime", {{"version", "3.12.0"}}}}));
    json request;
    std::string error;
    if (receive_remote_frame(fd, request))
      send_bytes(
          fd, remote_frame({{"id", request.value("id", -1LL)}, {"ok", true}, {"result", {{"types", json::array()}}}}));
    while (receive_remote_frame(fd, request)) {
    }
    ::close(fd);
  });

  std::unique_ptr<paperboat::core::RemoteRuntime> remote;
  std::mutex station_mutex;
  std::condition_variable station_cv;
  bool station_done = false;
  std::string station_error;
  std::jthread station_thread([&] {
    try {
      remote = std::make_unique<paperboat::core::RemoteRuntime>("python", home, "station.py", nullptr,
                                                                std::chrono::seconds(0), station_port);
    } catch (const std::exception& error) {
      station_error = error.what();
    }
    {
      std::lock_guard lock(station_mutex);
      station_done = true;
      station_cv.notify_all();
    }
  });

  {
    std::unique_lock lock(daemon_mutex);
    daemon_cv.wait_for(lock, std::chrono::seconds(3), [&] { return acquire_seen || !daemon_error.empty(); });
  }
  auto stage = [&](int port) {
    const json stations = json::parse(paperboat::core::StationManager::status_json(std::to_string(port)))["stations"];
    return stations.empty() ? std::string() : stations[0].value("stage", "");
  };
  auto reaches_stage = [&](int port, const std::string& expected) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (std::chrono::steady_clock::now() < deadline) {
      if (stage(port) == expected) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return stage(port) == expected;
  };
  auto emit = [&](const json& message) {
    std::lock_guard lock(daemon_mutex);
    return event_fd >= 0 && send_bytes(event_fd, message.dump() + "\n");
  };

  const bool got_acquire = [&] {
    std::lock_guard lock(daemon_mutex);
    return acquire_seen;
  }();
  CHECK(got_acquire);
  if (got_acquire && emit({{"event", "engine.starting"}, {"engine", "podman"}})) {
    CHECK(reaches_stage(station_port, "podman"));
    CHECK(stage(other_port) == "waiting");  // a concurrent station has its own record
    CHECK(emit({{"event", "engine.machine_missing"}, {"engine", "podman"}}));
    CHECK(stage(station_port) == "podman");  // a missing machine from another start is not progress for this one
    CHECK(emit({{"event", "runtime.pulling"}, {"runtime", "julia@1.11.9"}}));
    CHECK(stage(station_port) == "podman");  // another runtime's event cannot change this start
    CHECK(emit({{"event", "engine.started"}, {"engine", "podman"}}));
    CHECK(reaches_stage(station_port, "runtime:python"));
    CHECK(emit({{"event", "runtime.pulling"}, {"runtime", "python@3.12"}}));
    CHECK(reaches_stage(station_port, "runtime:python@3.12"));
    // a container that runs isn't a runtime that answers: the window goes on naming it, also with no news before this
    CHECK(emit({{"event", "engine.starting"}, {"engine", "podman"}}));
    CHECK(reaches_stage(station_port, "podman"));
    CHECK(emit({{"event", "runtime.started"}, {"runtime", "python@3.12"}}));
    CHECK(reaches_stage(station_port, "runtime:python@3.12"));
    CHECK(stage(other_port) == "waiting");
  }

  event_writer = std::jthread([&] {
    int fd = -1;
    {
      std::lock_guard lock(daemon_mutex);
      fd = event_fd;
    }
    if (fd < 0) return;
    const int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags >= 0) ::fcntl(fd, F_SETFL, flags | O_NONBLOCK);

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);  // test watchdog
    enum class WriteResult { sent, closed, timed_out };
    bool announce_partial = false;
    auto send_fragment = [&](std::string_view data) {
      while (!data.empty()) {
        if (std::chrono::steady_clock::now() >= deadline) return WriteResult::timed_out;
        const ssize_t sent = ::send(fd, data.data(), data.size(), MSG_NOSIGNAL);
        if (sent > 0) {
          data.remove_prefix(static_cast<std::size_t>(sent));
          {
            std::lock_guard lock(daemon_mutex);
            flood_bytes += static_cast<std::size_t>(sent);
            if (flood_bytes >= 16 * 1024 && flood_backpressure) flood_ready = true;
            daemon_cv.notify_all();
          }
          continue;
        }
        if (sent < 0 && errno == EINTR) continue;
        if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
          std::lock_guard lock(daemon_mutex);
          flood_backpressure = true;
          if (flood_bytes >= 16 * 1024) flood_ready = true;
          if (announce_partial) partial_ready = true;
          daemon_cv.notify_all();
          continue;
        }
        return WriteResult::closed;
      }
      return WriteResult::sent;
    };
    auto finish = [&](bool timed_out) {
      if (timed_out) ::shutdown(fd, SHUT_RDWR);  // release a broken reader so the test itself stays bounded
      std::lock_guard lock(daemon_mutex);
      flood_timed_out = timed_out;
      flood_closed = !timed_out;
      if (acquire_reply_sent) close_after_reply = std::chrono::steady_clock::now() - acquire_reply_at;
      daemon_cv.notify_all();
    };
    auto send_or_finish = [&](std::string_view data) {
      const WriteResult result = send_fragment(data);
      if (result == WriteResult::sent) return true;
      finish(result == WriteResult::timed_out);
      return false;
    };

    const std::string one_event = R"({"event":"packages.changed"})"
                                  "\n";
    std::string event_batch;
    event_batch.reserve(64 * 1024);
    while (event_batch.size() < 64 * 1024) event_batch += one_event;
    while (true) {
      {
        std::lock_guard lock(daemon_mutex);
        if (partial_mode) break;
      }
      if (!send_or_finish(event_batch)) return;
    }

    const std::string partial = R"({"event":"packages.changed"})";
    const std::string partial_padding(64 * 1024, ' ');
    if (!send_or_finish("\n") || !send_or_finish(partial)) return;
    announce_partial = true;
    if (!send_or_finish(partial_padding)) return;
    while (true) {
      if (!send_or_finish("\n") || !send_or_finish(event_batch)) return;
    }
  });

  {
    std::unique_lock lock(daemon_mutex);
    daemon_cv.wait_for(lock, std::chrono::seconds(2), [&] { return flood_ready || !daemon_error.empty(); });
    CHECK(flood_ready);
    allow_acquire = true;
    daemon_cv.notify_all();
  }
  {
    std::unique_lock lock(station_mutex);
    station_cv.wait_for(lock, std::chrono::seconds(5), [&] { return station_done; });
  }
  const bool constructed = [&] {
    std::lock_guard lock(station_mutex);
    return station_done && station_error.empty() && remote != nullptr;
  }();
  CHECK(constructed);

  {
    std::unique_lock lock(daemon_mutex);
    daemon_cv.wait_for(lock, std::chrono::seconds(1), [&] { return flood_closed || flood_timed_out; });
    CHECK(flood_closed);
    CHECK_FALSE(flood_timed_out);
    CHECK(flood_backpressure);
    CHECK(flood_bytes >= 16 * 1024);
    CHECK(acquire_reply_sent);
    CHECK(close_after_reply < std::chrono::milliseconds(1500));
  }
  CHECK(stage(station_port) == "connecting");  // closing its progress reader preserves the last useful stage
  CHECK(stage(other_port) == "waiting");

  bool subscriber_closed = false;
  if (event_fd >= 0) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    char chunk[4096];
    while (std::chrono::steady_clock::now() < deadline) {
      const ssize_t count = ::recv(event_fd, chunk, sizeof chunk, 0);
      if (count == 0) {
        subscriber_closed = true;
        break;
      }
      if (count > 0) continue;  // queued events precede EOF on the subscriber
      if (errno == ECONNRESET || errno == ENOTCONN) {
        subscriber_closed = true;
        break;
      }
      if (errno == EINTR) continue;
      if (errno != EAGAIN && errno != EWOULDBLOCK) break;
      pollfd ready{event_fd, POLLIN | POLLHUP, 0};
      const auto left =
          std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
      if (::poll(&ready, 1, static_cast<int>(left.count())) <= 0) break;
    }
  }
  CHECK(subscriber_closed);
  if (event_fd >= 0) {
    timeval timeout{0, 250000};
    ::setsockopt(event_fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
    const std::string backlog =
        json{{"event", "packages.changed"}, {"noise", std::string(2 * 1024 * 1024, 'x')}}.dump() + "\n";
    const auto before = std::chrono::steady_clock::now();
    CHECK_FALSE(send_bytes(event_fd, backlog));
    CHECK(std::chrono::steady_clock::now() - before < std::chrono::seconds(1));
  }
  remote.reset();  // the persistent lease connection still receives release after the event client is gone
  station_thread.join();
  daemon_thread.join();
  runtime_thread.join();

  {
    std::lock_guard lock(daemon_mutex);
    CHECK(released);
    CHECK(daemon_error.empty());
  }
  CHECK(station_error.empty());
  paperboat::core::StartingStation retry{.name = "fake-python-retry",
                                         .dir = home,
                                         .port = station_port,
                                         .pid = static_cast<int>(other_pid),
                                         .state = "starting",
                                         .stage = "waiting",
                                         .started_at_ms = 0,
                                         .updated_at_ms = 0,
                                         .error = {},
                                         .missing = {}};
  paperboat::core::StationManager::write_start_record(retry);
  CHECK_FALSE(paperboat::core::StationManager::update_start_stage(station_port, "podman", active.pid));
  CHECK(stage(station_port) == "waiting");  // a delayed event from the prior attempt cannot rewrite a retry
  paperboat::core::StationManager::remove_start_record(active.pid);
  paperboat::core::StationManager::remove_start_record(static_cast<int>(other_pid));
  ::close(listener);
  ::close(runtime_listener);
  fs::remove_all(home);
}

TEST_CASE(
    "the station follows a running paperboatd: subscribes, passes each toolkit change on, and says when it missed some",
    "[packages]") {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / ("simplicial-watch-" + std::to_string(::getpid()));
  fs::create_directories(dir);
  const char* had = std::getenv("PAPERBOAT_RUNTIME_DIR");
  const std::string before = had ? had : "";
  ::setenv("PAPERBOAT_RUNTIME_DIR", dir.c_str(), 1);
  ::unsetenv("PAPERBOAT_USES");
  // a paperboatd of the test's own: the socket, one subscriber, one event
  const int listener = ::socket(AF_UNIX, SOCK_STREAM, 0);
  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  const std::string sock = (dir / "control.sock").string();
  std::memcpy(addr.sun_path, sock.c_str(), sock.size() + 1);
  REQUIRE(::bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0);
  REQUIRE(::listen(listener, 1) == 0);
  std::mutex m;
  std::vector<json> got, told;
  {
    paperboat::core::PackageWatch watch(
        [&](const json& c) {
          std::lock_guard l(m);
          got.push_back(c);
        },
        [&](const json& e) {
          std::lock_guard l(m);
          told.push_back(e);
        });
    const int fd = ::accept(listener, nullptr, nullptr);
    REQUIRE(fd >= 0);
    char buf[256] = {};
    const ssize_t n = ::recv(fd, buf, sizeof buf - 1, 0);
    CHECK(json::parse(std::string(buf, n > 0 ? static_cast<std::size_t>(n) : 0))["op"] == "subscribe");
    const std::string ok = "{\"id\":1,\"ok\":true,\"result\":{}}\n";
    const std::string event =
        json{{"event", "packages.changed"}, {"kinds", {"toolkit"}},
             {"from", "terminal"},          {"added", {{{"kind", "toolkit"}, {"name", "mpc"}, {"version", "0.1.2"}}}},
             {"removed", json::array()},    {"packages", {{{"name", "mpc"}, {"version", "0.1.2"}, {"was", ""}}}}}
            .dump() +
        "\n";
    ::send(fd, ok.data(), ok.size(), 0);
    ::send(fd, event.data(), event.size(), 0);
    for (int i = 0; i < 50; ++i) {
      {
        std::lock_guard l(m);
        if (!got.empty()) break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    {
      std::lock_guard l(m);
      CHECK(told.empty());  // it heard all there was
    }
    ::close(fd);
    // it went, and one runs again: the list may have changed meanwhile, so the page is told to ask
    const int again = ::accept(listener, nullptr, nullptr);
    REQUIRE(again >= 0);
    ::send(again, ok.data(), ok.size(), 0);
    for (int i = 0; i < 50; ++i) {
      {
        std::lock_guard l(m);
        if (!told.empty()) break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    ::close(again);
  }  // the watch stops with its owner
  ::close(listener);
  if (before.empty()) ::unsetenv("PAPERBOAT_RUNTIME_DIR");  // as it was, for the tests after this one
  else ::setenv("PAPERBOAT_RUNTIME_DIR", before.c_str(), 1);
  std::lock_guard l(m);
  CHECK(told == std::vector<json>{json::object({{"event", "list.changed"}})});
  REQUIRE(got.size() == 1);
  CHECK(got[0]["added"] == json{{{"kind", "toolkit"}, {"name", "mpc"}, {"version", "0.1.2"}}});
  CHECK(got[0]["from"] == "terminal");
  fs::remove_all(dir);
}

// A runtime that claims a reply past what a frame may hold is broken: refused before anything that size is made (#189).
// paperboatd's reply comes in two pieces, the first with an event before it: the control socket is read in blocks.
TEST_CASE("a runtime's frame over the cap is refused as a broken runtime", "[remote]") {
  const fs::path dir = fs::temp_directory_path() / ("simplicial-cap-" + std::to_string(::getpid()));
  fs::create_directories(dir);
  const char* had = std::getenv("PAPERBOAT_RUNTIME_DIR");
  const std::string before = had ? had : "";
  ::setenv("PAPERBOAT_RUNTIME_DIR", dir.c_str(), 1);
  const auto listen_at = [](const fs::path& path) {
    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::memcpy(addr.sun_path, path.c_str(), path.string().size() + 1);
    REQUIRE(::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0);
    REQUIRE(::listen(fd, 1) == 0);
    return fd;
  };
  const int control = listen_at(dir / "control.sock"), runtime = listen_at(dir / "runtime.sock");
  std::string asked;
  {
    // a paperboatd and a runtime of the test's own: the lease, the hello, then a length of 257 MiB
    std::jthread fake([&] {
      char in[4096];
      const int daemon = ::accept(control, nullptr, nullptr);
      if (const auto n = ::recv(daemon, in, sizeof in, 0); n > 0) asked.assign(in, static_cast<std::size_t>(n));
      const std::string reply =
          "{\"event\":\"x\"}\n" +
          json{{"id", 1}, {"ok", true}, {"result", {{"ipc", dir.string()}, {"id", "l1"}}}}.dump() + "\n";
      (void)::send(daemon, reply.data(), 20, 0);
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      (void)::send(daemon, reply.data() + 20, reply.size() - 20, 0);
      const int station = ::accept(runtime, nullptr, nullptr);
      const auto length = [&](std::size_t n) {  // u32, little endian
        const char bytes[] = {static_cast<char>(n), static_cast<char>(n >> 8), static_cast<char>(n >> 16),
                              static_cast<char>(n >> 24)};
        (void)::send(station, bytes, sizeof bytes, 0);
      };
      const std::string hello = R"({"type": "hello", "runtime": {"version": "0"}})";
      length(hello.size());
      (void)::send(station, hello.data(), hello.size(), 0);
      (void)::recv(station, in, sizeof in, 0);  // load
      length(std::size_t{257} << 20);
      ::close(station);
      ::close(daemon);
    });
    CHECK_THROWS_WITH([&] { core::RemoteRuntime r("python", dir, "station.py"); }(), ContainsSubstring("256 MiB"));
    ::shutdown(control, SHUT_RDWR);  // nobody came: the fake's accept ends
    ::shutdown(runtime, SHUT_RDWR);
  }
  ::close(control);
  ::close(runtime);
  // and what it asked paperboatd for: a runtime no other start of the station has, with the files as they are now
  const json request = json::parse(asked);
  CHECK(request["op"] == "acquire");
  CHECK(request["args"]["own"] == true);
  if (before.empty()) ::unsetenv("PAPERBOAT_RUNTIME_DIR");  // as it was, for the tests after this one
  else ::setenv("PAPERBOAT_RUNTIME_DIR", before.c_str(), 1);
  fs::remove_all(dir);
}

// A paperboatd and a runtime of the test's own: the lease, the hello, and never an answer to the load, as from a file
// that waits for ever, or ends its own thread. What paperboatd is asked after that is kept.
struct SilentRuntime {
  fs::path dir;
  bool prints;  // the file prints as it waits, without a pause
  std::string before;
  int control = -1, runtime = -1;
  std::atomic<int> daemon{-1}, station{-1};
  std::unique_ptr<Front> front;
  std::promise<void> load;
  std::promise<json> next;
  std::future<void> loading = load.get_future();
  std::future<json> asked = next.get_future();
  std::jthread fake;

  explicit SilentRuntime(const std::string& name, bool printing = false)
      : dir(fs::temp_directory_path() / ("simplicial-" + name + "-" + std::to_string(::getpid()))), prints(printing) {
    fs::create_directories(dir);
    if (const char* had = std::getenv("PAPERBOAT_RUNTIME_DIR")) before = had;
    ::setenv("PAPERBOAT_RUNTIME_DIR", dir.c_str(), 1);
    control = listen_at(dir / "control.sock");
    runtime = listen_at(dir / "runtime.sock");
    front = std::make_unique<Front>(control);
    fake = std::jthread([this] { answer(); });
  }
  SilentRuntime(const SilentRuntime&) = delete;
  SilentRuntime& operator=(const SilentRuntime&) = delete;
  ~SilentRuntime() {
    front->stop();
    for (const int fd : {control, runtime, daemon.load(), station.load()}) ::shutdown(fd, SHUT_RDWR);  // no more waits
    fake.join();
    front.reset();
    for (const int fd : {control, runtime, daemon.load(), station.load()}) ::close(fd);
    if (before.empty()) ::unsetenv("PAPERBOAT_RUNTIME_DIR");  // as it was, for the tests after this one
    else ::setenv("PAPERBOAT_RUNTIME_DIR", before.c_str(), 1);
    std::error_code ec;
    fs::remove_all(dir, ec);
  }

  static int listen_at(const fs::path& path) {
    const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::memcpy(addr.sun_path, path.c_str(), path.string().size() + 1);
    REQUIRE(::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0);
    REQUIRE(::listen(fd, 8) == 0);
    return fd;
  }
  void reply(int id, const json& result) const {
    const std::string line = json{{"id", id}, {"ok", true}, {"result", result}}.dump() + "\n";
    (void)::send(daemon, line.data(), line.size(), 0);
  }
  void frame(const std::string& text) const {
    const char length[] = {static_cast<char>(text.size()), 0, 0, 0};
    (void)::send(station, length, sizeof length, 0);
    (void)::send(station, text.data(), text.size(), 0);
  }
  void answer() {
    char in[4096];
    daemon = front->take("acquire", std::chrono::seconds(60)).fd;
    if (daemon < 0) return;
    reply(1, {{"ipc", dir.string()}, {"id", "l1"}});
    station = ::accept(runtime, nullptr, nullptr);
    frame(R"({"type": "hello", "runtime": {"version": "0"}})");
    if (::recv(station, in, sizeof in, 0) <= 0) return;  // load
    load.set_value();
    for (pollfd asks{daemon, POLLIN, 0}; prints && ::poll(&asks, 1, 20) == 0;)
      frame(R"({"type": "stream", "name": "stdout", "text": "waiting"})");
    const ssize_t n = ::recv(daemon, in, sizeof in, 0);
    const json got = n > 0 ? json::parse(in, in + n, nullptr, false) : json();
    if (got.is_object()) reply(got.value("id", 0), json::object());
    next.set_value(got);
  }

  // The runtime is given back to be stopped, within a few seconds: nothing of it is left.
  void check_stopped() {
    REQUIRE(asked.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
    const json got = asked.get();
    REQUIRE(got.is_object());
    CHECK(got["op"] == "release");
    CHECK(got["args"] == json{{"lease", "l1"}, {"stop", true}});
  }
};

TEST_CASE("a station's file that never finishes loading is given up in time, and its runtime stopped (#607)",
          "[remote]") {
  SilentRuntime silent("late");
  CHECK_THROWS_WITH([&] { core::RemoteRuntime r("python", silent.dir, "station.py", {}, std::chrono::seconds(1)); }(),
                    ContainsSubstring("station.py was still running after 1 s"));
  silent.check_stopped();
}

TEST_CASE("a station's file that prints all the time as it waits is given up in time too (#607)", "[remote]") {
  SilentRuntime printing("prints", true);
  CHECK_THROWS_WITH([&] { core::RemoteRuntime r("python", printing.dir, "station.py", {}, std::chrono::seconds(1)); }(),
                    ContainsSubstring("station.py was still running after 1 s"));
  printing.check_stopped();
}

TEST_CASE("only check and a window's start give up a station's file that hangs (#607)", "[remote]") {
  using namespace std::chrono_literals;
  CHECK(core::load_limit("python", true, false) == 2min);
  CHECK(core::load_limit("julia", true, false) == 10min);
  CHECK(core::load_limit("python", false, true) == 10min);
  CHECK(core::load_limit("julia", false, true) == 10min);
  CHECK(core::load_limit("python", false, false) == 0s);  // a terminal, a service, a headless run
}

TEST_CASE("a station's start says that its file is loading, and for how long (#607)", "[remote]") {
  SilentRuntime silent("loading");
  core::StartingStation start{.name = "lab",
                              .dir = silent.dir,
                              .port = 51397,
                              .pid = paperboat::platform::current_pid(),
                              .state = "starting",
                              .stage = "connecting",
                              .started_at_ms = 0,
                              .updated_at_ms = 0,
                              .error = {}};
  core::StationManager::write_start_record(start);
  auto starting = std::async(std::launch::async, [&] {
    core::RemoteRuntime r("python", silent.dir, "station.py", {}, std::chrono::seconds(3), 51397);
  });
  REQUIRE(silent.loading.wait_for(std::chrono::seconds(30)) == std::future_status::ready);
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  const json status = json::parse(core::StationManager::status_json("51397"));
  REQUIRE(status["stations"].size() == 1);
  CHECK(status["stations"][0]["stage"] == "loading:station.py");
  CHECK(status["stations"][0]["stage_elapsed"].get<double>() >= 0.2);
  CHECK(status["stations"][0]["stage_elapsed"].get<double>() < 3);
  CHECK_THROWS_WITH(starting.get(), ContainsSubstring("station.py was still running after 3 s"));
  core::StationManager::remove_start_record(start.pid);
}

// A paperboatd and a runtime of the test's own, which says it runs in a container: a block and a station object with a
// "file" param each, or the `types` given. What is asked to be made is kept, and every read() gives `reading`.
struct ContainerRuntime {
  fs::path dir;
  std::string before;
  int control = -1, runtime = -1;
  std::atomic<int> daemon{-1}, station{-1};
  std::mutex mutex;
  json made = json::array();
  json error;  // what a call is answered with, once set
  std::jthread leases, code;

  explicit ContainerRuntime(const std::string& backend, const json& types = {}, const json& reading = {})
      : dir(fs::canonical(fs::temp_directory_path()) / ("simplicial-in-" + backend + std::to_string(::getpid()))) {
    fs::create_directories(dir / "station" / "data");
    if (const char* had = std::getenv("PAPERBOAT_RUNTIME_DIR")) before = had;
    ::setenv("PAPERBOAT_RUNTIME_DIR", dir.c_str(), 1);
    control = SilentRuntime::listen_at(dir / "control.sock");
    runtime = SilentRuntime::listen_at(dir / "runtime.sock");
    leases = std::jthread([this, backend] {
      daemon = ::accept(control, nullptr, nullptr);
      char in[4096];
      for (ssize_t n = 0; (n = ::recv(daemon, in, sizeof in, 0)) > 0;) {  // a request a time: acquire, release
        const json asked = json::parse(in, in + n, nullptr, false);
        const json lease = {{"ipc", dir.string()}, {"id", "l1"}, {"backend", backend}};
        const std::string line = json{{"id", asked.value("id", 0)}, {"ok", true}, {"result", lease}}.dump() + "\n";
        (void)::send(daemon, line.data(), line.size(), 0);
      }
    });
    code = std::jthread([this, types, reading] {
      station = ::accept(runtime, nullptr, nullptr);
      frame({{"type", "hello"}, {"runtime", {{"version", "0"}}}});
      const json file =
          json::array({{{"id", "file"}, {"type", "file"}, {"default", ""}}, {{"id", "gain"}, {"default", 1}}});
      const json loaded =
          !types.is_null() ? types
                           : json::array({{{"name", "table"}, {"definition", {{"params", file}, {"outputs", {"y"}}}}},
                                          {{"name", "arm"}, {"definition", {{"base", "object"}, {"props", file}}}}});
      unsigned char len[4];
      while (::recv(station, len, 4, MSG_WAITALL) == 4) {
        std::string text(std::size_t{len[0]} | std::size_t{len[1]} << 8 | std::size_t{len[2]} << 16, '\0');
        if (::recv(station, text.data(), text.size(), MSG_WAITALL) != static_cast<ssize_t>(text.size())) return;
        const json asked = json::parse(text);
        json result = json::object();
        if (asked["op"] == "load") result["types"] = loaded;
        const json method = asked["op"] == "call" ? asked["args"]["method"] : json();
        if (const std::lock_guard lock(mutex); asked["op"] == "call" && !error.is_null()) {
          frame({{"id", asked["id"]}, {"ok", false}, {"error", error}});
          continue;
        }
        if (method == "initial" || method == "derivatives") result = json::array({0.0});
        if (method == "read") result = reading;
        if (asked["op"] == "new") {
          const std::lock_guard lock(mutex);
          made.push_back(asked["args"]);
          result["instance"] = made.size();
        }
        frame({{"id", asked["id"]}, {"ok", true}, {"result", result}});
      }
    });
  }
  ContainerRuntime(const ContainerRuntime&) = delete;
  ContainerRuntime& operator=(const ContainerRuntime&) = delete;
  ~ContainerRuntime() {
    for (const int fd : {control, runtime, daemon.load(), station.load()}) ::shutdown(fd, SHUT_RDWR);  // no more waits
    leases.join(), code.join();
    for (const int fd : {control, runtime, daemon.load(), station.load()}) ::close(fd);
    if (before.empty()) ::unsetenv("PAPERBOAT_RUNTIME_DIR");  // as it was, for the tests after this one
    else ::setenv("PAPERBOAT_RUNTIME_DIR", before.c_str(), 1);
    std::error_code ec;
    fs::remove_all(dir, ec);
  }
  void frame(const json& message) const {
    const std::string text = message.dump();
    const char length[] = {static_cast<char>(text.size()), static_cast<char>(text.size() >> 8), 0, 0};
    (void)::send(station, length, sizeof length, 0);
    (void)::send(station, text.data(), text.size(), 0);
  }
  json last() {
    const std::lock_guard lock(mutex);
    return made.empty() ? json() : made.back();
  }
  void fail(json with) {
    const std::lock_guard lock(mutex);
    error = std::move(with);
  }
};

TEST_CASE("an error of a Python or Julia block says the file and line of the station's code", "[remote]") {
  const auto [backend, there] =
      GENERATE(table<std::string, std::string>({{"podman", "/work/project"}, {"native", ""}}));
  ContainerRuntime fake(backend);
  const fs::path link = fake.dir / "linked";
  fs::create_directory_symlink(fake.dir / "station", link);
  core::RemoteRuntime runtime("julia", link, "station.jl");
  paperboat::toolkit::Registry registry;
  runtime.register_types(registry, "furuta");
  const auto block = registry.find("furuta/table")->make({{"gain", 2.0}}, {{"file", ""}});
  const std::string at = there.empty() ? link.string() : there;
  const auto said = [&](const std::string& type, const std::string& message, const std::string& traceback) {
    fake.fail({{"type", type}, {"message", message}, {"traceback", traceback}});
    try {
      block->step({}, {});
    } catch (const std::exception& e) {
      return std::string(e.what());
    }
    return std::string("no error");
  };
  const auto frame = [](const std::string& file, int line) {
    return "  File \"" + file + "\", line " + std::to_string(line) + ", in step\n    return halve(x)\n";
  };
  const std::string python = "Traceback (most recent call last):\n";

  // Python: the innermost frame of the station's folder comes last, and a library's below it isn't the station's
  CHECK(said("ValueError", "no half",
             python + frame(at + "/station.py", 14) + frame(at + "/lib/half.py", 2) +
                 frame("/usr/lib/python3/json.py", 9) + "ValueError: no half\n") ==
        "ValueError: no half (lib/half.py, line 2)");
  // of the last traceback, where one was raised while another was handled
  CHECK(said("KeyError", "'u'",
             python + frame(at + "/station.py", 5) +
                 "\nDuring handling of the above exception, another exception occurred:\n\n" + python +
                 frame(at + "/station.py", 16)) == "KeyError: 'u' (station.py, line 16)");
  CHECK(said("ValueError", "no half", python + frame("/usr/lib/python3/json.py", 9)) == "ValueError: no half");
  // a SyntaxError says its own place
  CHECK(
      said("SyntaxError", "invalid syntax (half.py, line 3)", python + "  File \"" + at + "/lib/half.py\", line 3\n") ==
      "SyntaxError: invalid syntax (half.py, line 3)");

  // Julia: the innermost comes first, inlined or not; the place goes on the message's first line
  CHECK(said("DomainError", "DomainError with -8.0:\nsqrt was called with a negative real argument",
             "\nStacktrace:\n [1] throw_complex_domainerror(f::Symbol, x::Float64)\n   @ Base.Math ./math.jl:33\n"
             " [2] halve\n   @ " +
                 at + "/lib/half.jl:1 [inlined]\n [3] step(b::Scale)\n   @ Main.Station " + at + "/station.jl:14\n") ==
        "DomainError with -8.0: (lib/half.jl, line 1)\nsqrt was called with a negative real argument");
  // a station folder reached by a link may be named by where it leads
  if (there.empty())
    CHECK(
        said("ErrorException", "no", "   @ Main.Station " + (fake.dir / "station" / "station.jl").string() + ":7\n") ==
        "ErrorException: no (station.jl, line 7)");
  // Julia writes the home folder "~"
  if (there.empty()) {
    const char* had = std::getenv("HOME");
    const std::string home = had ? had : "";
    ::setenv("HOME", fake.dir.c_str(), 1);
    CHECK(said("ErrorException", "no", "   @ Main.Station ~/linked/station.jl:9\n") ==
          "ErrorException: no (station.jl, line 9)");
    ::setenv("HOME", home.c_str(), 1);
  }

  // a method that fails isn't taken for one the type lacks because its file has the method's name
  fake.fail({{"type", "UndefVarError"},
             {"message", "UndefVarError: `raed` not defined"},
             {"traceback", "   @ Main.Station " + at + "/entities.jl:4\n"}});
  CHECK_THROWS_WITH(block->entities(), "UndefVarError: `raed` not defined (entities.jl, line 4)");
}

TEST_CASE("a file param reaches a Python station's code as the path its container has", "[remote]") {
  const auto [backend, there] =
      GENERATE(table<std::string, std::string>({{"podman", "/work/project"}, {"native", ""}}));
  ContainerRuntime fake(backend);
  const fs::path project = fake.dir / "station";
  const std::string log = (project / "data" / "log.csv").string();
  const std::string expected = there.empty() ? log : there + "/data/log.csv";
  core::RemoteRuntime python("python", project, "station.py");
  paperboat::toolkit::Registry registry;
  python.register_types(registry, "furuta");

  const auto block = registry.find("furuta/table")->make({{"gain", 2.0}}, {{"file", log}});
  CHECK(fake.last() == json{{"type", "table"}, {"params", {{"file", expected}, {"gain", 2.0}}}});
  const auto object = registry.find_object("furuta/arm")->make({{"file", log}, {"gain", 3.0}});
  CHECK(fake.last() == json{{"type", "arm"}, {"params", {{"file", expected}, {"gain", 3.0}}}});
  const auto none = registry.find("furuta/table")->make({{"gain", 2.0}}, {{"file", ""}});
  CHECK(fake.last()["params"]["file"] == "");

  // the container has nothing else of this computer: said, where the code would find no such file
  const std::string outside = (fake.dir / "other.csv").string();
  const auto elsewhere = [&] { return registry.find("furuta/table")->make({{"gain", 2.0}}, {{"file", outside}}); };
  if (backend == "native") {
    CHECK(elsewhere() != nullptr);
    CHECK(fake.last()["params"]["file"] == outside);
  } else {
    CHECK_THROWS_WITH(elsewhere(), ContainsSubstring("other.csv is outside the station's folder"));
  }
}

#ifdef PAPERBOAT_TEST_CLI
TEST_CASE("stopping a check stops the station it started, still loading, and its runtime (#607)", "[remote]") {
  SilentRuntime silent("stopped");
  const fs::path dir = silent.dir / "station";
  fs::copy(fixtures() / "python", dir);
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "check", dir.string()}, silent.dir,
      {{"PAPERBOAT_HOME", (silent.dir / "home").string()}, {"PAPERBOAT_BIN", "/bin/false"}}, silent.dir / "check.log");
  REQUIRE(pid > 0);
  const bool loading = silent.loading.wait_for(std::chrono::seconds(30)) == std::future_status::ready;
  ::kill(pid, SIGINT);  // Ctrl-C reaches the check alone: its station has a process group of its own
  int status = 0;
  CHECK(::waitpid(pid, &status, 0) == pid);
  REQUIRE(loading);
  CHECK(WIFSIGNALED(status));
  silent.check_stopped();
}

// The window's wait is cut to 2 s in the two tests below, for the start a terminal makes too: one that took a window's
// limit would have given up.
TEST_CASE("the page server's start gives up a station's file that hangs (#607)", "[remote]") {
  SilentRuntime silent("window");
  const fs::path app = silent.dir / "app", station = silent.dir / "station";
  fs::create_directories(app / "web" / "dist");
  std::ofstream(app / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(app / "commands.toml") << "";
  fs::create_directories(app / "engine" / "toolkit");
  fs::copy(fixtures() / "python", station);
  const std::string home = (silent.dir / "home").string();
  const int web = test_port();
  const int server = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(web), "--folder", station.string()}, app,
      {{"PAPERBOAT_ROOT", app.string()},
       {"PAPERBOAT_HOME", home},
       {"HOME", home},
       {"PAPERBOAT_BIN", "/bin/false"},
       {"PAPERBOAT_NO_SCRATCHPAD", "1"},
       {"PAPERBOAT_TEST_WINDOW_WAIT", "2"}},
      silent.dir / "web.log");
  REQUIRE(server > 0);
  struct Stop {
    int pid;
    ~Stop() { core::ProcessRunner::kill_pgid(pid); }
  } const stop{server};
  std::string answer;
  for (int i = 0; i < 100 && answer.empty(); ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    answer = posted(web, "/__paperboat/station/start?folder=" + station.string() + "&path=.&asked=1");
  }
  CAPTURE(answer);
  std::smatch port;
  REQUIRE(std::regex_search(answer, port, std::regex(R"("port":(\d+))")));
  std::string error;
  for (int i = 0; i < 300 && error.empty(); ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    const json status = json::parse(core::StationManager::status_json(port[1].str()));
    for (const auto& s : status["stations"])
      if (s["state"] == "failed") error = s.value("error", "");
  }
  CHECK_THAT(error, ContainsSubstring("station.py was still running after 2 s"));
  silent.check_stopped();
}

TEST_CASE("a station started from a terminal waits as long as its file takes (#607)", "[remote]") {
  SilentRuntime silent("terminal");
  const fs::path station = silent.dir / "station";
  fs::copy(fixtures() / "python", station);
  const std::string home = (silent.dir / "home").string();
  const std::string port = std::to_string(test_port());
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "start", station.string(), "--port", port}, silent.dir,
      {{"PAPERBOAT_HOME", home}, {"HOME", home}, {"PAPERBOAT_BIN", "/bin/false"}, {"PAPERBOAT_TEST_WINDOW_WAIT", "2"}},
      silent.dir / "start.log");
  REQUIRE(pid > 0);
  const bool loading = silent.loading.wait_for(std::chrono::seconds(30)) == std::future_status::ready;
  std::this_thread::sleep_for(std::chrono::seconds(5));
  const json status = json::parse(core::StationManager::status_json(port));
  ::kill(-pid, SIGINT);  // Ctrl-C in its terminal reaches the start and its station
  int ended = 0;
  CHECK(::waitpid(pid, &ended, 0) == pid);
  REQUIRE(loading);
  REQUIRE(status["stations"].size() == 1);
  CHECK(status["stations"][0]["state"] == "starting");
  CHECK(status["stations"][0]["stage"] == "loading:station.py");
  CHECK(status["stations"][0]["stage_elapsed"].get<double>() >= 4);
  silent.check_stopped();
}
#endif

// A paperboatd of the test's own that is slow to answer, and whose runtime ends before it listens.
TEST_CASE("a runtime slow to start says what is waited for, and one that has ended says why at once", "[remote]") {
  const fs::path dir = fs::temp_directory_path() / ("simplicial-dead-" + std::to_string(::getpid()));
  fs::create_directories(dir);
  const char* had = std::getenv("PAPERBOAT_RUNTIME_DIR");
  const std::string before = had ? had : "";
  ::setenv("PAPERBOAT_RUNTIME_DIR", dir.c_str(), 1);
  const int control = SilentRuntime::listen_at(dir / "control.sock");
  std::ostringstream said;
  {
    std::jthread fake([&] {
      const int daemon = ::accept(control, nullptr, nullptr);  // the lease's; who hears events gets no answer
      char in[4096];
      for (ssize_t n = 0; (n = ::recv(daemon, in, sizeof in, 0)) > 0;) {
        const json asked = json::parse(in, in + n, nullptr, false);
        const std::string op = asked.value("op", "");
        json result = json::object();
        if (op == "acquire") {
          std::this_thread::sleep_for(std::chrono::milliseconds(2500));
          result = {{"ipc", dir.string()}, {"id", "l1"}, {"backend", "podman"}};
        }
        if (op == "ps")
          result = json::array({{{"id", "l1"}, {"state", "failed"}, {"error", "python@3.12 exited with code 1"}}});
        if (op == "logs") result = {{"text", "Traceback:\nboom: no module named numpy\n"}};
        const std::string line = json{{"id", asked.value("id", 0)}, {"ok", true}, {"result", result}}.dump() + "\n";
        (void)::send(daemon, line.data(), line.size(), 0);
      }
      ::close(daemon);
    });
    struct Cerr {  // what the start says at a terminal, kept
      std::streambuf* was;
      explicit Cerr(std::ostream& to) : was(std::cerr.rdbuf(to.rdbuf())) {}
      ~Cerr() { std::cerr.rdbuf(was); }
    };
    const auto began = std::chrono::steady_clock::now();
    {
      const Cerr heard(said);
      CHECK_THROWS_WITH([&] { core::RemoteRuntime r("python", dir, "station.py"); }(),
                        "the python runtime didn't start: python@3.12 exited with code 1: boom: no module named numpy");
    }
    CHECK(std::chrono::steady_clock::now() - began < std::chrono::seconds(30));
    ::shutdown(control, SHUT_RDWR);
  }
  CHECK_THAT(said.str(), ContainsSubstring("waiting for the python runtime: Paperboat is starting it\n"));
  ::close(control);
  if (before.empty()) ::unsetenv("PAPERBOAT_RUNTIME_DIR");
  else ::setenv("PAPERBOAT_RUNTIME_DIR", before.c_str(), 1);
  fs::remove_all(dir);
}

TEST_CASE("a name from a Python station object's read() that its block doesn't have is refused", "[remote]") {
  const auto [base, type] = GENERATE(table<std::string, std::string>({{"object", "cart"}, {"model", "mass"}}));
  const json block = {{"outputs", {"x", "v"}}};
  const json types = json::array({{{"name", type}, {"definition", {{"base", base}, {"block", block}}}}});
  ContainerRuntime fake("native", types, {{"x", 1.0}, {"vel", 0.0}});
  core::RemoteRuntime python("python", fake.dir / "station", "station.py");
  auto registry = paperboat::toolkit::builtins();
  python.register_types(registry, "lab");

  const std::string refused = type + " gives \"vel\", an output that its definition doesn't have (v?)";
  CHECK_THROWS_WITH(registry.find_object("lab/" + type)->make({})->read(), refused);

  // one that no block of the flow is linked to is read as the run ends: the run fails, and says why
  const auto catalog =
      paperboat::toolkit::load_descriptor("domain = \"lab\"\nimport = [\"base\", \"lab\"]\n", registry);
  const core::Station station{.engine = "test", .catalog = &catalog, .run = {.duration = 0.1, .real_time = false}};
  const json objects = {{"objects", json::array({{{"id", "one"}, {"type", type}}})}};
  std::vector<std::string> errors;
  const auto status = core::run("r", {{"nodes", json::array()}, {"edges", json::array()}}, objects, station,
                                [&](const json& m) {
                                  if (m.value("level", "") == "error") errors.push_back(m.value("text", ""));
                                },
                                nullptr, {});
  CHECK(status == "failed");
  CHECK(errors == std::vector<std::string>{"one: " + refused});
}
