// Which stations start with nobody asking (opening a flow): a station written in code only when it is what a person
// last started here, packages that run from their module as ever (by_itself.cpp, the page server's station/start).

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "paperboat/core/process.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "page_post.hpp"

namespace core = paperboat::core;
namespace fs = std::filesystem;
using core::StationManager;

namespace {

void write(const fs::path& file, const std::string& text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}

// PAPERBOATD on a computer with no paperboatd: without it the engine would look for an installed one.
constexpr const char* kNoDaemon = "/nonexistent/paperboatd";

// A folder of this test's own with a computer in it (HOME, PAPERBOAT_HOME), no `paperboat`, and no paperboatd unless
// PAPERBOATD names one; put back after.
struct Computer {
  static constexpr const char* kNames[] = {
      "HOME",      "PAPERBOAT_HOME", "PAPERBOAT_BIN", "PAPERBOAT_EXAMPLE", "PAPERBOAT_EXAMPLES_DIR", "PAPERBOAT_START",
      "PAPERBOATD"};
  std::map<std::string, std::optional<std::string>> was;
  fs::path root;
  explicit Computer(const std::string& name)
      : root(fs::temp_directory_path() / ("pb_by_itself_" + name + "_" + std::to_string(::getpid()))) {
    for (const char* n : kNames) {
      const char* v = std::getenv(n);
      was[n] = v ? std::optional<std::string>(v) : std::nullopt;
    }
    fs::remove_all(root);
    fs::create_directories(root / "home");
    setenv("HOME", (root / "home").c_str(), 1);
    setenv("PAPERBOAT_HOME", (root / "home" / "paperboat").c_str(), 1);
    setenv("PAPERBOAT_BIN", "false", 1);
    unsetenv("PAPERBOAT_EXAMPLE");
    unsetenv("PAPERBOAT_EXAMPLES_DIR");
    if (const char* named = std::getenv("PAPERBOATD"); !named || !*named) setenv("PAPERBOATD", kNoDaemon, 1);
  }
  ~Computer() {
    for (const auto& [n, v] : was) {
      if (v) setenv(n.c_str(), v->c_str(), 1);
      else unsetenv(n.c_str());
    }
    std::error_code ec;
    fs::remove_all(root, ec);
  }
  Computer(const Computer&) = delete;
  Computer& operator=(const Computer&) = delete;
};

fs::path python_station(const fs::path& dir) {
  write(dir / "station.toml", "[station]\nformat = 0\nname = \"tank\"\nlanguage = \"python\"\nrun = \"server.py\"\n");
  write(dir / "server.py", "print('tank')\n");
  return dir;
}

fs::path cpp_station(const fs::path& dir) {
  write(dir / "station.toml", "[station]\nformat = 0\nname = \"tank\"\nlanguage = \"cpp\"\n");
  write(dir / "CMakeLists.txt", "cmake_minimum_required(VERSION 3.24)\n");
  write(dir / "main.cpp", "int main() {}\n");
  return dir;
}

}  // namespace

TEST_CASE("a station written in code starts by itself only as a person last started it") {
  const Computer pc("record");
  const fs::path hub = pc.root / "hub";
  const fs::path py = python_station(hub / "stations" / "py");
  const fs::path cpp = cpp_station(hub / "stations" / "cpp");
  // somebody else's edit of what each start loads: any code of a Python station, what a C++ module is built from
  for (const auto& [dir, source] :
       {std::pair{py, std::string("extra.py")}, std::pair{cpp, std::string("domain/x.hpp")}}) {
    INFO(dir);
    CHECK_FALSE(StationManager::starts_by_itself(dir));  // never started here
    CHECK(StationManager::changed_since_start(dir).empty());
    StationManager::remember_start(dir);
    CHECK(StationManager::starts_by_itself(dir));

    write(dir / source, "// more\n");
    CHECK_FALSE(StationManager::starts_by_itself(dir));
    CHECK(StationManager::changed_since_start(dir) == std::vector<std::string>{source});
    fs::remove(dir / source);
    CHECK(StationManager::starts_by_itself(dir));

    // what using the app writes into a folder: flows, subsystems, saved results, records of its own
    for (const char* file : {"swing-up.psf", "arm.pss", "results/run.pbr", ".git/index", ".paperboat/hub.toml"}) {
      write(dir / file, "one");
      CHECK(StationManager::starts_by_itself(dir));
      write(dir / file, "two");
      CHECK(StationManager::starts_by_itself(dir));
    }
  }

  // of a C++ station, only what its start reads: the rest is never built or run
  for (const char* file : {"README.md", "log.csv", ".venv/bin/python3", "tools/gen.py"}) {
    write(cpp / file, "not a source");
    CHECK(StationManager::starts_by_itself(cpp));
  }
  for (const char* file :
       {"CMakeLists.txt", "station.toml", "main.cpp", "descriptor.toml", "toolkit_requirements.toml"}) {
    INFO(file);
    StationManager::remember_start(cpp);
    std::ofstream(cpp / file, std::ios::app) << "\n# edited\n";
    CHECK_FALSE(StationManager::starts_by_itself(cpp));
  }
  StationManager::remember_start(cpp);
  write(cpp / "build-wasm" / "station.wasm", "built");  // what the module build writes there is not a source
  CHECK(StationManager::starts_by_itself(cpp));

  // of a Python station, anything else too: its code can load it
  StationManager::remember_start(py);
  write(py / "log.csv", "t,y\n");
  CHECK_FALSE(StationManager::starts_by_itself(py));
  fs::remove(py / "log.csv");

  // a link that leads out of the folder: what it leads to can't be compared, so it waits every time
  write(pc.root / "outside.txt", "out");
  for (const fs::path& link : {py / "link", cpp / "domain" / "link"}) {
    const fs::path dir = link.parent_path() == py ? py : cpp;
    fs::create_directories(link.parent_path());
    StationManager::remember_start(dir);
    CHECK(StationManager::link_leading_out(dir).empty());
    fs::create_symlink(pc.root / "outside.txt", link);
    CHECK_FALSE(StationManager::starts_by_itself(dir));
    CHECK(StationManager::link_leading_out(dir) == link.lexically_relative(dir).generic_string());
    StationManager::remember_start(dir);
    CHECK_FALSE(StationManager::starts_by_itself(dir));
    fs::remove(link);
    StationManager::remember_start(dir);
    CHECK(StationManager::starts_by_itself(dir));
  }

  // a link that stays in the folder is not one that leads out, though what it leads to may not be compared
  fs::create_symlink(cpp / "README.md", cpp / "domain" / "readme");
  CHECK_FALSE(StationManager::starts_by_itself(cpp));
  CHECK(StationManager::link_leading_out(cpp).empty());
  fs::remove(cpp / "domain" / "readme");

  // a station whose manifest runs a file outside what is compared never starts by itself
  write(hub / "stations" / "other.py", "print('other')\n");
  write(py / "station.toml", "[station]\nformat = 0\nname = \"tank\"\nlanguage = \"python\"\nrun = \"../other.py\"\n");
  StationManager::remember_start(py);
  CHECK_FALSE(StationManager::starts_by_itself(py));
}

TEST_CASE("a Python station's own virtual environment is compared, its interpreter by where it leads") {
  const Computer pc("venv");
  const fs::path hub = pc.root / "hub";
  write(hub / ".paperboat" / "hub.toml", "");
  write(pc.root / "usr" / "python3", "the computer's Python");
  const fs::path dir = python_station(hub / "stations" / "py");
  const fs::path venv = dir / ".venv";
  write(venv / "pyvenv.cfg", "home = /usr/bin\n");
  write(venv / "lib" / "site-packages" / "numpy" / "__init__.py", "one = 1\n");
  fs::create_directories(venv / "bin");
  fs::create_symlink(pc.root / "usr" / "python3", venv / "bin" / "python3");
  fs::create_symlink("python3", venv / "bin" / "python");
  fs::create_directory_symlink("lib", venv / "lib64");
  StationManager::remember_start(dir);
  CHECK(StationManager::starts_by_itself(dir));

  write(venv / "lib" / "site-packages" / "numpy" / "__init__.py", "one = 2\n");  // a package installed, or edited
  CHECK_FALSE(StationManager::starts_by_itself(dir));
  CHECK(StationManager::changed_since_start(dir) ==
        std::vector<std::string>{".venv/lib/site-packages/numpy/__init__.py"});
  StationManager::remember_start(dir);

  // an interpreter that leads into the hub is one its editors can change
  write(hub / "tools" / "python3", "theirs");
  fs::remove(venv / "bin" / "python3");
  fs::create_symlink(hub / "tools" / "python3", venv / "bin" / "python3");
  CHECK_FALSE(StationManager::starts_by_itself(dir));
  StationManager::remember_start(dir);
  CHECK_FALSE(StationManager::starts_by_itself(dir));

  // and any other link out of the folder still waits, in a virtual environment too
  fs::remove(venv / "bin" / "python3");
  fs::create_symlink(pc.root / "usr" / "python3", venv / "bin" / "python3");
  StationManager::remember_start(dir);
  CHECK(StationManager::starts_by_itself(dir));
  fs::create_symlink(pc.root / "usr" / "python3", venv / "lib" / "site-packages" / "out.py");
  StationManager::remember_start(dir);
  CHECK_FALSE(StationManager::starts_by_itself(dir));
}

TEST_CASE("a package that runs from its module starts by itself; a native build never does") {
  const Computer pc("kinds");
  const fs::path packaged = cpp_station(StationManager::user_stations_dir() / "tank");
  CHECK_FALSE(StationManager::starts_by_itself(packaged));  // a folder like any other
  write(packaged / ".pst-stamp.json", "{}\n");
  CHECK(StationManager::starts_by_itself(packaged));  // unpacked from a package

  const fs::path elsewhere = cpp_station(pc.root / "hub" / "tank");
  write(elsewhere / ".pst-stamp.json", "{}\n");  // a folder of a hub says it is a package: it is not
  CHECK_FALSE(StationManager::starts_by_itself(elsewhere));

  const fs::path native = cpp_station(pc.root / "hub" / "scratchpad");  // the engine's name for a native station
  StationManager::remember_start(native);
  CHECK_FALSE(StationManager::starts_by_itself(native));
}

#ifdef PAPERBOAT_TEST_CLI
namespace {

std::string read(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// The paperboatd PAPERBOATD names, where it names one, started by the test so that it ends with it, and its paperboat-pbr
// too: a station that loads asks for a runtime, and the engine would start a daemon that stays.
struct Daemon {
  int pid = 0;
  explicit Daemon(const fs::path& root) {
    const std::string program = paperboat::platform::tool_env("PAPERBOATD");
    if (program.empty() || program == kNoDaemon) return;
    const fs::path socket = paperboat::platform::runtime_dir() / "control.sock";  // where the station looks for it
    pid =
        core::ProcessRunner::run_detached({program, "--socket", socket.string(), "--state", (root / "state").string()},
                                          root, {}, root / "paperboatd.log");
    for (int i = 0; i < 200 && !fs::exists(socket); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  ~Daemon() {
    if (pid > 0) core::ProcessRunner::kill_pid(pid, SIGTERM, 10000);
  }
  Daemon(const Daemon&) = delete;
  Daemon& operator=(const Daemon&) = delete;
};

}  // namespace

TEST_CASE("cli: a start nobody asked for leaves a station that waits alone") {
  const Computer pc("cli");
  const fs::path dir = python_station(pc.root / "hub" / "tank-0.1.0");  // as a package is unpacked: a dot in the name
  write(dir / "server.py", "open('ran', 'w').write('yes')\n");
  const auto got = core::ProcessRunner::run_sync(
      {PAPERBOAT_TEST_CLI, "start", dir.string(), "--port", "23977", "--by-itself"}, pc.root);
  CHECK(got.exit_code != 0);
  CHECK((got.stdout_text + got.stderr_text).find("waits for you to start it") != std::string::npos);
  CHECK_FALSE(fs::exists(dir / "ran"));
  CHECK_FALSE(fs::exists(pc.root / "home" / "paperboat" / "simplicial-started.json"));
  // the page waiting on that port is told that the station waits, not only that the start failed
  const auto status = nlohmann::json::parse(StationManager::status_json("23977")).at("stations");
  REQUIRE(status.size() == 1);
  CHECK(status.at(0).value("waits", false));
  CHECK(status.at(0).value("name", "") == "tank-0.1.0");
}

// The check again, at the last moment: the engine that loads a Python or Julia station's code, before it asks paperboatd
// for anything.
TEST_CASE("cli: a station nobody asked to start loads nothing that has changed") {
  const Computer pc("host");
  const fs::path dir = python_station(pc.root / "hub" / "tank");
  write(dir / "descriptor.toml", "domain = \"tank\"\n");
  StationManager::remember_start(dir);
  write(dir / "server.py", "print('edited since')\n");  // between the start and the load
  setenv("PAPERBOAT_START", "by-itself", 1);
  const auto got =
      core::ProcessRunner::run_sync({PAPERBOAT_TEST_CLI, "host", dir.string(), "--port", "23978"}, pc.root);
  CHECK(got.exit_code != 0);
  CHECK((got.stdout_text + got.stderr_text).find("waits for you to start it") != std::string::npos);
}

TEST_CASE("cli: a Python station refuses an option it would drop, before its code is loaded") {
  const Computer pc("options");
  const fs::path dir = python_station(pc.root / "hub" / "tank");
  write(dir / "descriptor.toml", "domain = \"tank\"\n");
  write(dir / "server.py", "open('ran', 'w').write('yes')\n");
  for (const auto& [option, value] : {std::pair{"--duration", "3"}, {"--var", "level=5"}}) {
    const auto got = core::ProcessRunner::run_sync(
        {PAPERBOAT_TEST_CLI, "host", dir.string(), "--port", "23976", option, value}, pc.root);
    INFO(got.stdout_text << got.stderr_text);
    CHECK(got.exit_code == 2);
    CHECK(got.stderr_text.starts_with(std::string("error: ") + option + " needs a run that ends: "));
    CHECK_FALSE(fs::exists(dir / "ran"));
  }
}

// Restart station starts the station's own process again in its place, with the environment it had.
TEST_CASE("cli: Restart station loads the code as it is now, also when opening a flow started the station") {
  const Computer pc("restart");
  const fs::path dir = python_station(pc.root / "hub" / "tank"), said = pc.root / "said.txt";
  write(dir / "descriptor.toml", "domain = \"tank\"\n");
  StationManager::remember_start(dir);
  write(dir / "server.py", "print('edited since')\n");
  CHECK_FALSE(StationManager::starts_by_itself(dir));
  const Daemon daemon(pc.root);
  core::remember_args({PAPERBOAT_TEST_CLI, "host", dir.string(), "--port", "23979"});
  setenv("PAPERBOAT_START", "by-itself", 1);
  const pid_t station = ::fork();
  REQUIRE(station >= 0);
  if (station == 0) {
    const int out = ::open(said.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    ::dup2(out, STDOUT_FILENO);
    ::dup2(out, STDERR_FILENO);
    core::restart_process();
    ::_exit(127);
  }
  ::waitpid(station, nullptr, 0);
  core::remember_args(std::vector<std::string>{});
  INFO(read(said));
  CHECK(read(said).find("waits for you to start it") == std::string::npos);
  CHECK(StationManager::starts_by_itself(dir));  // what it loaded is what a person last started here
}

TEST_CASE("the scratchpad a page server started goes with the last page server, one a person started stays (#616)") {
  constexpr int kScratchpad = 51301;
  if (StationManager::is_port_listening(kScratchpad)) SKIP("something on this computer has port 51301");
  const Computer pc("scratchpad");
  const fs::path app = pc.root / "app", run = pc.root / "run";
  write(app / "web" / "dist" / "index.html", "<!doctype html>");
  write(app / "commands.toml", "");
  fs::create_directories(app / "engine" / "toolkit");
  fs::create_directories(run);
  // stands in for the scratchpad's program: it listens on the port it is given
  const fs::path program = app / "engine" / "build" / "scratchpad" / "paperboat-scratchpad";
  write(program,
        "#!/usr/bin/env python3\nimport socket, sys, time\n"
        "s = socket.create_server(('127.0.0.1', int(sys.argv[sys.argv.index('--port') + 1])))\ntime.sleep(60)\n");
  fs::permissions(program, fs::perms::owner_all);

  const std::vector<std::pair<std::string, std::string>> env = {
      {"PAPERBOAT_ROOT", app.string()}, {"PAPERBOAT_RUNTIME_DIR", run.string()}, {"PAPERBOAT_BIN", "false"}};
  const int port = 25700 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 800);
  const auto until = [](const auto& done) {
    for (int i = 0; i < 100 && !done(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    return done();
  };
  const auto server = [&](int at) {
    const int pid = core::ProcessRunner::run_detached(
        {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(at), "--folder", pc.root.string()}, app, env,
        pc.root / "web.log");
    // it writes its record once it serves
    const fs::path record = run / ("station-" + std::to_string(at) + ".json");
    REQUIRE(until([&] { return read(record).find("\"pid\": " + std::to_string(pid) + ",") != std::string::npos; }));
    return pid;
  };
  const auto stop = [&](int pid) {
    ::kill(pid, SIGTERM);
    CHECK(until([&] { return !core::ProcessRunner::is_alive(pid); }));
  };
  const auto scratchpad_up = [] { return StationManager::is_port_listening(kScratchpad); };

  const int first = server(port);
  REQUIRE(until(scratchpad_up));
  server(port + 1);  // finds it there
  stop(first);
  CHECK(scratchpad_up());  // the second one's windows are on it
  const int third = server(port + 1);  // in the second one's place: it has a scratchpad too
  CHECK(until(scratchpad_up));
  stop(third);
  CHECK_FALSE(scratchpad_up());

  // a person's: `simplicial start` waits on it, with its record on the port
  const int own = core::ProcessRunner::run_detached({program.string(), "--port", std::to_string(kScratchpad)});
  REQUIRE(until(scratchpad_up));
  const std::string at = std::to_string(kScratchpad);
  write(run / ("station-" + at + ".json"),
        "{\"port\": " + at + ", \"pid\": " + std::to_string(own) + ", \"domain\": \"scratchpad\"}");
  write(run / ("starting-" + std::to_string(::getpid()) + ".json"),
        "{\"port\": " + at + ", \"pid\": " + std::to_string(::getpid()) + ", \"state\": \"starting\"}");
  stop(server(port + 2));
  CHECK(scratchpad_up());
  core::ProcessRunner::kill_pid(own);
}

TEST_CASE("the page server starts a changed station only when a person asks") {
  const Computer pc("page");
  // an app folder of its own: the page (any index.html), and the marks of an engine root
  write(pc.root / "app" / "web" / "dist" / "index.html", "<!doctype html>");
  write(pc.root / "app" / "commands.toml", "");
  fs::create_directories(pc.root / "app" / "engine" / "toolkit");
  const fs::path hub = pc.root / "hub";
  const fs::path dir = cpp_station(hub / "stations" / "tank");
  const fs::path record = pc.root / "home" / "paperboat" / "simplicial-started.json";

  const int port = 24100 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 800);
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", hub.string()}, pc.root / "app",
      {{"PAPERBOAT_ROOT", (pc.root / "app").string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", "false"}},
      pc.root / "web.log");
  REQUIRE(pid > 0);
  struct Stop {
    int pid;
    ~Stop() { core::ProcessRunner::kill_pgid(pid); }
  } const stop{pid};
  const std::string route = "/__paperboat/station/start?folder=" + hub.string() + "&path=stations/tank";
  std::string answer;
  for (int i = 0; i < 100 && answer.empty(); ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    answer = posted(port, route);
  }
  INFO(read(pc.root / "web.log"));
  CHECK(answer.find("\"waits\":true") != std::string::npos);
  CHECK_FALSE(fs::exists(record));
  // a start writes its station down on its own time, after the page's server has answered
  const auto remembered = [&](const std::string& station) {
    for (int i = 0; i < 200 && read(record).find(station) == std::string::npos; ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return read(record).find(station) != std::string::npos;
  };

  // a station's folder opened as the window's folder, where a flow names its station "."
  const fs::path own = cpp_station(pc.root / "bench");
  const std::string itself = "/__paperboat/station/start?folder=" + own.string() + "&path=.";
  CHECK(posted(port, itself).find("\"waits\":true") != std::string::npos);
  CHECK(posted(port, itself + "&asked=1").find("\"port\":") != std::string::npos);
  REQUIRE(remembered("/bench"));  // done before the next one writes the same file
  // its start fails (there is no paperboat here to build it with) and ends, and the server that started it takes it
  // away: as a zombie it would count as running for every other process (#616)
  int started = 0;
  for (const auto& start : StationManager::list_starting_stations())
    if (start.name == "bench") started = start.pid;
  REQUIRE(started > 0);
  for (int i = 0; i < 100 && ::kill(started, 0) == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  CHECK(::kill(started, 0) != 0);

  // the person presses Start: the station is started (its build has no paperboat here and fails), and remembered
  CHECK(posted(port, route + "&asked=1").find("\"port\":") != std::string::npos);
  REQUIRE(remembered("/stations/tank"));
  CHECK(posted(port, route).find("\"port\":") != std::string::npos);

  write(dir / "main.cpp", "int main() { return 1; }\n");  // somebody else's edit
  const std::string waits = posted(port, route);
  CHECK(waits.find("\"waits\":true") != std::string::npos);
  CHECK(waits.find("\"changed\":[\"main.cpp\"]") != std::string::npos);
  CHECK(waits.find("\"out\"") == std::string::npos);

  // a link that leads out of the folder is named
  write(pc.root / "outside.hpp", "// out\n");
  fs::create_directories(dir / "domain");
  fs::create_symlink(pc.root / "outside.hpp", dir / "domain" / "model.hpp");
  CHECK(posted(port, route).find("\"out\":\"domain/model.hpp\"") != std::string::npos);

  // the list the page chooses a station from: each with its own version, from its station.toml
  const fs::path crane = python_station(hub / "stations" / "crane");
  write(crane / "station.toml",
        "[station]\nformat = 0\nname = \"crane\"\nversion = \"2.1.0\"\nlanguage = \"python\"\nrun = \"server.py\"\n");
  const int listener = ::socket(AF_INET, SOCK_STREAM, 0);  // stands in for the running station
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  socklen_t size = sizeof addr;
  REQUIRE(::bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0);
  REQUIRE(::listen(listener, 8) == 0);
  REQUIRE(::getsockname(listener, reinterpret_cast<sockaddr*>(&addr), &size) == 0);
  core::RunningStation running;
  running.port = ntohs(addr.sin_port);
  running.pid = ::getpid();
  running.engine = running.domain = "crane";
  running.station_dir = crane;
  StationManager::register_running_station(running);
  const std::string list = posted(port, "/__paperboat/stations");
  StationManager::unregister_running_station(running.port);
  ::close(listener);
  INFO(list);
  CHECK(list.find("\"engine\":\"crane\"") != std::string::npos);
  CHECK(list.find("\"version\":\"2.1.0\"") != std::string::npos);
}

TEST_CASE("the page server says why it won't start a package: another digest, not a digest, or a folder (#657)") {
  const Computer pc("digest");
  write(pc.root / "app" / "web" / "dist" / "index.html", "<!doctype html>");
  write(pc.root / "app" / "commands.toml", "");
  fs::create_directories(pc.root / "app" / "engine" / "toolkit");
  // a package is read by the app's own script
  fs::create_directory_symlink(paperboat::toolkit::find_repo_root() / "scripts", pc.root / "app" / "scripts");
  const fs::path hub = pc.root / "hub";
  cpp_station(hub / "stations" / "tank");
  const auto packed =
      core::ProcessRunner::run_sync({"python3", "-c",
                                     "import sys, zipfile\nwith zipfile.ZipFile(sys.argv[1], 'w') as z:\n"
                                     " z.writestr('station.toml', '[station]\\nformat = 0\\nname = \"tank\"\\n')",
                                     (hub / "tank.pst").string()});
  REQUIRE(packed.ok());

  const int port = 24900 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 800);
  const int pid = core::ProcessRunner::run_detached(
      {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", hub.string()}, pc.root / "app",
      {{"PAPERBOAT_ROOT", (pc.root / "app").string()}, {"PAPERBOAT_NO_SCRATCHPAD", "1"}, {"PAPERBOAT_BIN", "false"}},
      pc.root / "web.log");
  REQUIRE(pid > 0);
  struct Stop {
    int pid;
    ~Stop() { core::ProcessRunner::kill_pgid(pid); }
  } const stop{pid};
  const std::string start = "/__paperboat/station/start?folder=" + hub.string() + "&asked=1&path=";
  const std::string other(64, '0');  // a well-formed digest no package has
  std::string answer;
  for (int i = 0; i < 100 && answer.empty(); ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    answer = posted(port, start + "tank.pst&sha256=" + other);
  }
  INFO(read(pc.root / "web.log"));
  // the package is not the one the page chose
  CHECK(answer.starts_with("HTTP/1.1 409"));
  CHECK(answer.find("The selected package changed while it was opening.") != std::string::npos);
  CHECK(answer.find("X-Paperboat-Msg: simplicial.msg.package-changed") != std::string::npos);
  answer = posted(port, start + "tank.pst&sha256=not-a-digest");
  CHECK(answer.starts_with("HTTP/1.1 400"));
  CHECK(answer.find("a SHA-256 package digest") != std::string::npos);
  answer = posted(port, start + "stations/tank&sha256=" + other);
  CHECK(answer.starts_with("HTTP/1.1 400"));
  CHECK(answer.find("a digest only for a .pst package") != std::string::npos);
  // none of them started anything
  CHECK(StationManager::list_starting_stations().empty());
}
#endif
