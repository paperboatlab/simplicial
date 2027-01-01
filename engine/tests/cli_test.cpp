#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include "paperboat/core/examples.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/core/process.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/platform.hpp"
#ifdef PAPERBOAT_HAS_OPENCV
#include "paperboat/toolkit/opencv.hpp"
#endif
#include "../tools/paperboat_tui.hpp"
#include "stand_in_paperboat.hpp"
#include "test_port.hpp"
#include "what_runs.hpp"
#include <nlohmann/json.hpp>
#include <toml++/toml.hpp>

using Catch::Matchers::ContainsSubstring;
namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
namespace fs = std::filesystem;

TEST_CASE("ProcessRunner sync execution captures exit code and output") {
  auto res = core::ProcessRunner::run_sync({"echo", "hello", "paperboat"});
  CHECK(res.ok());
  CHECK(res.exit_code == 0);
  CHECK_THAT(res.stdout_text, ContainsSubstring("hello paperboat"));

  auto err_res = core::ProcessRunner::run_sync({"sh", "-c", "echo 'failed' >&2; exit 42"});
  CHECK_FALSE(err_res.ok());
  CHECK(err_res.exit_code == 42);
  CHECK_THAT(err_res.stderr_text, ContainsSubstring("failed"));
}

TEST_CASE("ProcessRunner sync timeout kills hanging command") {
  auto start = std::chrono::steady_clock::now();
  auto res = core::ProcessRunner::run_sync({"sleep", "10"}, {}, {}, std::chrono::milliseconds(150));
  auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);

  CHECK(res.timed_out);
  CHECK(elapsed.count() < 2000);
}

TEST_CASE("ProcessRunner stream and detached runs pass cwd, env and output through") {
  const fs::path dir = fs::temp_directory_path() / "pb_process_test";
  fs::create_directories(dir);
  const std::vector<std::pair<std::string, std::string>> env{{"PB_PROBE", "on"}};

  // Lines per stream: CRLF trimmed, a tail with no newline still delivered.
  std::map<std::string, std::vector<std::string>> lines;
  core::ProcessRunner::run_stream(
      {"sh", "-c", "printf 'a\\r\\nb\\n'; printf 'e1\\n' >&2; printf \"$PB_PROBE $(pwd)\""}, dir, env,
      [&](std::string_view stream, std::string_view line) { lines[std::string(stream)].emplace_back(line); });
  CHECK(lines["stdout"] == std::vector<std::string>{"a", "b", "on " + fs::canonical(dir).string()});
  CHECK(lines["stderr"] == std::vector<std::string>{"e1"});

  // The exit code survives the pump reaping the child.
  CHECK(core::ProcessRunner::run_stream({"sh", "-c", "exit 0"}) == 0);
  CHECK(core::ProcessRunner::run_stream({"sh", "-c", "exit 3"}) == 3);

  const fs::path log = dir / "detached.log";
  fs::remove(log);
  const int pid =
      core::ProcessRunner::run_detached({"sh", "-c", "echo \"$PB_PROBE $(pwd)\"; echo err >&2"}, dir, env, log);
  REQUIRE(pid > 0);
  int status = 0;
  waitpid(pid, &status, 0);
  std::ifstream in(log);
  std::string a, b;
  std::getline(in, a);
  std::getline(in, b);
  CHECK(a == "on " + fs::canonical(dir).string());
  CHECK(b == "err");
  fs::remove_all(dir);
}

TEST_CASE("ProcessRunner is_alive correctly identifies active and dead pids") {
  CHECK(core::ProcessRunner::is_alive(getpid()));
  CHECK_FALSE(core::ProcessRunner::is_alive(9999999));
}

TEST_CASE("StationManager finds the process listening on a port, and its command line") {
  // a listening socket of our own, on a port the kernel picks
  const int sock = socket(AF_INET, SOCK_STREAM, 0);
  REQUIRE(sock >= 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;
  REQUIRE(bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
  REQUIRE(listen(sock, 1) == 0);
  socklen_t len = sizeof(addr);
  REQUIRE(getsockname(sock, reinterpret_cast<sockaddr*>(&addr), &len) == 0);
  const int port = ntohs(addr.sin_port);

  CHECK(core::StationManager::is_port_listening(port));
  CHECK(core::StationManager::find_pid_by_port(port) == getpid());
  CHECK_THAT(core::ProcessRunner::read_cmdline(getpid()), ContainsSubstring("paperboat_tests"));
  close(sock);
  CHECK(core::StationManager::find_pid_by_port(port) == 0);
}

TEST_CASE("StationManager port inspection and registry") {
  // Random high port should not be listening
  CHECK_FALSE(core::StationManager::is_port_listening(59483));

  // Runtime registry paths: paperboat's runtime dir (#97)
  const auto kept = [](const char* name) {
    const char* v = std::getenv(name);
    return v ? std::optional<std::string>(v) : std::nullopt;
  };
  const auto own = kept("PAPERBOAT_RUNTIME_DIR"), xdg = kept("XDG_RUNTIME_DIR");
  const fs::path run = fs::temp_directory_path() / ("pb-test-run-" + std::to_string(getpid()));
  unsetenv("PAPERBOAT_RUNTIME_DIR");
  setenv("XDG_RUNTIME_DIR", "/run/user/test", 1);
  CHECK(core::StationManager::runtime_dir() == fs::path("/run/user/test/paperboat"));
  setenv("PAPERBOAT_RUNTIME_DIR", run.c_str(), 1);
  CHECK(core::StationManager::runtime_dir() == run);
  own ? setenv("PAPERBOAT_RUNTIME_DIR", own->c_str(), 1) : unsetenv("PAPERBOAT_RUNTIME_DIR");
  xdg ? setenv("XDG_RUNTIME_DIR", xdg->c_str(), 1) : unsetenv("XDG_RUNTIME_DIR");
}

TEST_CASE("StationManager lists the running stations said to paperboatd, and only those on this machine") {
  NEEDS_THE_LIST();
  // a station listening on a port of its own
  const int sock = socket(AF_INET, SOCK_STREAM, 0);
  REQUIRE(sock >= 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  REQUIRE(bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
  REQUIRE(listen(sock, 128) == 0);  // each listing connects (is_port_listening) and nothing accepts
  socklen_t len = sizeof(addr);
  REQUIRE(getsockname(sock, reinterpret_cast<sockaddr*>(&addr), &len) == 0);
  core::RunningStation mock;
  mock.port = ntohs(addr.sin_port);
  mock.pid = getpid();
  const auto mine = [&] {
    std::optional<core::RunningStation> out;
    int found = 0;
    for (const auto& r : core::StationManager::list_running_stations())
      if (r.port == mock.port) out = r, ++found;
    CHECK(found <= 1);
    return out;
  };

  core::StationManager::register_running_station(mock);
  REQUIRE(mine());
  CHECK(mine()->package_path.empty());
  core::StationManager::unregister_running_station(mock.port);
  CHECK_FALSE(mine());

  // started from a .pst: what the start said of the archive and its digest stays with the station's own word, which
  // names only its unpacked folder
  const fs::path package = fs::temp_directory_path() / "tiny.pst";
  const std::string package_sha256(64, 'a');
  core::StartingStation start{.name = "tiny",
                              .dir = fs::temp_directory_path() / "stations" / "tiny",
                              .port = mock.port,
                              .pid = getpid(),
                              .state = "starting",
                              .stage = "waiting",
                              .error = {},
                              .package_path = package,
                              .package_sha256 = package_sha256};
  core::StationManager::write_start_record(start);
  CHECK_FALSE(mine());  // one that is starting runs nothing yet
  core::StationManager::register_running_station(mock);
  REQUIRE(mine());
  CHECK(mine()->package_path == package);
  CHECK(mine()->package_sha256 == package_sha256);
  core::StationManager::unregister_running_station(mock.port);

  // only addresses on this machine: a remote ws_url (or one with userinfo, whose host is the part after the @) is never
  // said by a station, and one that something else says is never listed
  paperboat::session::Holder other({what_runs::socket(), {}});
  for (const std::string remote :
       {"ws://10.0.0.9:9", "ws://127.0.0.1:1@evil.example:80/", "ws://localhost:1:2", "ws://[::1]:"}) {
    mock.ws_url = remote;
    core::StationManager::register_running_station(mock);
    REQUIRE(mine());
    CHECK(mine()->ws_url == "ws://localhost:" + std::to_string(mock.port));
    core::StationManager::unregister_running_station(mock.port);
    other.station({{"port", mock.port}, {"state", "running"}, {"start_pid", getpid()}, {"ws_url", remote}});
    REQUIRE(other.said(std::chrono::seconds(5)));
    CHECK_FALSE(mine());
    other.drop_station(mock.port);
    REQUIRE(other.said(std::chrono::seconds(5)));
  }
  // and the local ones, a path too, are kept
  for (const std::string& local : {"ws://127.0.0.1:" + std::to_string(mock.port) + "/__paperboat/share",
                                   "ws://[::1]:" + std::to_string(mock.port)}) {
    mock.ws_url = local;
    core::StationManager::register_running_station(mock);
    REQUIRE(mine());
    CHECK(mine()->ws_url == local);
    core::StationManager::unregister_running_station(mock.port);
  }
  close(sock);
}

TEST_CASE("StationManager check_station validates missing vs valid descriptors") {
  auto non_existent = core::StationManager::check_station("/non/existent/path");
  CHECK_FALSE(non_existent.ok);
  CHECK_FALSE(non_existent.errors.empty());
}

TEST_CASE("StationManifest load_manifest validates schema and required fields") {
  const fs::path tmp_dir = fs::temp_directory_path() / "pb_test_manifest_val";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(tmp_dir, ec);

  // 1. Missing station.toml
  std::string err;
  auto m_missing = core::StationManager::load_manifest(tmp_dir, &err);
  CHECK_FALSE(m_missing.has_manifest);
  CHECK_THAT(err, ContainsSubstring("station.toml missing"));

  // 2. Unsupported format version (e.g. format = 99)
  {
    std::ofstream out(tmp_dir / "station.toml");
    out << "[station]\nformat = 99\nname = \"test\"\nlanguage = \"python\"\nrun = \"server.py\"\n";
  }
  err.clear();
  auto m_bad_ver = core::StationManager::load_manifest(tmp_dir, &err);
  CHECK_FALSE(m_bad_ver.has_manifest);
  CHECK_THAT(err, ContainsSubstring("unsupported station.toml format version 99"));

  // 3. Missing name
  {
    std::ofstream out(tmp_dir / "station.toml");
    out << "[station]\nformat = 0\nlanguage = \"python\"\nrun = \"server.py\"\n";
  }
  err.clear();
  auto m_no_name = core::StationManager::load_manifest(tmp_dir, &err);
  CHECK_FALSE(m_no_name.has_manifest);
  CHECK_THAT(err, ContainsSubstring("missing required field 'name'"));

  // 4. Valid manifest
  {
    std::ofstream out(tmp_dir / "station.toml");
    out << "[station]\nformat = 0\nname = \"my-service\"\nversion = \"1.2.3\"\nlanguage = \"cpp\"\nrun = \"build/my-bin\"\nport = 9000\n"
        << "toolkits = [\"opencv\"]\n[test]\ngolden = \"expected.json\"\n";
  }
  err.clear();
  auto m_valid = core::StationManager::load_manifest(tmp_dir, &err);
  CHECK(m_valid.has_manifest);
  CHECK(err.empty());
  CHECK(m_valid.format == 0);
  CHECK(m_valid.name == "my-service");
  CHECK(m_valid.version == "1.2.3");
  CHECK(m_valid.language == "cpp");
  CHECK(m_valid.run == "build/my-bin");
  CHECK(m_valid.port == 9000);
  CHECK(m_valid.descriptor == "descriptor.toml");
  CHECK(m_valid.toolkits == std::vector<std::string>{"opencv"});
  CHECK(m_valid.golden == "expected.json");

  fs::remove_all(tmp_dir, ec);
}

namespace {
fs::path find_cli();  // below: the CLI built with these tests
}  // namespace

TEST_CASE("an entry that station.toml doesn't have is refused with its line, not passed over") {
  const fs::path dir = fs::temp_directory_path() / "pb_test_manifest_entries";
  fs::remove_all(dir);
  fs::create_directories(dir);
  const auto said = [&](const std::string& rest, const std::string& language = "python") {
    std::ofstream(dir / "station.toml") << "[station]\nformat = 0\nname = \"tank\"\nlanguage = \"" << language
                                        << "\"\nrun = \"station.py\"\n"
                                        << rest;
    std::string err;
    const auto m = core::StationManager::load_manifest(dir, &err);
    CHECK(m.has_manifest == err.empty());
    CHECK(m.name == "tank");  // a hub still lists it by its name
    return err;
  };
  const std::string all =
      "port = 9000\ntoolkits = [\"control\"]\nsolver = \"rk4\"\n"
      "[run]\nduration = 5\ndt = 0.01\nspeed = 2.0\nemit_every = 2\nmode = \"once\"\n"
      "solver_options = { rtol = 1e-6 }\n[test]\ngolden = \"expected.json\"\n"
      "[view]\nmode = \"2d\"\ncenter = [0, 1]\nheight = 3\n";
  CHECK(said(all).empty());
  CHECK(said("prot = 9000\n") == "station.toml, line 6: [station] has no \"prot\" (port?)");
  CHECK(said("[run]\nduraton = 5\n") == "station.toml, line 7: [run] has no \"duraton\" (duration?)");
  CHECK(said("[run]\nwhatever = 5\n") == "station.toml, line 7: [run] has no \"whatever\"");
  CHECK(said("[rnu]\nduration = 5\n") == "station.toml, line 6: unknown table [rnu] (run?)");
  CHECK(said("port = \"9000\"\n") == "station.toml, line 6: [station] port is a whole number");
  CHECK(said("[run]\ndt = \"0.1\"\nduraton = 5\n") == "station.toml, line 7: [run] dt is a number");
  CHECK_THAT(said("[run]\nmode = \"onec\"\n"), ContainsSubstring("mode is \"clock\" or \"once\", not \"onec\""));
  // a C++ station's code sets these
  CHECK(said("[run]\nsolver = \"rk4\"\n", "cpp").empty());
  CHECK_THAT(said("[run]\nduration = 5\n", "cpp"), ContainsSubstring("line 7: [run] duration is a Python or Julia"));

  // and its start says so
  said("prot = 9000\n");
  std::ofstream(dir / "station.py") << "";
  std::ofstream(dir / "descriptor.toml") << "domain = \"tank\"\n";
  const auto start = core::ProcessRunner::run_sync({find_cli().string(), "run", dir.string(), "--run"}, {}, {},
                                                   std::chrono::seconds(30));
  CHECK(start.exit_code == 1);
  CHECK_THAT(start.stderr_text, ContainsSubstring("error: station.toml, line 6: [station] has no \"prot\" (port?)"));
  fs::remove_all(dir);
}

TEST_CASE("StationManifest load_manifest validates solver setting in station.toml") {
  const fs::path tmp_dir = fs::temp_directory_path() / "pb_test_manifest_solver";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(tmp_dir, ec);

  // 1. Valid solver in [station]
  {
    std::ofstream out(tmp_dir / "station.toml");
    out << "[station]\nformat = 0\nname = \"test-solver\"\nlanguage = \"python\"\nrun = \"server.py\"\nsolver = \"rk45\"\n";
  }
  std::string err;
  auto m_valid = core::StationManager::load_manifest(tmp_dir, &err);
  CHECK(m_valid.has_manifest);
  CHECK(err.empty());
  CHECK(m_valid.solver == "rk45");

  // 2. Valid solver in [run]
  {
    std::ofstream out(tmp_dir / "station.toml");
    out << "[station]\nformat = 0\nname = \"test-solver-run\"\nlanguage = \"python\"\nrun = \"server.py\"\n\n[run]\nsolver = \"discrete\"\n";
  }
  err.clear();
  auto m_run = core::StationManager::load_manifest(tmp_dir, &err);
  CHECK(m_run.has_manifest);
  CHECK(err.empty());
  CHECK(m_run.solver == "discrete");

  // 3. Invalid solver name fails
  {
    std::ofstream out(tmp_dir / "station.toml");
    out << "[station]\nformat = 0\nname = \"bad-solver\"\nlanguage = \"python\"\nrun = \"server.py\"\nsolver = \"nonexistent_solver\"\n";
  }
  err.clear();
  auto m_bad = core::StationManager::load_manifest(tmp_dir, &err);
  CHECK_FALSE(m_bad.has_manifest);
  CHECK_THAT(err, ContainsSubstring("invalid solver 'nonexistent_solver'"));

  fs::remove_all(tmp_dir, ec);
}

TEST_CASE("StationManager check_station checks solver setting and solver api detection") {
  const fs::path tmp_dir = fs::temp_directory_path() / "pb_test_check_solver";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(tmp_dir, ec);

  {
    std::ofstream btoml(tmp_dir / "station.toml");
    btoml
        << "[station]\nformat = 0\nname = \"solver-check\"\nlanguage = \"python\"\nrun = \"server.py\"\nsolver = \"rk45\"\n";
  }
  {
    std::ofstream srv(tmp_dir / "server.py");
    srv << "# dummy\n";
  }
  {
    std::ofstream desc(tmp_dir / "descriptor.toml");
    desc << "domain = \"solver-check\"\nimport = [\"math\"]\n";
  }

  auto res = core::StationManager::check_station(tmp_dir, /*fast=*/true);
  CHECK(res.ok);
  CHECK(res.manifest_ok);
  CHECK(res.catalog_ok);
  CHECK(res.solver == "rk45");
  REQUIRE(res.steps.size() >= 2);
  CHECK_THAT(res.steps[0].message, ContainsSubstring("solver rk45"));
  CHECK_THAT(res.steps[1].message, ContainsSubstring("solver rk45"));

  fs::remove_all(tmp_dir, ec);
}

TEST_CASE("StationManager check_station says when it has no Python to run the protocol tests with, not exit 127") {
  const fs::path tmp_dir = fs::temp_directory_path() / "pb_test_check_no_python";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(tmp_dir / "bin", ec);
  std::ofstream(tmp_dir / "station.toml")
      << "[station]\nformat = 0\nname = \"no-python\"\nlanguage = \"python\"\nrun = \"server.py\"\n";
  std::ofstream(tmp_dir / "server.py") << "# dummy\n";
  std::ofstream(tmp_dir / "descriptor.toml") << "domain = \"no-python\"\nimport = [\"math\"]\n";
  // a computer with no python3: an empty folder is its whole PATH, and nothing names another Python
  const char* path = std::getenv("PATH");
  const std::string was_path = path ? path : "";
  const char* named = std::getenv("PAPERBOAT_PYTHON");
  const std::string was_named = named ? named : "";
  ::setenv("PATH", (tmp_dir / "bin").c_str(), 1);
  ::unsetenv("PAPERBOAT_PYTHON");
  const auto res = core::StationManager::check_station(tmp_dir, /*fast=*/false);
  ::setenv("PATH", was_path.c_str(), 1);
  if (named) ::setenv("PAPERBOAT_PYTHON", was_named.c_str(), 1);

  CHECK_FALSE(res.ok);
  REQUIRE_FALSE(res.errors.empty());
  CHECK_THAT(res.errors.back(), ContainsSubstring("no python3 was found"));
  CHECK_THAT(res.errors.back(), ContainsSubstring("with the Python on this computer"));
  CHECK_THAT(res.errors.back(), ContainsSubstring("PAPERBOAT_PYTHON"));
  CHECK_THAT(res.errors.back(), !ContainsSubstring("127"));
  REQUIRE_FALSE(res.steps.empty());
  CHECK(res.steps.back().name == "smoke");
  CHECK_FALSE(res.steps.back().ok);
  fs::remove_all(tmp_dir, ec);
}

// simplicial#599: the station is the check's own child, so once it exits it is a zombie, which counted as running: the
// check waited minutes for its port. Its log was added to, so the reason came after those of every earlier check.
TEST_CASE("simplicial check says at once why a station exited, in its own words only") {
  const fs::path tmp_dir = fs::temp_directory_path() / "pb_test_check_exited";
  const fs::path dir = tmp_dir / "station", run = tmp_dir / "run";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(dir, ec);
  fs::create_directories(run, ec);
  std::ofstream(dir / "station.toml")
      << "[station]\nformat = 0\nname = \"exits\"\nlanguage = \"python\"\nrun = \"station.py\"\n";
  std::ofstream(dir / "station.py") << "# never run: there is no paperboatd to give it a Python\n";
  // the whole PATH: a Python, which is only looked for (nothing answers it could test), and no paperboatd
  fs::create_directories(tmp_dir / "bin", ec);
  std::ofstream(tmp_dir / "bin" / "python3") << "#!/bin/sh\nexit 0\n";
  fs::permissions(tmp_dir / "bin" / "python3", fs::perms::owner_all, ec);
  std::ofstream(dir / "descriptor.toml") << "domain = \"exits\"\nimport = [\"math\"]\n";
  for (int port = 18765; port <= 18999; ++port)  // the check takes one of these
    std::ofstream(run / ("smoke-" + std::to_string(port) + ".log")) << "an earlier check's station\n";

  const auto res = core::ProcessRunner::run_sync({PAPERBOAT_TEST_CLI, "check", dir.string()}, tmp_dir,
                                                 {{"PAPERBOAT_RUNTIME_DIR", run.string()},
                                                  {"PAPERBOAT_HOME", (tmp_dir / "home").string()},
                                                  {"PATH", (tmp_dir / "bin").string()},
                                                  {"PAPERBOAT_PYTHON", ""},
                                                  {"PAPERBOATD", ""}},
                                                 std::chrono::seconds(30));
  const std::string said = res.stdout_text + res.stderr_text;
  INFO(said);
  CHECK_FALSE(res.timed_out);
  CHECK_FALSE(res.ok());
  CHECK_THAT(said, ContainsSubstring("station failed to start on port"));
  CHECK_THAT(said, ContainsSubstring("error: paperboatd not found"));
  CHECK_THAT(said, !ContainsSubstring("an earlier check's station"));
  fs::remove_all(tmp_dir, ec);
}

TEST_CASE("simplicial check takes a descriptor entry that uses a block or an object of the station's own code") {
  const fs::path dir = fs::temp_directory_path() / "pb_test_check_own_template";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  std::ofstream(dir / "station.toml")
      << "[station]\nformat = 0\nname = \"furuta\"\nlanguage = \"python\"\nrun = \"station.py\"\n";
  std::ofstream(dir / "station.py") << "# never run: --fast starts nothing\n";
  // no toolkits known, neither from Paperboat's list nor in this checkout: with some, a name that is none of them is
  // no toolkit to install
  const fs::path root = fs::temp_directory_path() / "pb_test_check_no_toolkits";
  fs::create_directories(root / "engine" / "toolkit", ec);
  std::ofstream(root / "commands.toml") << "";
  const auto check = [&](const std::string& own) {
    std::ofstream(dir / "descriptor.toml") << "domain = \"furuta\"\nimport = [\"math\"]\n" + own;
    return core::ProcessRunner::run_sync(
        {PAPERBOAT_TEST_CLI, "check", dir.string(), "--fast"}, dir,
        {{"PAPERBOAT_HOME", (dir / "home").string()}, {"PAPERBOAT_BIN", "false"}, {"PAPERBOAT_ROOT", root.string()}},
        std::chrono::seconds(30));
  };
  // the block's plate and the object's label are the descriptor's, the rest is in the code
  const auto own = check("[[blocks]]\nuse = \"furuta/encoder\"\nlabel = \"Encoder\"\n");
  INFO(own.stdout_text << own.stderr_text);
  CHECK(own.ok());
  const auto object = check("[[objects]]\nuse = \"furuta/arm\"\nlabel = \"Arm\"\n");
  INFO(object.stdout_text << object.stderr_text);
  CHECK(object.ok());
  // nobody's: a toolkit that isn't there, and a block that its toolkit doesn't have
  const auto toolkit = check("[[blocks]]\nuse = \"mth/gain\"\n");
  CHECK_FALSE(toolkit.ok());
  CHECK_THAT(toolkit.stdout_text + toolkit.stderr_text, ContainsSubstring("missing required toolkit: mth"));
  const auto block = check("[[blocks]]\nuse = \"math/gan\"\n");
  CHECK_FALSE(block.ok());
  CHECK_THAT(block.stdout_text + block.stderr_text, ContainsSubstring("no template \"math/gan\""));
  fs::remove_all(dir, ec);
  fs::remove_all(root, ec);
}

TEST_CASE("simplicial check refuses a toolkit that station.toml names and Paperboat doesn't know") {
  const fs::path dir = fs::temp_directory_path() / "pb_test_check_unknown_toolkit";
  std::error_code ec;
  fs::remove_all(dir, ec);
  const fs::path root = dir / "root", station = dir / "station";
  fs::create_directories(station, ec);
  fs::create_directories(root / "engine" / "toolkit", ec);
  std::ofstream(root / "commands.toml") << "";
  std::ofstream(station / "descriptor.toml") << "domain = \"furuta\"\nimport = [\"math\"]\n";
  std::ofstream(station / "station.py") << "# never run: --fast starts nothing\n";
  std::ofstream(station / "main.cpp") << "// never built: --fast starts nothing\n";
  std::ofstream(station / "CMakeLists.txt") << "";
  const fs::path paperboat = stand_in::paperboat(dir, "[[toolkits]]\nname = \"opencv\"\n");
  const auto check = [&](const std::string& language, const std::string& toolkit) {
    std::ofstream(station / "station.toml") << "[station]\nformat = 0\nname = \"furuta\"\nlanguage = \"" + language +
                                                   "\"\nrun = \"station.py\"\n" + "toolkits = [\"" + toolkit + "\"]\n";
    const auto r = core::ProcessRunner::run_sync({PAPERBOAT_TEST_CLI, "check", station.string(), "--fast"}, station,
                                                 {{"PAPERBOAT_HOME", (dir / "home").string()},
                                                  {"PAPERBOAT_BIN", paperboat.string()},
                                                  {"PAPERBOAT_ROOT", root.string()}},
                                                 std::chrono::seconds(30));
    return std::pair{r.ok(), r.stdout_text + r.stderr_text};
  };
  // a C++ station's toolkits come from Paperboat's build image, so none is looked for here, but the image has no typo
  for (const std::string language : {"python", "cpp"}) {
    const auto [ok, said] = check(language, "opnecv");
    INFO(language << ": " << said);
    CHECK_FALSE(ok);
    CHECK_THAT(said, ContainsSubstring("names the toolkit opnecv, which Paperboat doesn't know"));
  }
  const auto [ok, said] = check("python", "opencv");
  INFO(said);
  CHECK_FALSE(ok);
  CHECK_THAT(said, ContainsSubstring("missing required toolkit: opencv"));
  fs::remove_all(dir, ec);
}

TEST_CASE("a Mac's python3 that is Apple's stub is not run, and is missing when xcode-select -p fails") {
  const fs::path tmp_dir = fs::temp_directory_path() / "pb_test_apple_python_stub";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(tmp_dir / "stub", ec);
  fs::create_directories(tmp_dir / "real", ec);
  fs::create_directories(tmp_dir / "tools", ec);
  const auto program = [&](const fs::path& at, const std::string& body) {
    std::ofstream(at) << "#!/bin/sh\n" << body << "\n";
    fs::permissions(at, fs::perms::owner_all, ec);
  };
  // the stub opens a window on a Mac: here it leaves a mark if it is ever run
  program(tmp_dir / "stub" / "python3", "echo ran > '" + (tmp_dir / "stub-ran").string() + "'");
  program(tmp_dir / "real" / "python3", "exit 0");
  program(tmp_dir / "tools" / "tools-missing", "echo asked >> '" + (tmp_dir / "asked").string() + "'\nexit 2");
  program(tmp_dir / "tools" / "tools-there",
          "echo asked >> '" + (tmp_dir / "asked").string() + "'\necho /Library/Developer");
  const auto search = [&](const std::string& path, bool stub, const std::string& tools) {
    core::StationManager::PythonSearch where;
    where.path = path;
    if (stub) where.apple_stub = tmp_dir / "stub" / "python3";
    where.xcode_select = (tmp_dir / "tools" / tools).string();
    return where;
  };
  const std::string stub_dir = (tmp_dir / "stub").string(), real_dir = (tmp_dir / "real").string();
  const auto asked = [&] { return fs::exists(tmp_dir / "asked"); };

  // no tools: missing, the message names the way to get them, and the stub was never run
  const std::string why = core::StationManager::python_missing("python3", search(stub_dir, true, "tools-missing"));
  CHECK_THAT(why, ContainsSubstring("no python3 was found"));
  CHECK_THAT(why, ContainsSubstring("xcode-select --install"));
  CHECK_THAT(why, ContainsSubstring("PAPERBOAT_PYTHON"));
  CHECK(asked());
  // the same, when it is named, not found on the PATH
  const std::string named =
      core::StationManager::python_missing(tmp_dir / "stub" / "python3", search(stub_dir, true, "tools-missing"));
  CHECK_THAT(named, ContainsSubstring("xcode-select --install"));
  // the stub is first on the PATH, so it is the one that would run, whatever follows it
  CHECK_THAT(core::StationManager::python_missing("python3", search(stub_dir + ":" + real_dir, true, "tools-missing")),
             ContainsSubstring("xcode-select --install"));

  // the tools are there: it is a Python
  fs::remove(tmp_dir / "asked", ec);
  CHECK(core::StationManager::python_missing("python3", search(stub_dir, true, "tools-there")).empty());
  CHECK(asked());

  // not the stub, or not a Mac (no stub named): xcode-select is not asked
  fs::remove(tmp_dir / "asked", ec);
  CHECK(core::StationManager::python_missing("python3", search(real_dir + ":" + stub_dir, true, "tools-missing"))
            .empty());
  CHECK(core::StationManager::python_missing("python3", search(stub_dir, false, "tools-missing")).empty());
  CHECK_FALSE(asked());
  CHECK_FALSE(fs::exists(tmp_dir / "stub-ran"));
  fs::remove_all(tmp_dir, ec);
}

TEST_CASE("StationManager check_station handles broken descriptor with line accuracy") {
  const fs::path tmp_dir = fs::temp_directory_path() / "pb_test_broken_desc";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(tmp_dir, ec);

  {
    std::ofstream btoml(tmp_dir / "station.toml");
    btoml << "[station]\nformat = 0\nname = \"broken\"\nlanguage = \"python\"\nrun = \"server.py\"\n";
  }
  {
    std::ofstream srv(tmp_dir / "server.py");
    srv << "# dummy\n";
  }
  {
    std::ofstream desc(tmp_dir / "descriptor.toml");
    desc << "domain = \"broken\"\nthis is invalid syntax !!!\n";
  }

  auto res = core::StationManager::check_station(tmp_dir, /*fast=*/true);
  CHECK_FALSE(res.ok);
  CHECK_FALSE(res.manifest_ok);
  REQUIRE_FALSE(res.errors.empty());
  CHECK_THAT(res.errors.front(), ContainsSubstring("descriptor syntax error"));
  CHECK_THAT(res.errors.front(), ContainsSubstring(":2:"));

  fs::remove_all(tmp_dir, ec);
}

TEST_CASE("StationManager check_station detects missing block in descriptor") {
  const fs::path tmp_dir = fs::temp_directory_path() / "pb_test_missing_block";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(tmp_dir, ec);

  {
    std::ofstream btoml(tmp_dir / "station.toml");
    btoml << "[station]\nformat = 0\nname = \"missing-block\"\nlanguage = \"python\"\nrun = \"server.py\"\n";
  }
  {
    std::ofstream srv(tmp_dir / "server.py");
    srv << "# dummy\n";
  }
  {
    std::ofstream desc(tmp_dir / "descriptor.toml");
    desc << "domain = \"missing-block\"\nimport = [\"math\"]\n[[blocks]]\nuse = \"math/totally_nonexistent_xyz\"\n";
  }

  auto res = core::StationManager::check_station(tmp_dir, /*fast=*/true);
  CHECK_FALSE(res.ok);
  CHECK(res.manifest_ok);
  CHECK_FALSE(res.catalog_ok);
  REQUIRE_FALSE(res.errors.empty());
  CHECK_THAT(res.errors.front(), ContainsSubstring("no template \"math/totally_nonexistent_xyz\""));

  fs::remove_all(tmp_dir, ec);
}

TEST_CASE("a package whose station object type stands only under [station].objects opens where its code has the type") {
  const fs::path root = fs::temp_directory_path() / "pb_test_object_type";
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path dir = root / "src", package = root / "plant.pst";
  fs::create_directories(dir);
  std::ofstream(dir / "station.toml")
      << "[station]\nformat = 0\nname = \"plant\"\nversion = \"0.1.0\"\nlanguage = \"python\"\nrun = \"server.py\"\n";
  std::ofstream(dir / "descriptor.toml") << "domain = \"rig\"\nimport = [\"math\"]\n"
                                            "[station]\nobjects = [{ id = \"p\", type = \"linear-plant\" }]\n";
  std::ofstream(dir / "server.py") << "PLANT = \"linear-plant\"  # the code registers it\n";
  REQUIRE(core::StationManager::pack_station(dir, package, /*fast=*/true).ok);
  CHECK(core::StationManager::unpack_station(package, root / "out", /*verify=*/true).ok);

  // a type nothing has: the check says which, and no more
  std::ofstream(dir / "server.py") << "\n";
  const auto packed =
      core::ProcessRunner::run_sync({"python3", (tk::find_repo_root() / "scripts" / "package_station.py").string(),
                                     "pack", "--dir", dir.string(), "--out", package.string()});
  REQUIRE(packed.ok());
  const std::vector<std::string> missing = {"station.objects[0]: no station object type \"linear-plant\""};
  const auto refused = core::StationManager::unpack_station(package, root / "out", /*verify=*/true);
  CHECK_FALSE(refused.ok);
  CHECK(refused.unverified);
  CHECK(refused.errors == missing);
  CHECK(core::StationManager::check_station(package, /*fast=*/true).errors == missing);
  fs::remove_all(root, ec);
}

TEST_CASE("StationManager check_station handles toolkit = ['__all__'] importing all built-in blocks") {
  const fs::path tmp_dir = fs::temp_directory_path() / "pb_test_all_toolkits";
  std::error_code ec;
  fs::remove_all(tmp_dir, ec);
  fs::create_directories(tmp_dir, ec);

  {
    std::ofstream btoml(tmp_dir / "station.toml");
    btoml
        << "[station]\nformat = 0\nname = \"all-toolkits\"\nlanguage = \"python\"\nrun = \"server.py\"\ntoolkit = [\"__all__\"]\n";
  }
  {
    std::ofstream srv(tmp_dir / "server.py");
    srv << "# dummy\n";
  }
  {
    std::ofstream desc(tmp_dir / "descriptor.toml");
    desc << "domain = \"all-toolkits\"\ntoolkit = [\"__all__\"]\n";
  }

  auto res = core::StationManager::check_station(tmp_dir, /*fast=*/true);
  CHECK(res.ok);
  CHECK(res.manifest_ok);
  CHECK(res.catalog_ok);
  CHECK(res.block_count > 20);  // Imports all built-in packages

  fs::remove_all(tmp_dir, ec);
}

// Several unpacked stations of one name: the highest version, of one version the one unpacked last, and a line says it.
TEST_CASE("a station's name means its highest unpacked version, then the last unpacked, and says which (#858)") {
  const fs::path root = fs::temp_directory_path() / ("pb_names_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path cli = tk::find_repo_root() / "bin" / "simplicial",
                 stations = root / "home" / ".paperboat" / "stations";
  const auto unpacked = [&](const std::string& folder, const std::string& version, int ago) {
    fs::create_directories(stations / folder);
    std::ofstream(stations / folder / "station.toml") << "[station]\nformat = 0\nname = \"tank\"\nversion = \""
                                                      << version << "\"\nlanguage = \"python\"\nrun = \"station.py\"\n";
    std::ofstream(stations / folder / "station.py") << "";
    std::ofstream(stations / folder / ".pst-stamp.json") << "{}";
    fs::last_write_time(stations / folder / ".pst-stamp.json",
                        fs::file_time_type::clock::now() - std::chrono::hours(ago));
  };
  const auto ask = [&](std::vector<std::string> words) {
    words.insert(words.begin(), {"sh", cli.string()});
    return core::ProcessRunner::run_sync(words, root,
                                         {{"HOME", (root / "home").string()},
                                          {"PAPERBOAT_HOME", (root / "home" / "paperboat").string()},
                                          {"PAPERBOAT_BIN", "false"}});
  };
  // tank.pst's folder has the very name, and the older version
  unpacked("tank", "0.1.0", 0);
  unpacked("tank-0.2.0", "0.2.0", 3);
  auto r = ask({"build", "tank"});
  CHECK_THAT(r.stdout_text, ContainsSubstring("tank-0.2.0 is a Python station"));
  CHECK_THAT(r.stderr_text, ContainsSubstring("tank 0.2.0; 0.1.0 is here too"));
  // the same version twice: the one unpacked last
  unpacked("tank-again", "0.2.0", 1);
  r = ask({"build", "tank"});
  CHECK_THAT(r.stdout_text, ContainsSubstring("tank-again is a Python station"));
  CHECK_THAT(r.stderr_text, ContainsSubstring("tank 0.2.0; an earlier 0.2.0 and 0.1.0 are here too"));
  // a folder's own name still means that folder
  r = ask({"build", "tank-0.2.0"});
  CHECK_THAT(r.stdout_text, ContainsSubstring("tank-0.2.0 is a Python station"));
  CHECK(r.stderr_text.find("here too") == std::string::npos);
  // the list shows the one the name means
  const auto list = nlohmann::json::parse(ask({"station", "list", "--json"}).stdout_text);
  const auto tank = std::ranges::find_if(list, [](const auto& s) { return s["name"] == "tank"; });
  REQUIRE(tank != list.end());
  CHECK(fs::path((*tank)["dir"].template get<std::string>()).filename() == "tank-again");
  // one whose station.toml is refused has no name to be found by: its folder still is, so that the refusal gets said
  fs::create_directories(stations / "vat-0.1.0");
  std::ofstream(stations / "vat-0.1.0" / "station.toml") << "[station]\nname = \"vat\"\nlanguage = \"python\"\n";
  std::ofstream(stations / "vat-0.1.0" / "station.py") << "";
  r = ask({"build", "vat"});
  CHECK_THAT(r.stdout_text, ContainsSubstring("vat-0.1.0 is a Python station"));
  fs::remove_all(root, ec);
}

TEST_CASE("StationManager pack_station and unpack_station roundtrip excludes build junk") {
  const fs::path src_dir = fs::temp_directory_path() / "test_roundtrip_station";
  const fs::path pkg_path = fs::temp_directory_path() / "test_roundtrip.pst";
  const fs::path unpack_dir = fs::temp_directory_path() / "test_roundtrip_unpacked";

  std::error_code ec;
  fs::remove_all(src_dir, ec);
  fs::remove(pkg_path, ec);
  fs::remove_all(unpack_dir, ec);
  fs::create_directories(src_dir / "build");
  std::ofstream(src_dir / "station.toml")
      << "[station]\nformat = 0\nname = \"cart-pole\"\nversion = \"0.1.0\"\n"
         "language = \"python\"\nrun = \"server.py\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src_dir / "descriptor.toml") << "domain = \"cart-pole\"\nimport = [\"math\"]\n";
  std::ofstream(src_dir / "server.py") << "\n";
  std::ofstream(src_dir / "build" / "junk.o") << "junk\n";

  // Pack station
  auto pack_res = core::StationManager::pack_station(src_dir, pkg_path, /*fast=*/true);
  REQUIRE(pack_res.ok);
  CHECK(fs::is_regular_file(pkg_path));

  // Unpack over an older unpack (#171): its stale file goes, the package's files replace it
  fs::create_directories(unpack_dir);
  std::ofstream(unpack_dir / "stale.txt") << "from an older version\n";
  const fs::path killed = unpack_dir.parent_path() / ("." + unpack_dir.filename().string() + ".unpack-killed");
  fs::create_directories(killed);  // an unpack killed before it finished: cleaned by the next one
  auto unpack_res = core::StationManager::unpack_station(pkg_path, unpack_dir, /*verify=*/true);
  REQUIRE(unpack_res.ok);
  CHECK_FALSE(fs::exists(unpack_dir / "stale.txt"));
  for (const auto& e : fs::directory_iterator(unpack_dir.parent_path()))  // no stage or old folder left beside it
    CHECK_FALSE(e.path().filename().string().starts_with("." + unpack_dir.filename().string()));

  // Over the size cap: refused before a byte is written (a zip bomb)
  const auto capped =
      core::ProcessRunner::run_sync({"python3", "-c",
                                     "import package_station as p, pathlib, sys; p.MAX_UNPACK_BYTES = 3; "
                                     "print(p.cmd_unpack(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), True))",
                                     pkg_path.string(), (unpack_dir.string() + "_capped")},
                                    {}, {{"PYTHONPATH", (tk::find_repo_root() / "scripts").string()}});
  CHECK_THAT(capped.stdout_text, ContainsSubstring("over the 3 limit"));
  CHECK_FALSE(fs::exists(unpack_dir.string() + "_capped"));
  CHECK(unpack_res.file_count == pack_res.file_count);
  CHECK(fs::is_regular_file(unpack_dir / "station.toml"));
  CHECK(fs::is_regular_file(unpack_dir / "descriptor.toml"));
  CHECK_FALSE(fs::exists(unpack_dir / "build"));

  // Check the unpacked directory passes verification
  auto check_unpacked = core::StationManager::check_station(unpack_dir, /*fast=*/true);
  CHECK(check_unpacked.ok);
  CHECK(check_unpacked.name == "cart-pole");

  // `start x.pst` again: the same .pst isn't unpacked again, so the station's build/ stays and nothing rebuilds
  fs::create_directories(unpack_dir / "build");
  std::ofstream(unpack_dir / "build" / "station.o") << "built\n";
  const auto again = core::StationManager::unpack_station(pkg_path, unpack_dir, /*verify=*/true);
  REQUIRE(again.ok);
  CHECK(fs::is_regular_file(unpack_dir / "build" / "station.o"));

  // the same version repacked with a change: the new files, and build/ kept for an incremental build. The sources
  // were unpacked before the last build (older than its object): an unchanged one keeps its time, so it isn't
  // rebuilt; the changed one is newer than the object, so it is
  const auto long_ago = fs::last_write_time(unpack_dir / "build" / "station.o") - std::chrono::hours(1);
  fs::last_write_time(unpack_dir / "server.py", long_ago);
  fs::last_write_time(unpack_dir / "descriptor.toml", long_ago);
  std::ofstream(src_dir / "server.py") << "# changed\n";
  REQUIRE(core::StationManager::pack_station(src_dir, pkg_path, /*fast=*/true).ok);
  const auto repacked = core::StationManager::unpack_station(pkg_path, unpack_dir, /*verify=*/true);
  REQUIRE(repacked.ok);
  CHECK(fs::is_regular_file(unpack_dir / "build" / "station.o"));
  std::ifstream changed(unpack_dir / "server.py");
  CHECK(std::string(std::istreambuf_iterator<char>(changed), {}) == "# changed\n");
  // a bool for Catch2: libc++'s file_time_type counts in __int128, which it can't print (#368)
  CHECK((fs::last_write_time(unpack_dir / "server.py") > fs::last_write_time(unpack_dir / "build" / "station.o")));
  CHECK((fs::last_write_time(unpack_dir / "descriptor.toml") == long_ago));

  // Clean up
  fs::remove_all(src_dir, ec);
  fs::remove(pkg_path, ec);
  fs::remove_all(unpack_dir, ec);
  fs::remove_all(unpack_dir.string() + "_capped", ec);
}

TEST_CASE("station check unpacks a package into a new folder of its own and removes it", "[cli][package]") {
  const fs::path base = fs::temp_directory_path() / ("pb_own_unpack_" + std::to_string(::getpid()));
  const fs::path src = base / "src", tmp = base / "tmp", pkg = base / "cart.pst";
  fs::remove_all(base);
  fs::create_directories(src);
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"cart-pole\"\nversion = \"0.1.0\"\n"
         "language = \"python\"\nrun = \"server.py\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"cart-pole\"\nimport = [\"math\"]\n";
  std::ofstream(src / "server.py") << "\n";
  REQUIRE(core::StationManager::pack_station(src, pkg, /*fast=*/true).ok);
  std::ofstream(base / "torn.pst") << "not a package\n";

  // a folder somebody else made under a name the check could be guessed to use: not the check's to write or remove
  fs::create_directories(tmp / "pb_check_cart");
  std::ofstream(tmp / "pb_check_cart" / "keep") << "somebody else's\n";
  const auto left = [&] {
    std::vector<std::string> names;
    for (const auto& e : fs::directory_iterator(tmp)) names.push_back(e.path().filename().string());
    return names;
  };

  const char* was = std::getenv("TMPDIR");
  const std::optional<std::string> own = was ? std::optional<std::string>(was) : std::nullopt;
  setenv("TMPDIR", tmp.c_str(), 1);
  const auto good = core::StationManager::check_station(pkg, /*fast=*/true);
  const auto after_good = left();
  const auto torn = core::StationManager::check_station(base / "torn.pst", /*fast=*/true);
  own ? setenv("TMPDIR", own->c_str(), 1) : unsetenv("TMPDIR");

  CHECK(good.ok);
  CHECK(after_good == std::vector<std::string>{"pb_check_cart"});
  CHECK_FALSE(torn.ok);
  CHECK(left() == std::vector<std::string>{"pb_check_cart"});
  CHECK(fs::is_regular_file(tmp / "pb_check_cart" / "keep"));
  fs::remove_all(base);
}

// A station's files are the user's: a .pst packed or unpacked over one keeps its mode, and never replaces a read-only
// one (#608)
TEST_CASE("pack and unpack keep a file's mode and refuse a read-only one (#608)") {
  const fs::path root = fs::temp_directory_path() / ("pb_pack_modes_" + std::to_string(::getpid()));
  const fs::path src = root / "src", pkg = root / "a.pst", out = root / "out";
  fs::remove_all(root);
  fs::create_directories(src);
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"cart-pole\"\nversion = \"0.1.0\"\n"
         "language = \"python\"\nrun = \"server.py\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"cart-pole\"\nimport = [\"math\"]\n";
  std::ofstream(src / "server.py") << "# one\n";
  const auto pack = [&] { return core::StationManager::pack_station(src, pkg, /*fast=*/true); };
  const auto unpack = [&] { return core::StationManager::unpack_station(pkg, out, /*verify=*/true); };
  const auto text = [](const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
  };
  const auto mode = [](const fs::path& file) { return fs::status(file).permissions(); };
  const fs::perms mine = fs::perms::owner_read | fs::perms::owner_write;
  const fs::perms program = mine | fs::perms::owner_exec;
  const fs::perms locked = fs::perms::owner_read;

  REQUIRE(pack().ok);
  REQUIRE(unpack().ok);
  fs::permissions(out / "server.py", program);
  fs::permissions(out / "descriptor.toml", mine);
  std::ofstream(src / "server.py") << "# two\n";
  fs::permissions(pkg, mine);
  REQUIRE(pack().ok);
  CHECK((mode(pkg) == mine));
  REQUIRE(unpack().ok);
  CHECK(text(out / "server.py") == "# two\n");
  CHECK((mode(out / "server.py") == program));
  CHECK((mode(out / "descriptor.toml") == mine));

  // a read-only file the package would change: nothing is unpacked
  fs::permissions(out / "server.py", locked);
  std::ofstream(src / "server.py") << "# three\n";
  REQUIRE(pack().ok);
  const auto refused = unpack();
  CHECK_FALSE(refused.ok);
  REQUIRE(refused.errors.size() == 1);
  CHECK(refused.errors.front() == "server.py is read-only: pick another name, or make it writable first");
  CHECK(text(out / "server.py") == "# two\n");
  CHECK((mode(out / "server.py") == locked));
  for (const auto& e : fs::directory_iterator(root))  // no stage or old folder left beside it
    CHECK_FALSE(e.path().filename().string().starts_with(".out."));

  // one it leaves as it is may stay read-only
  fs::permissions(out / "server.py", mine);
  fs::permissions(out / "descriptor.toml", locked);
  REQUIRE(unpack().ok);
  CHECK(text(out / "server.py") == "# three\n");
  CHECK((mode(out / "descriptor.toml") == locked));

  // a read-only .pst isn't packed over
  const std::string before = text(pkg);
  fs::permissions(pkg, locked);
  std::ofstream(src / "server.py") << "# four\n";
  const auto kept = pack();
  CHECK_FALSE(kept.ok);
  REQUIRE(kept.errors.size() == 1);
  CHECK(kept.errors.front() == "a.pst is read-only: pick another name, or make it writable first");
  CHECK(text(pkg) == before);
  fs::remove_all(root);
}

namespace {
// Runs package_station.py's Python with `code` (sys.argv[1:] = args): its stdout.
std::string packer_python(const std::string& code, const std::vector<std::string>& args) {
  std::vector<std::string> cmd = {"python3", "-c", "import json, sys, zipfile, pathlib, package_station as p\n" + code};
  cmd.insert(cmd.end(), args.begin(), args.end());
  return core::ProcessRunner::run_sync(cmd, {}, {{"PYTHONPATH", (tk::find_repo_root() / "scripts").string()}})
      .stdout_text;
}
}  // namespace

namespace {
// A stand-in for `paperboat` (PAPERBOAT_BIN), as the real CLI is: `module build <dir>` says what it does on stderr
// (pulling the image the first time, then building), writes build-wasm/station.wasm and its station.wasm.json as the
// build image does and prints the module's path; with --json, the result is JSON on stdout and nothing goes to stderr.
// A failure is "paperboat: <why>" on stderr, or {"error": <why>} on stdout with --json. Each call is logged; with `mode`
// "no-podman" it refuses as paperboat does with neither podman nor docker. `module toolkits` (paperboat#392) says the
// station links none, and isn't logged; nor is `toolkit list --json` (no optional toolkit here), nor `about --json`, which gives the CLI as 0.5.0 and its daemon as `daemon`
// (none running when empty). `digest`: the build image's digest, as a Paperboat that says it does (`module toolkits`'
// build_digest, and station.wasm.json's from `module build`; QA B2); none when empty, as Paperboat 0.5.0.
fs::path fake_paperboat(const fs::path& dir, const std::string& mode, int abi = 2, const std::string& daemon = "",
                        const std::string& digest = "") {
  fs::create_directories(dir);
  const fs::path bin = dir / "paperboat";
  std::ofstream(bin)
      << "#!/usr/bin/env python3\n"
         "import hashlib, json, pathlib, sys\n"
         "sys.path.insert(0, "
      << nlohmann::json((tk::find_repo_root() / "scripts").string()).dump()
      << ")\n"
         "import package_station as p\n"
         "digest = "
      << nlohmann::json(digest).dump()
      << "\n"
         "if sys.argv[1:3] == ['toolkit', 'list']:  # the optional toolkits: none\n"
         "    print('[{\"name\": \"base\", \"kind\": \"base\", \"commits\": {}}]'); sys.exit(0)\n"
         "if sys.argv[1:3] == ['module', 'toolkits']:  # what a module links (paperboat#392): no toolkit here\n"
         "    print(json.dumps({'toolkits': [], **({'build_digest': digest} if digest else {})})); sys.exit(0)\n"
         "if sys.argv[1:3] == ['example', 'list']:  # where examples are: none here\n"
         "    print('[]'); sys.exit(0)\n"
         "if sys.argv[1:3] == ['about', '--json']:\n"
         "    print(json.dumps({'paperboat': '0.5.0', 'daemon': "
      << (daemon.empty() ? std::string("None") : "{'version': '" + daemon + "'}")
      << "})); sys.exit(0)\n"
         "open("
      << nlohmann::json((dir / "calls.txt").string()).dump()
      << ", 'a').write(' '.join(sys.argv[1:]) + '\\n')\n"
         "as_json = '--json' in sys.argv\n"
         "def fail(why):\n"
         "    print(json.dumps({'error': why})) if as_json else sys.stderr.write('paperboat: ' + why + '\\n')\n"
         "    sys.exit(1)\n"
         "if "
      << (mode == "no-podman" ? "True" : "False")
      << ":\n"
         "    fail(\"a station's module is built in Paperboat's build image, which needs podman or docker, \"\n"
         "         \"and neither is here: install podman (podman.io), then try again\")\n"
         "d = pathlib.Path(sys.argv[3]); out = pathlib.Path(sys.argv[sys.argv.index('--to') + 1]) if '--to' in sys.argv else d / 'build-wasm'\n"
         "out.mkdir(parents=True, exist_ok=True)\n"
         "if not as_json:\n"
         "    sys.stderr.write('pulling paperboat-runtime-wasm-build…\\n'); sys.stderr.flush()\n"
         "    sys.stderr.write(f\"building {d.name}'s module in the build image…\\n\")\n"
         "m = b'\\0asm\\1\\0\\0\\0' + p.module_sources(d).encode()\n"
         "(out / 'station.wasm').write_bytes(m)\n"
         "(out / 'station.wasm.json').write_text(json.dumps({'abi': "
      << abi
      << ", 'build_image': 'paperboat-runtime-wasm-build:0.2.0-r1', "
         "'sources': p.module_sources(d), 'sha256': hashlib.sha256(m).hexdigest(), **({'build_digest': digest} if digest else {})}))\n"
         "print(json.dumps({'module': str(out / 'station.wasm')}) if as_json else str(out / 'station.wasm'))\n";
  fs::permissions(bin, fs::perms::owner_all);
  return bin;
}

using stand_in::UsePaperboat;

// package_station.py's cmd_pack of `src` into `pkg`, with PAPERBOAT_BIN = `bin`: its result
// (and what it said on stderr, to `said`)
nlohmann::json pack_with(const fs::path& bin, const fs::path& src, const fs::path& pkg, const std::string& before = "",
                         std::string* said = nullptr) {
  const auto r = core::ProcessRunner::run_sync(
      {"python3", "-c",
       "import json, sys, pathlib, package_station as p\n" + before +
           "print(json.dumps(p.cmd_pack(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]))))",
       src.string(), pkg.string()},
      {}, {{"PYTHONPATH", (tk::find_repo_root() / "scripts").string()}, {"PAPERBOAT_BIN", bin.string()}});
  INFO(r.stderr_text);
  if (said) *said = r.stderr_text;
  return nlohmann::json::parse(r.stdout_text);
}

std::vector<std::string> lines_of(const fs::path& f) {
  std::ifstream in(f);
  std::vector<std::string> out;
  for (std::string l; std::getline(in, l);) out.push_back(l);
  return out;
}
}  // namespace

// QA of Simplicial's next minor, B2: modules built in the r2 build image were taken as current after an upgrade to a
// Paperboat with r3 (same sources, bytes and ABI), so they were never built again and r3's toolkit web parts never placed.
// The build image's digest is part of what makes a module current: one built in another image, or in one that didn't
// say (built before), is built again, a .pst's too. A Paperboat that names no digest (0.5.0) decides as before.
TEST_CASE("a module built in another build image is built again, a .pst's too (QA B2)") {
  const fs::path root = fs::temp_directory_path() / ("pb_module_image_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "dc-motor", pkg = root / "dc-motor.pst";
  fs::create_directories(src / "domain");
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"dc-motor\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"build/dc-motor\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"motor\"\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "domain" / "motor.cpp") << "// motor\n";
  const std::string r2 = "sha256:" + std::string(64, '2'), r3 = "sha256:" + std::string(64, '3');
  const fs::path old = fake_paperboat(root / "r2", "build", 2, "", r2),
                 now = fake_paperboat(root / "r3", "build", 2, "", r3), before = fake_paperboat(root / "050", "build"),
                 refuses = fake_paperboat(root / "r3-no-podman", "no-podman", 2, "", r3);
  const auto calls = [&](const char* who) { return lines_of(root / who / "calls.txt").size(); };
  const auto packed_module = [&] {
    return nlohmann::json::parse(packer_python(
        "z = zipfile.ZipFile(sys.argv[1]); print(json.dumps(json.loads(z.read('PACKAGE.json')).get('module')))",
        {pkg.string()}));
  };
  // package_station.py module (the start's) of `dir`, with PAPERBOAT_BIN = `bin`
  const auto start_module = [&](const fs::path& bin, const fs::path& dir) {
    const auto r = core::ProcessRunner::run_sync(
        {"python3", "-c",
         "import json, sys, pathlib, package_station as p\nprint(json.dumps(p.cmd_module(pathlib.Path(sys.argv[1]), True)))",
         dir.string()},
        {}, {{"PYTHONPATH", (tk::find_repo_root() / "scripts").string()}, {"PAPERBOAT_BIN", bin.string()}});
    INFO(r.stderr_text);
    return nlohmann::json::parse(r.stdout_text);
  };

  // built in r2, and current there
  REQUIRE(pack_with(old, src, pkg)["ok"] == true);
  REQUIRE(pack_with(old, src, pkg)["ok"] == true);
  CHECK(calls("r2") == 1);
  CHECK(packed_module()["build_digest"] == r2);  // the .pst says which image built its module
  // Paperboat 0.5.0 names no image: as before, the module is current
  REQUIRE(pack_with(before, src, pkg)["ok"] == true);
  CHECK(calls("050") == 0);
  // an upgrade to r3: the same sources, bytes and ABI, but another image: built again
  auto r = pack_with(now, src, pkg);
  INFO(r.dump());
  REQUIRE(r["ok"] == true);
  CHECK(calls("r3") == 1);
  CHECK(packed_module()["build_digest"] == r3);
  REQUIRE(pack_with(now, src, pkg)["ok"] == true);
  CHECK(calls("r3") == 1);  // and current from then on
  // a module that says no image (built before Paperboat said it): built again too
  fs::remove_all(src / "build-wasm", ec);
  REQUIRE(pack_with(before, src, pkg)["ok"] == true);
  CHECK(start_module(now, src)["built"] == true);
  CHECK(calls("r3") == 2);

  // a .pst carrying an r2 module, unpacked and started on r3: built again, so r3 places its toolkits' web parts
  fs::remove_all(src / "build-wasm", ec);
  REQUIRE(pack_with(old, src, pkg)["ok"] == true);
  const fs::path unpacked = root / "unpacked";
  REQUIRE(nlohmann::json::parse(packer_python(
              "print(json.dumps(p.cmd_unpack(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), True)))",
              {pkg.string(), unpacked.string()}))["ok"] == true);
  // nothing to build it with: the module it carries still runs, as it did before the upgrade
  const auto kept = start_module(refuses, unpacked);
  INFO(kept.dump());
  CHECK(kept["ok"] == true);
  CHECK(kept["built"] == false);
  CHECK(calls("r3-no-podman") == 1);
  const auto built = start_module(now, unpacked);
  INFO(built.dump());
  CHECK(built["ok"] == true);
  CHECK(built["built"] == true);
  CHECK(calls("r3") == 3);
  CHECK(start_module(now, unpacked)["built"] == false);  // current now
  fs::remove_all(root, ec);
}

TEST_CASE("pack builds a C++ station's missing or stale module through paperboat module build (paperboat#300)") {
  const fs::path root = fs::temp_directory_path() / "pb_pack_builds_module";
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "dc-motor", pkg = root / "dc-motor.pst", tools = root / "bin";
  fs::create_directories(src / "domain");
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"dc-motor\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"build/dc-motor\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"motor\"\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "domain" / "motor.cpp") << "// motor\n";
  const fs::path bin = fake_paperboat(tools, "build");
  const auto calls = [&] { return lines_of(tools / "calls.txt"); };
  const auto packed_module = [&] {
    return nlohmann::json::parse(packer_python(
        "z = zipfile.ZipFile(sys.argv[1]); print(json.dumps(json.loads(z.read('PACKAGE.json')).get('module')))",
        {pkg.string()}));
  };

  // the ABI pack rebuilds below: never newer than the engine's own
  std::ifstream h(tk::find_repo_root() / "engine" / "core" / "include" / "paperboat" / "system.h");
  const std::string header{std::istreambuf_iterator<char>(h), {}};
  const auto at = header.find("#define PB_SYSTEM_ABI ");
  REQUIRE(at != std::string::npos);
  const int engine_abi = std::stoi(header.substr(at + 22, header.find('\n', at) - at - 22));
  const int pack_abi = std::stoi(packer_python("print(p.SYSTEM_ABI)", {}));
  CHECK(pack_abi >= 2);
  CHECK(pack_abi <= engine_abi);

  // no module: built, then packed; what the build says (pulling the image the first time) reaches the user as it comes
  std::string said;
  auto r = pack_with(bin, src, pkg, "", &said);
  INFO(r.dump());
  REQUIRE(r["ok"] == true);
  CHECK(calls() == std::vector<std::string>{"module build " + src.string()});
  CHECK_THAT(said, ContainsSubstring(
                       "pulling paperboat-runtime-wasm-build…\nbuilding dc-motor's module in the build image…\n"));
  CHECK(packed_module()["build_image"] == "paperboat-runtime-wasm-build:0.2.0-r1");

  // up to date: not built again
  REQUIRE(pack_with(bin, src, pkg)["ok"] == true);
  CHECK(calls().size() == 1);

  // stale (domain/ changed since): built again, and the new one packed
  std::ofstream(src / "domain" / "motor.cpp") << "// motor, changed\n";
  REQUIRE(pack_with(bin, src, pkg)["ok"] == true);
  CHECK(calls().size() == 2);
  CHECK(packed_module()["sources"] ==
        packer_python("print(p.module_sources(pathlib.Path(sys.argv[1])))", {src.string()}).substr(0, 64));

  // its bytes changed since its build: built again
  std::ofstream(src / "build-wasm" / "station.wasm", std::ios::binary) << "patched";
  REQUIRE(pack_with(bin, src, pkg)["ok"] == true);
  CHECK(calls().size() == 3);

  // built for an older ABI than this engine's: built again (here the engine's is pretended newer)
  REQUIRE(pack_with(bin, src, pkg, "p.SYSTEM_ABI = 3\n")["ok"] ==
          false);  // the stand-in still builds ABI 2: never packed
  CHECK(calls().size() == 4);

  // a stale module at the station's root (from an unpacked .pst, say) doesn't hide the one the build just wrote
  fs::remove_all(src / "build-wasm");
  std::ofstream(src / "station.wasm", std::ios::binary) << "\0asm old";
  std::ofstream(src / "station.wasm.json") << R"({"abi": 1, "build_image": "old", "sources": "old", "sha256": "old"})";
  r = pack_with(bin, src, pkg);
  INFO(r.dump());
  REQUIRE(r["ok"] == true);
  CHECK(calls().size() == 5);
  CHECK(packed_module()["build_image"] == "paperboat-runtime-wasm-build:0.2.0-r1");
  CHECK(packed_module()["sources"] ==
        packer_python("print(p.module_sources(pathlib.Path(sys.argv[1])))", {src.string()}).substr(0, 64));
  fs::remove(src / "station.wasm");
  fs::remove(src / "station.wasm.json");

  // a module that still isn't right after its build is never packed
  const fs::path wrong = fake_paperboat(root / "wrong", "build", 0);
  fs::remove_all(src / "build-wasm");
  const auto bad = pack_with(wrong, src, pkg);
  CHECK(bad["ok"] == false);
  CHECK_THAT(bad["error"].get<std::string>(), ContainsSubstring("abi"));

  // a Paperboat whose build image builds ABI 1 (0.4.0's): building again can't help, so pack says a newer Paperboat is
  // needed, not to rebuild
  const fs::path released = fake_paperboat(root / "released", "build", 1);
  fs::remove_all(src / "build-wasm");
  const auto old = pack_with(released, src, pkg);
  CHECK(old["ok"] == false);
  const std::string too_old = old["error"].get<std::string>();
  CHECK_THAT(too_old, ContainsSubstring("for ABI 1, older than this engine's 2"));
  CHECK_THAT(too_old, ContainsSubstring("this Paperboat is too old"));
  CHECK_THAT(too_old, ContainsSubstring("Install a newer Paperboat"));
  CHECK_THAT(too_old, ContainsSubstring("0.21.0 or newer"));
  CHECK_THAT(too_old, !ContainsSubstring("rebuild it"));
  CHECK(lines_of(root / "released" / "calls.txt").size() == 1);  // built once

  // the same with Paperboat 0.5.0 installed and an older paperboatd still running (left by an upgrade, paperboat's QA
  // 0.5.0, B1): it built the module with its own image, so the fix is to stop it, not a newer Paperboat
  const fs::path stale = fake_paperboat(root / "stale", "build", 1, "0.4.0");
  fs::remove_all(src / "build-wasm");
  const auto stale_daemon = pack_with(stale, src, pkg);
  CHECK(stale_daemon["ok"] == false);
  const std::string restart = stale_daemon["error"].get<std::string>();
  CHECK_THAT(restart, ContainsSubstring("paperboatd 0.4.0 still runs, not the Paperboat 0.5.0 installed"));
  CHECK_THAT(restart, ContainsSubstring("paperboat daemon stop"));
  CHECK_THAT(restart, !ContainsSubstring("Install a newer Paperboat"));
  CHECK(lines_of(root / "stale" / "calls.txt").size() == 1);

  // a Python station with a main.cpp isn't built: as before
  fs::remove(pkg, ec);
  fs::remove_all(src / "build-wasm");
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"dc-motor\"\nversion = \"0.1.0\"\n"
         "language = \"python\"\nrun = \"server.py\"\ndescriptor = \"descriptor.toml\"\n";
  REQUIRE(pack_with(bin, src, pkg)["ok"] == true);
  CHECK(calls().size() == 5);
  fs::remove_all(root, ec);
}

TEST_CASE(
    "pack refuses a C++ station whose module can't be built: no podman or docker, or no paperboat (paperboat#300)") {
  const fs::path root = fs::temp_directory_path() / "pb_pack_no_podman";
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "dc-motor", pkg = root / "dc-motor.pst";
  fs::create_directories(src);
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"dc-motor\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"build/dc-motor\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"motor\"\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";

  const auto r = pack_with(fake_paperboat(root / "bin", "no-podman"), src, pkg);
  CHECK(r["ok"] == false);
  const std::string why = r["error"];
  CHECK_THAT(why, ContainsSubstring("needs podman or docker"));  // the cause
  CHECK_THAT(why, ContainsSubstring("install podman"));  // and the fix
  CHECK_THAT(why,
             !ContainsSubstring("{") && !ContainsSubstring("paperboat: "));  // as words, not the CLI's JSON or prefix
  CHECK_FALSE(fs::exists(pkg));  // never a .pst without its module

  const auto none = pack_with(root / "no-such-paperboat", src, pkg);
  CHECK(none["ok"] == false);
  CHECK_THAT(none["error"].get<std::string>(), ContainsSubstring("install Paperboat"));
  CHECK_FALSE(fs::exists(pkg));
  fs::remove_all(root, ec);
}

namespace {
fs::path find_cli();  // below: the CLI built with these tests
}  // namespace

namespace {
// A stand-in for paperboat-station (PAPERBOAT_STATION): its command line to args.txt beside it, then it ends
fs::path fake_station_host(const fs::path& dir) {
  fs::create_directories(dir);
  const fs::path bin = dir / "paperboat-station";
  std::ofstream(bin) << "#!/usr/bin/env python3\nimport sys\n"
                        "open("
                     << nlohmann::json((dir / "args.txt").string()).dump()
                     << ", 'w').write('\\n'.join(sys.argv[1:]) + '\\n')\n";
  fs::permissions(bin, fs::perms::owner_all);
  return bin;
}

// A PATH with python3 and nothing else: no podman, no docker, no compiler, no CMake
fs::path python_only_path(const fs::path& dir) {
  fs::create_directories(dir);
  const auto which = core::ProcessRunner::run_sync({"sh", "-c", "command -v python3"});
  const fs::path python = which.stdout_text.substr(0, which.stdout_text.find('\n'));
  fs::create_symlink(fs::canonical(python), dir / "python3");
  return dir;
}
}  // namespace

// Older versions that a start unpacked go once a newer one is unpacked, and nothing else in the stations folder does.
TEST_CASE("a newer .pst removes the older versions that a start unpacked and nothing uses (#858)") {
  const fs::path root = fs::weakly_canonical(fs::temp_directory_path()) / ("pb_older_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "furuta", stations = root / "home" / ".paperboat" / "stations";
  fs::create_directories(src);
  std::ofstream(src / "descriptor.toml") << "domain = \"furuta\"\nimport = [\"math\"]\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "CMakeLists.txt") << "project(furuta CXX)\n";
  const fs::path host = fake_station_host(root / "host");
  const std::vector<std::pair<std::string, std::string>> env = {
      {"HOME", (root / "home").string()},
      {"PAPERBOAT_HOME", (root / "home" / "paperboat").string()},
      {"PAPERBOAT_RUNTIME_DIR", (root / "run").string()},
      {"PAPERBOAT_BIN", fake_paperboat(root / "bin", "build").string()},
      {"PAPERBOAT_STATION", host.string()}};
  std::map<std::string, std::optional<std::string>> before;
  for (const auto& [name, value] : env) {
    if (const char* v = std::getenv(name.c_str())) before[name] = v;
    else before[name] = std::nullopt;
    ::setenv(name.c_str(), value.c_str(), 1);
  }
  const auto pack = [&](const std::string& version) {
    std::ofstream(src / "station.toml") << "[station]\nformat = 0\nname = \"furuta\"\nversion = \"" << version
                                        << "\"\nlanguage = \"cpp\"\nrun = \"build/furuta\"\n"
                                           "descriptor = \"descriptor.toml\"\n";
    const fs::path pst = root / ("furuta-" + version + ".pst");
    const auto packed = core::StationManager::pack_station(src, pst, /*fast=*/true);
    for (const auto& error : packed.errors) UNSCOPED_INFO(error);
    REQUIRE(packed.ok);
    return pst;
  };
  const auto start = [](const fs::path& pst) {
    core::StationRunOptions opts;
    opts.port = 18734;
    return core::StationManager::run_station(pst, opts);
  };

  const fs::path first = pack("0.1.0");
  REQUIRE(start(first) == 0);
  // the same version under other names, each in a folder of its own, then each used in some way
  for (const char* name : {"unused", "saved", "edited", "locked", "worked", "named", "served", "starting"}) {
    fs::copy_file(first, root / (std::string(name) + ".pst"));
    REQUIRE(start(root / (std::string(name) + ".pst")) == 0);
  }
  const fs::path cache = paperboat::core::examples::build_dir(stations / "furuta-0.1.0");  // a native build's
  fs::create_directories(cache);
  // what running a station makes in its folder doesn't keep it
  fs::create_directories(stations / "unused" / "__pycache__");
  std::ofstream(stations / "unused" / "__pycache__" / "station.pyc") << "cache";
  fs::create_directories(stations / "unused" / "build-wasm");
  std::ofstream(stations / "unused" / "build-wasm" / "station.wasm") << "module";
  // a person's: a flow saved in it, a changed source, a file made read-only, a copy of an unpacked folder, a package
  // unpacked there by the command, a station written there
  std::ofstream(stations / "saved" / "mine.psf") << "{}";
  std::ofstream(stations / "edited" / "main.cpp", std::ios::app) << "// mine\n";
  fs::permissions(stations / "locked" / "main.cpp", fs::perms::owner_read);
  fs::copy(stations / "unused", stations / "copied", fs::copy_options::recursive);
  REQUIRE(core::StationManager::unpack_station(first, stations / "by-command", /*verify=*/true).ok);
  fs::create_directories(stations / "written");
  std::ofstream(stations / "written" / "station.toml")
      << "[station]\nformat = 0\nname = \"furuta\"\nversion = \"0.0.1\"\nlanguage = \"cpp\"\n";
  // in use: a process works in one, another names a file of one, a station is recorded as running from one, and a
  // start as on its way from one
  const int works = core::ProcessRunner::run_detached({"sleep", "60"}, stations / "worked");
  const int names = core::ProcessRunner::run_detached(
      {"sh", "-c", "sleep 60; true", "station", (stations / "named" / "main.cpp").string()});
  REQUIRE(works > 0);
  REQUIRE(names > 0);
  const int listener = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  REQUIRE(::bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
  REQUIRE(::listen(listener, 16) == 0);
  socklen_t len = sizeof(addr);
  REQUIRE(::getsockname(listener, reinterpret_cast<sockaddr*>(&addr), &len) == 0);
  core::RunningStation running;
  running.port = ntohs(addr.sin_port);
  running.pid = ::getpid();
  running.station_dir = stations / "served";
  core::StationManager::register_running_station(running);
  core::StartingStation starting{.name = "starting",
                                 .dir = stations / "starting",
                                 .port = test_port(),
                                 .pid = ::getpid(),
                                 .state = "starting",
                                 .stage = "waiting",
                                 .started_at_ms = 0,
                                 .updated_at_ms = 0,
                                 .error = {}};
  core::StationManager::write_start_record(starting);

  const fs::path second = pack("0.2.0");
  REQUIRE(start(second) == 0);
  for (const char* gone : {"furuta-0.1.0", "unused"}) CHECK_FALSE(fs::exists(stations / gone));
  CHECK_FALSE(fs::exists(cache));
  for (const char* kept : {"saved", "edited", "locked", "worked", "named", "served", "starting", "copied", "by-command",
                           "written", "furuta-0.2.0"})
    CHECK(fs::is_regular_file(stations / kept / "station.toml"));
  CHECK(fs::is_regular_file(stations / "saved" / "mine.psf"));

  // what was in use goes at a later start, when it no longer is
  core::ProcessRunner::kill_pgid(works);
  core::ProcessRunner::kill_pgid(names);
  core::ProcessRunner::reap_detached();
  ::close(listener);
  core::StationManager::unregister_running_station(running.port);
  core::StationManager::remove_start_record(starting.pid);
  REQUIRE(start(second) == 0);
  for (const char* gone : {"worked", "named", "served", "starting"}) CHECK_FALSE(fs::exists(stations / gone));
  for (const char* kept : {"saved", "edited", "locked", "copied", "by-command", "written", "furuta-0.2.0"})
    CHECK(fs::is_directory(stations / kept));

  // an older one opened by its own .pst runs as that version, the newer one stays, and its name still means the newer
  fs::remove(host.parent_path() / "args.txt", ec);
  REQUIRE(start(first) == 0);
  const auto args = lines_of(host.parent_path() / "args.txt");
  REQUIRE(args.size() > 1);
  CHECK(fs::path(args[1]).parent_path() == stations / "furuta-0.1.0");
  CHECK(fs::is_directory(stations / "furuta-0.2.0"));
  CHECK(core::StationManager::resolve_station_dir("furuta") == stations / "furuta-0.2.0");

  // a folder that no unpack made isn't replaced by a .pst of its name
  fs::create_directories(stations / "own");
  std::ofstream(stations / "own" / "notes.txt") << "mine\n";
  fs::copy_file(second, root / "own.pst");
  CHECK(start(root / "own.pst") != 0);
  CHECK(fs::is_regular_file(stations / "own" / "notes.txt"));
  CHECK_FALSE(fs::exists(stations / "own" / "station.toml"));

  fs::permissions(stations / "locked" / "main.cpp", fs::perms::owner_all, ec);
  for (const auto& [name, value] : before) {
    if (value) ::setenv(name.c_str(), value->c_str(), 1);
    else ::unsetenv(name.c_str());
  }
  fs::remove_all(root, ec);
}

TEST_CASE(
    "a C++ station starts in paperboat-station from its module: a current one with no podman or docker (paperboat#301)") {
  const fs::path root =
      fs::weakly_canonical(fs::temp_directory_path()) / ("pb_start_in_host_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "dc-motor";
  fs::create_directories(src / "domain");
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"dc-motor\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"build/dc-motor\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"motor\"\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "domain" / "motor.cpp") << "// motor\n";
  std::ofstream(src / "CMakeLists.txt") << "project(dc_motor CXX)\n";
  const fs::path tools = root / "bin", host = fake_station_host(root / "host");
  const fs::path builds = fake_paperboat(tools, "build", 2);
  const auto kept = [](const char* name) -> std::optional<std::string> {
    const char* v = std::getenv(name);
    return v ? std::optional<std::string>(v) : std::nullopt;
  };
  const auto path = kept("PATH"), runtime = kept("PAPERBOAT_RUNTIME_DIR");
  ::setenv("PAPERBOAT_RUNTIME_DIR", (root / "run").c_str(), 1);
  ::setenv("PAPERBOAT_STATION", host.c_str(), 1);
  const auto start = [&](const fs::path& paperboat, const fs::path& target = {}) {
    ::setenv("PAPERBOAT_BIN", paperboat.c_str(), 1);
    ::setenv("PATH", python_only_path(root / ("path-" + std::to_string(std::rand()))).c_str(), 1);
    fs::remove(host.parent_path() / "args.txt", ec);
    core::StationRunOptions opts;
    opts.port = 18731;
    const int code = core::StationManager::run_station(target.empty() ? src : target, opts);
    ::setenv("PATH", path ? path->c_str() : "/usr/bin:/bin", 1);
    return code;
  };
  const auto host_args = [&] { return lines_of(host.parent_path() / "args.txt"); };
  const auto calls = [&] { return lines_of(tools / "calls.txt"); };

  // no module yet: built once (the build image), then the host starts from it
  REQUIRE(start(builds) == 0);
  CHECK(calls().size() == 1);
  const std::vector<std::string> expected = {"--module",     (src / "build-wasm" / "station.wasm").string(),
                                             "--descriptor", (src / "descriptor.toml").string(),
                                             "--port",       "18731"};
  CHECK(host_args() == expected);

  // current: started as it is, with neither podman nor docker (nor a compiler) on the PATH; nothing is built
  const fs::path refuses = fake_paperboat(root / "no-podman", "no-podman");
  REQUIRE(start(refuses) == 0);
  CHECK(lines_of(root / "no-podman" / "calls.txt").empty());
  CHECK(host_args() == expected);
  CHECK_FALSE(fs::exists(src / "build"));  // nothing compiled natively

  // a .pst carrying its current module starts the same way, with neither podman nor docker: its unpacked module is
  // taken as it is (pack leaves station.wasm.json out; unpack writes it back from PACKAGE.json's module)
  const fs::path pkg = root / "dc-motor.pst";
  REQUIRE(pack_with(builds, src, pkg)["ok"] == true);
  CHECK(calls().size() == 1);  // the module was current: pack built nothing
  REQUIRE(start(refuses, pkg) == 0);
  CHECK(lines_of(root / "no-podman" / "calls.txt").empty());
  const auto pst_args = host_args();
  REQUIRE(pst_args.size() == expected.size());
  CHECK(pst_args[0] == "--module");
  CHECK(fs::path(pst_args[1]).filename() == "station.wasm");
  CHECK(fs::path(pst_args[1]).parent_path() != src / "build-wasm");  // the .pst's own, unpacked
  CHECK(fs::path(pst_args[3]).filename() == "descriptor.toml");
  // and again, from the same unpacked folder
  REQUIRE(start(refuses, pkg) == 0);
  CHECK(lines_of(root / "no-podman" / "calls.txt").empty());
  // and opened: a flow file naming the .pst, run headless by the CLI with a PATH of python3 only
  std::ofstream(root / "flow.psf")
      << nlohmann::json{{"paperboat", 1},
                        {"station", {{"name", "dc-motor"}, {"version", "0.1.0"}, {"path", "dc-motor.pst"}}},
                        {"flow", {{"nodes", nlohmann::json::array()}, {"edges", nlohmann::json::array()}}}}
             .dump();
  fs::remove(host.parent_path() / "args.txt", ec);
  ::setenv("PAPERBOAT_BIN", refuses.c_str(), 1);
  const auto opened = core::ProcessRunner::run_sync(
      {find_cli().string(), "open", (root / "flow.psf").string(), "--run", "--port", "18735"}, tk::find_repo_root(),
      {{"PATH", python_only_path(root / "path-open").string()}});
  INFO(opened.stdout_text << opened.stderr_text);
  CHECK(opened.exit_code == 0);
  CHECK(lines_of(root / "no-podman" / "calls.txt").empty());
  const auto open_args = host_args();
  REQUIRE(open_args.size() >= 2);
  CHECK(fs::path(open_args[1]).filename() == "station.wasm");
  CHECK(std::find(open_args.begin(), open_args.end(), "--run") != open_args.end());

  // stale (domain/ changed) and nothing to build it with: refused, with the cause and the fix
  std::ofstream(src / "domain" / "motor.cpp") << "// motor, changed\n";
  CHECK(start(refuses) != 0);
  CHECK(lines_of(root / "no-podman" / "calls.txt").size() == 1);
  CHECK_FALSE(fs::exists(host.parent_path() / "args.txt"));
  const auto failed = core::StationManager::list_starting_stations();
  REQUIRE_FALSE(failed.empty());
  CHECK_THAT(failed.back().error, ContainsSubstring("needs podman or docker"));
  CHECK_THAT(failed.back().error, ContainsSubstring("install podman"));

  // a module for station ABI 1 (built before 0.4) is built again, as a stale one is
  const fs::path old = fake_paperboat(root / "old", "build", 1);
  CHECK(start(old) != 0);  // the stand-in still builds ABI 1: never run
  CHECK_THAT(core::StationManager::list_starting_stations().back().error,
             ContainsSubstring("this Paperboat is too old"));
  REQUIRE(start(builds) == 0);
  CHECK(calls().size() == 2);

  // no station host at all: says how to get one
  ::unsetenv("PAPERBOAT_STATION");
  CHECK(start(root / "no-such-paperboat") != 0);
  CHECK_THAT(core::StationManager::list_starting_stations().back().error, ContainsSubstring("paperboat-station"));
  CHECK_THAT(core::StationManager::list_starting_stations().back().error, ContainsSubstring("install Paperboat"));

  // an older Paperboat (0.4.0 has no station host): the same words say which to install
  fs::create_directories(root / "pb040");
  std::ofstream(root / "pb040" / "paperboat")
      << "#!/bin/sh\n[ \"$1\" = --version ] && echo 'paperboat 0.4.0' && exit 0\nexit 2\n";
  fs::permissions(root / "pb040" / "paperboat", fs::perms::owner_all);
  CHECK(start(root / "pb040" / "paperboat") != 0);
  CHECK_THAT(core::StationManager::list_starting_stations().back().error,
             ContainsSubstring("install Paperboat 0.17.0 or newer"));

  ::unsetenv("PAPERBOAT_BIN");
  if (runtime) ::setenv("PAPERBOAT_RUNTIME_DIR", runtime->c_str(), 1);
  else ::unsetenv("PAPERBOAT_RUNTIME_DIR");
  fs::remove_all(root, ec);
}

// Paperboat's QA of P8 (B2): an example installed with a package is read-only, and its module was built into its own
// build-wasm/: "can't make …/build-wasm: Permission denied". A station whose folder can't be written (an example, or a
// read-only folder) keeps its module where its native build goes, in Simplicial's cache, never in its folder.
// What `station/find` matches a host's export by: a start from the folder of an unpacked package, by its path or its
// name, says the digest it holds, as a start from the .pst does (#656).
TEST_CASE("a station started from an unpacked package's folder is listed with the export's digest (#656)") {
  // a station host built with an older Simplicial says nothing of itself: the starter says it, under its name
  const bool older = GENERATE(false, true);
  const fs::path root = fs::temp_directory_path() / ("pb_folder_digest_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path installed = root / "home" / ".paperboat" / "stations" / "tiny";
  fs::create_directories(installed);
  std::ofstream(installed / "station.toml")
      << "[station]\nformat = 0\nname = \"tiny\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"build/tiny\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(installed / "descriptor.toml") << "domain = \"tiny\"\nimport = [\"math\"]\n";
  std::ofstream(installed / "main.cpp") << "int main() {}\n";
  std::ofstream(installed / "CMakeLists.txt") << "project(tiny CXX)\n";
  const std::string sha(64, 'c');
  std::ofstream(installed / ".pst-stamp.json") << "{\"sha256\": \"" << sha << "\"}";
  if (older) std::ofstream(installed / "says-nothing") << "";
  const fs::path host = PAPERBOAT_STAND_IN_STATION;  // a station host that serves, and says it runs
  const fs::path paperboat = fake_paperboat(root / "paperboat", "build");

  const char* own = std::getenv("PAPERBOAT_RUNTIME_DIR");
  const auto runtime = own ? std::optional<std::string>(own) : std::nullopt;
  ::setenv("PAPERBOAT_RUNTIME_DIR", (root / "run").c_str(), 1);
  const int port = test_port();
  const int start = core::ProcessRunner::run_detached(
      {find_cli().string(), "start", installed.string(), "--port", std::to_string(port)}, {},
      {{"HOME", (root / "home").string()},
       {"PAPERBOAT_HOME", (root / "home" / "paperboat").string()},
       {"PAPERBOAT_BIN", paperboat.string()},
       {"PAPERBOAT_STATION", host.string()}},
      root / "start.log");
  REQUIRE(start > 0);
  std::optional<core::RunningStation> running;
  for (int i = 0; i < 600 && !running; ++i) {
    for (const auto& r : core::StationManager::list_running_stations())
      if (r.port == port) running = r;
    if (!running) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  if (running) core::ProcessRunner::kill_pid(running->pid);
  core::ProcessRunner::kill_pgid(start);
  if (runtime) ::setenv("PAPERBOAT_RUNTIME_DIR", runtime->c_str(), 1);
  else ::unsetenv("PAPERBOAT_RUNTIME_DIR");
  std::stringstream log;
  log << std::ifstream(root / "start.log").rdbuf();
  INFO(log.str());
  REQUIRE(running);
  CHECK(running->package_sha256 == sha);
  CHECK(running->engine == (older ? "tiny" : "stand-in"));
  fs::remove_all(root, ec);
}

// The page server gives a window's start a port it found free. A program that has it by the time the station wants it
// stays, another station of ours too, and the start says that is what happened: the window then starts it on another.
TEST_CASE("a window's start whose port was taken says so, and stops nothing") {
  const fs::path root = fs::temp_directory_path() / ("pb_port_taken_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path dir = root / "tiny";
  fs::create_directories(dir);
  std::ofstream(dir / "station.toml") << "[station]\nformat = 0\nname = \"tiny\"\nversion = \"0.1.0\"\n"
                                         "language = \"cpp\"\nrun = \"build/tiny\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(dir / "descriptor.toml") << "domain = \"tiny\"\nimport = [\"math\"]\n";
  std::ofstream(dir / "main.cpp") << "int main() {}\n";
  std::ofstream(dir / "CMakeLists.txt") << "project(tiny CXX)\n";
  // the other program: it listens on the port it is given, in a session of its own, and says so
  const fs::path other = root / "other.py";
  std::ofstream(other) << "#!/usr/bin/env python3\n"
                          "import os, socket, sys, time\n"
                          "try: os.setsid()\n"
                          "except OSError: pass\n"
                          "s = socket.socket()\n"
                          "s.bind(('127.0.0.1', int(sys.argv[1])))\n"
                          "s.listen()\n"
                          "open(sys.argv[2] + '.new', 'w').write(str(os.getpid()))\n"
                          "os.replace(sys.argv[2] + '.new', sys.argv[2])\n"
                          "time.sleep(60)\n";
  // a station host that finds its port taken as it gets there, and ends
  const fs::path host = root / "host.sh";
  std::ofstream(host) << "#!/bin/sh\n"
                         "prev=\n"
                         "for a; do [ \"$prev\" = --port ] && port=$a; prev=$a; done\n"
                         "\""
                      << other.string() << "\" \"$port\" \"" << (root / "late.pid").string()
                      << "\" >/dev/null 2>&1 &\n"
                         "while [ ! -e \""
                      << (root / "late.pid").string()
                      << "\" ]; do sleep 0.05; done\n"
                         "echo \"error: port $port is in use by another program\" >&2\n"
                         "exit 1\n";
  fs::permissions(other, fs::perms::owner_all);
  fs::permissions(host, fs::perms::owner_all);
  const fs::path paperboat = fake_paperboat(root / "paperboat", "build");

  const char* own = std::getenv("PAPERBOAT_RUNTIME_DIR");
  const auto runtime = own ? std::optional<std::string>(own) : std::nullopt;
  ::setenv("PAPERBOAT_RUNTIME_DIR", (root / "run").c_str(), 1);
  const auto said_by = [&](int port) {
    const auto status = nlohmann::json::parse(core::StationManager::status_json(std::to_string(port)));
    for (const auto& one : status.at("stations"))
      if (one.value("state", "") == "failed") return one;
    return nlohmann::json::object();
  };
  const auto start = [&](int port) {
    return core::ProcessRunner::run_sync({find_cli().string(), "start", dir.string(), "--port", std::to_string(port)},
                                         {},
                                         {{core::kWindowStartEnv, "1"},
                                          {"HOME", (root / "home").string()},
                                          {"PAPERBOAT_HOME", (root / "home" / "paperboat").string()},
                                          {"PAPERBOAT_BIN", paperboat.string()},
                                          {"PAPERBOAT_STATION", host.string()}},
                                         std::chrono::seconds(60));
  };
  const auto read_pid = [](const fs::path& at) {
    int pid = 0;
    std::ifstream(at) >> pid;
    return pid;
  };

  // taken before the start looks: by a station of ours, as its record says, which a command line's start would stop
  const int before = test_port();
  const int ours =
      core::ProcessRunner::run_detached({other.string(), std::to_string(before), (root / "before.pid").string()});
  REQUIRE(ours > 0);
  for (int i = 0; i < 200 && !fs::exists(root / "before.pid"); ++i)  // written once it listens
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  REQUIRE(core::StationManager::is_port_listening(before));
  core::RunningStation record;
  record.port = before;
  record.pid = ours;
  core::StationManager::register_running_station(record);
  const auto first = start(before);
  INFO(first.stdout_text << first.stderr_text);
  CHECK(first.exit_code == 1);
  CHECK(said_by(before).value("port_taken", false));
  CHECK(said_by(before).value("error", "") == "port " + std::to_string(before) + " is in use by another program");
  CHECK(core::StationManager::is_port_listening(before));  // not stopped,
  CHECK_FALSE(fs::exists(root / "late.pid"));  // and no station was started to take its place
  core::ProcessRunner::kill_pid(record.pid);
  core::StationManager::unregister_running_station(before);

  // taken between the start's look and its station's: the station ends, and the start says the same
  const int late = test_port();
  const auto second = start(late);
  INFO(second.stdout_text << second.stderr_text);
  CHECK(second.exit_code == 1);
  CHECK(said_by(late).value("port_taken", false));
  CHECK(said_by(late).value("error", "") == "port " + std::to_string(late) + " is in use by another program");
  if (const int pid = read_pid(root / "late.pid"); pid > 0) core::ProcessRunner::kill_pid(pid);

  if (runtime) ::setenv("PAPERBOAT_RUNTIME_DIR", runtime->c_str(), 1);
  else ::unsetenv("PAPERBOAT_RUNTIME_DIR");
  fs::remove_all(root, ec);
}

TEST_CASE("a read-only C++ station builds and keeps its module in the cache, not in its folder", "[station]") {
  const fs::path root =
      fs::weakly_canonical(fs::temp_directory_path()) / ("pb_module_read_only_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "opt-01";
  fs::create_directories(src / "domain");
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"opt-01\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"build/opt-01\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"opt\"\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "domain" / "opt.cpp") << "// opt\n";
  const auto read_only = [](const fs::path& d) {
    for (const auto& f : fs::recursive_directory_iterator(d))
      if (f.is_directory())
        fs::permissions(f.path(), fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write,
                        fs::perm_options::remove);
    fs::permissions(d, fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write,
                    fs::perm_options::remove);
  };
  read_only(src);  // as `paperboat package install` leaves an example: dr-xr-xr-x
  const fs::path tools = root / "bin", host = fake_station_host(root / "host");
  const fs::path builds = fake_paperboat(tools, "build", 2), refuses = fake_paperboat(root / "no-podman", "no-podman");
  const auto kept = [](const char* name) -> std::optional<std::string> {
    const char* v = std::getenv(name);
    return v ? std::optional<std::string>(v) : std::nullopt;
  };
  const auto path = kept("PATH"), runtime = kept("PAPERBOAT_RUNTIME_DIR"), home = kept("PAPERBOAT_HOME");
  ::setenv("PAPERBOAT_RUNTIME_DIR", (root / "run").c_str(), 1);
  ::setenv("PAPERBOAT_HOME", (root / "home").c_str(), 1);
  ::setenv("PAPERBOAT_STATION", host.c_str(), 1);
  const auto start = [&](const fs::path& paperboat) {
    ::setenv("PAPERBOAT_BIN", paperboat.c_str(), 1);
    ::setenv("PATH", python_only_path(root / ("path-" + std::to_string(std::rand()))).c_str(), 1);
    fs::remove(host.parent_path() / "args.txt", ec);
    core::StationRunOptions opts;
    opts.port = 18733;
    const int code = core::StationManager::run_station(src, opts);
    ::setenv("PATH", path ? path->c_str() : "/usr/bin:/bin", 1);
    return code;
  };
  const fs::path cached = core::examples::scratch(src) / "build-wasm";  // where its native build would go too
  CHECK_THAT(cached.string(), ContainsSubstring((root / "home").string()));

  // built once, into the cache: the station's own folder is untouched
  REQUIRE(start(builds) == 0);
  const auto calls = lines_of(tools / "calls.txt");
  REQUIRE(calls.size() == 1);
  CHECK(calls[0] == "module build " + src.string() + " --to " + cached.string());
  const auto args = lines_of(host.parent_path() / "args.txt");
  REQUIRE(args.size() >= 4);
  CHECK(args[1] == (cached / "station.wasm").string());
  CHECK(args[3] == (src / "descriptor.toml").string());  // its descriptor and files, read where they are
  CHECK_FALSE(fs::exists(src / "build-wasm"));

  // current in the cache: started as it is, nothing built
  REQUIRE(start(refuses) == 0);
  CHECK(lines_of(root / "no-podman" / "calls.txt").empty());
  CHECK(lines_of(host.parent_path() / "args.txt")[1] == (cached / "station.wasm").string());

  ::unsetenv("PAPERBOAT_BIN");
  ::unsetenv("PAPERBOAT_STATION");
  for (const auto& [name, was] : {std::pair{"PAPERBOAT_RUNTIME_DIR", runtime}, {"PAPERBOAT_HOME", home}})
    if (was) ::setenv(name, was->c_str(), 1);
    else ::unsetenv(name);
  fs::permissions(src, fs::perms::owner_all, fs::perm_options::add);
  fs::permissions(src / "domain", fs::perms::owner_all, fs::perm_options::add);
  fs::remove_all(root, ec);
}

TEST_CASE(
    "a C++ station that needs an optional toolkit starts from its module when the build image carries it, else natively, saying why (paperboat#392)") {
  const fs::path root =
      fs::weakly_canonical(fs::temp_directory_path()) / ("pb_start_toolkit_native_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  // a checkout with the opencv toolkit installed, which paperboat lists as optional
  fs::create_directories(root / "engine" / "toolkit" / "opencv");
  std::ofstream(root / "commands.toml") << "";
  fs::create_directory_symlink(tk::find_repo_root() / "scripts",
                               root / "scripts");  // its package_station.py asks paperboat
  std::ofstream(root / "engine" / "toolkit" / "opencv" / "toolkit.toml") << "name = \"opencv\"\noptional = true\n";
  const std::string listed = "[[toolkits]]\nname = \"opencv\"\nkind = \"optional\"\ndescription = \"OpenCV\"\n";
  // a station that needs it, already built natively (build/vision): it writes down its arguments and its reason
  const fs::path src = root / "vision";
  fs::create_directories(src / "build");
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"vision\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"build/vision\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"vision\"\n";
  std::ofstream(src / "toolkit_requirements.toml") << "toolkits = [\"opencv\"]\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";  // its module's sources
  std::ofstream(src / "CMakeLists.txt") << "project(vision CXX)\n";
  fs::create_directories(src / "domain");
  std::ofstream(src / "domain" / "vision.cpp") << "// vision\n";
  std::ofstream(src / "build" / "vision")
      << "#!/bin/sh\necho \"$@\" > " << (root / "native.txt").string() << "\n"
      << "printf '%s' \"$PAPERBOAT_STATION_NATIVE\" > " << (root / "why.txt").string() << "\n";
  fs::permissions(src / "build" / "vision", fs::perms::owner_all);
  const fs::path host = fake_station_host(root / "host");
  // a paperboat whose `module toolkits --json` says `answer` (exiting with `code`), and builds nothing
  const auto paperboat = [&](const std::string& name, const nlohmann::json& answer, int code) {
    fs::create_directories(root / name);
    const fs::path bin = root / name / "paperboat";
    std::ofstream(bin) << "#!/bin/sh\ncat <<'EOF'\n" << answer.dump() << "\nEOF\nexit " << code << "\n";
    fs::permissions(bin, fs::perms::owner_all);
    return stand_in::paperboat(root / name, listed, bin);
  };
  const auto kept = [](const char* name) -> std::optional<std::string> {
    const char* v = std::getenv(name);
    return v ? std::optional<std::string>(v) : std::nullopt;
  };
  const auto repo = kept("PAPERBOAT_ROOT"), runtime = kept("PAPERBOAT_RUNTIME_DIR"), bin = kept("PAPERBOAT_BIN");
  ::setenv("PAPERBOAT_ROOT", root.c_str(), 1);  // this checkout, with its toolkit installed
  ::setenv("PAPERBOAT_STATION", host.c_str(), 1);
  ::setenv("PAPERBOAT_RUNTIME_DIR", (root / "run").c_str(), 1);
  const auto start = [&](const fs::path& with, bool build = false) {  // natively, it's built already
    ::setenv("PAPERBOAT_BIN", with.c_str(), 1);
    for (const char* f : {"native.txt", "why.txt"}) fs::remove(root / f, ec);
    fs::remove(root / "host" / "args.txt", ec);
    core::StationRunOptions opts;
    opts.port = 18732;
    opts.build = build;
    return core::StationManager::run_station(src, opts);
  };
  const auto why = [&] {
    std::ifstream in(root / "why.txt");
    return std::string(std::istreambuf_iterator<char>(in), {});
  };

  SECTION("no Paperboat here: the reason says it isn't installed") {
    CHECK(start(root / "no-such" / "paperboat") == 0);
    CHECK(lines_of(root / "native.txt") == std::vector<std::string>{"--port 18732"});
    CHECK_THAT(why(), ContainsSubstring("it needs the opencv toolkit, and Paperboat isn't installed here"));
    CHECK_THAT(why(), ContainsSubstring((root / "no-such" / "paperboat").string()));
    CHECK_THAT(why(), ContainsSubstring("build image links it into the station's module"));
    CHECK_THAT(why(), !ContainsSubstring("links no toolkits"));
  }
  SECTION("a Paperboat without `module toolkits` (0.4.0): its build image links none") {
    CHECK(start(paperboat(
              "old", {{"error", "no command 'module toolkits' · module has build: paperboat help lists them"}}, 2)) ==
          0);
    CHECK(lines_of(root / "native.txt") == std::vector<std::string>{"--port 18732"});  // its own binary
    CHECK_FALSE(fs::exists(root / "host" / "args.txt"));  // not the station host
    CHECK_THAT(why(), ContainsSubstring("it needs the opencv toolkit"));
    CHECK_THAT(why(), ContainsSubstring("links no toolkits"));
  }
  SECTION("a build image that doesn't carry it: the reason names it") {
    CHECK(start(paperboat("lacks", {{"toolkits", nlohmann::json::array()}, {"missing", {"opencv"}}}, 0)) == 0);
    CHECK(lines_of(root / "native.txt") == std::vector<std::string>{"--port 18732"});
    CHECK_FALSE(fs::exists(root / "host" / "args.txt"));
    CHECK(why() ==
          "It runs natively, not from its module: it needs the opencv toolkit, which Paperboat's build image "
          "doesn't carry yet");
  }
  SECTION("Paperboat can't say: natively, with its error") {
    CHECK(start(paperboat("broken", {{"error", "registry unreadable"}}, 1)) == 0);
    CHECK(lines_of(root / "native.txt") == std::vector<std::string>{"--port 18732"});
    CHECK_THAT(why(), ContainsSubstring("registry unreadable"));
  }
  SECTION("named only in station.toml's toolkits: read as toolkit_requirements.toml is, so the same reason") {
    fs::remove(src / "toolkit_requirements.toml");
    std::ofstream(src / "station.toml")
        << "[station]\nformat = 0\nname = \"vision\"\nversion = \"0.1.0\"\n"
           "language = \"cpp\"\nrun = \"build/vision\"\ndescriptor = \"descriptor.toml\"\n"
           "toolkits = [\"opencv\", \"__all__\"]\n";
    CHECK(tk::load_toolkit_requirements(src, tk::list_toolkits(root, src)) == std::vector<std::string>{"opencv"});
    CHECK(start(paperboat("lacks2", {{"toolkits", nlohmann::json::array()}, {"missing", {"opencv"}}}, 0)) == 0);
    CHECK(lines_of(root / "native.txt") == std::vector<std::string>{"--port 18732"});
    CHECK(why() ==
          "It runs natively, not from its module: it needs the opencv toolkit, which Paperboat's build image "
          "doesn't carry yet");
  }
  SECTION("named only in the descriptor station.toml names, as paperboat reads it: the same reason") {
    fs::remove(src / "toolkit_requirements.toml");
    std::ofstream(src / "station.toml")
        << "[station]\nformat = 0\nname = \"vision\"\nversion = \"0.1.0\"\n"
           "language = \"cpp\"\nrun = \"build/vision\"\ndescriptor = \"tracker.toml\"\n";
    std::ofstream(src / "tracker.toml") << "domain = \"vision\"\nimport = [\"base\", \"opencv\"]\n";
    CHECK(tk::load_toolkit_requirements(src, tk::list_toolkits(root, src)) == std::vector<std::string>{"opencv"});
    fs::remove(src / "tracker.toml");
  }
  SECTION("check and pack take the build image's toolkits, as the start does: none installed here (paperboat#392)") {
    fs::remove_all(root / "engine" / "toolkit" / "opencv");
    const fs::path builds = fake_paperboat(root / "carries", "build", 2);  // its `module toolkits`: none missing
    ::setenv("PAPERBOAT_BIN", builds.c_str(), 1);
    const auto checked = core::StationManager::check_station(src, /*fast=*/true);
    for (const auto& e : checked.errors) UNSCOPED_INFO(e);
    CHECK(checked.ok);
    CHECK(checked.missing_toolkits.empty());
    const auto packed = core::StationManager::pack_station(src, root / "vision.pst", /*fast=*/true);
    for (const auto& e : packed.errors) UNSCOPED_INFO(e);
    CHECK(packed.ok);
    // natively (the image lacks it), the toolkit must be installed here: check still says which
    ::setenv("PAPERBOAT_BIN",
             paperboat("lacks3", {{"toolkits", nlohmann::json::array()}, {"missing", {"opencv"}}}, 0).c_str(), 1);
    const auto native = core::StationManager::check_station(src, /*fast=*/true);
    CHECK_FALSE(native.ok);
    CHECK(native.missing_toolkits == std::vector<std::string>{"opencv"});
  }
  SECTION("a build image that carries it: from its module, with the toolkit not installed here") {
    fs::remove_all(root / "engine" / "toolkit" / "opencv");
    const fs::path builds = fake_paperboat(root / "carries", "build", 2);  // its `module toolkits`: none missing
    CHECK(start(builds, /*build=*/true) == 0);  // its module, built once in the image
    CHECK_FALSE(fs::exists(root / "native.txt"));
    const auto args = lines_of(root / "host" / "args.txt");
    REQUIRE(args.size() >= 2);
    CHECK(args[1] == (src / "build-wasm" / "station.wasm").string());
  }

  ::unsetenv("PAPERBOAT_STATION");
  const auto put_back = [](const char* name, const std::optional<std::string>& v) {
    v ? (void)::setenv(name, v->c_str(), 1) : (void)::unsetenv(name);
  };
  put_back("PAPERBOAT_ROOT", repo);
  put_back("PAPERBOAT_RUNTIME_DIR", runtime);
  put_back("PAPERBOAT_BIN", bin);
  fs::remove_all(root, ec);
}

TEST_CASE(
    "a station that runs an FMU (Articula's FMU path) doesn't start, check or pack: it names the export that makes it again (articula#186)") {
  const fs::path root = fs::temp_directory_path() / ("pb_start_fmu_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  // Articula 0.1.1's export: an FMU it loads from PAPERBOAT_FMU_DIR; 0.2.0 and 0.3.0's add a `native` line
  const auto station = [&](const std::string& name, const std::string& extra) {
    const fs::path src = root / name;
    fs::create_directories(src / "build");
    fs::create_directories(src / "fmu");
    fs::create_directories(src / "domain");
    std::ofstream(src / "station.toml") << "[station]\n"
                                        << extra << "format = 0\nname = \"" << name
                                        << "\"\nversion = \"0.1.0\"\n"
                                           "language = \"cpp\"\nrun = \"build/"
                                        << name << "\"\ndescriptor = \"descriptor.toml\"\n";
    std::ofstream(src / "descriptor.toml") << "domain = \"motor\"\n";
    std::ofstream(src / "CMakeLists.txt") << "project(motor CXX)\n";
    std::ofstream(src / "main.cpp") << "int main() {}\n";
    std::ofstream(src / "domain" / "motor.cpp") << "const char* dir = PAPERBOAT_FMU_DIR;\n";
    std::ofstream(src / "fmu" / "MotorViz.fmu") << "PK";
    std::ofstream(src / "build" / name) << "#!/bin/sh\necho \"$@\" > " << (root / "native.txt").string() << "\n";
    fs::permissions(src / "build" / name, fs::perms::owner_all);
    return src;
  };
  const fs::path old = station("motor-viz", "");
  const fs::path marked = station("ends", "native = \"Ends takes the FMU path, which can't be packed into a .pst\"\n");
  const fs::path host = fake_station_host(root / "host");
  const auto kept = [](const char* name) -> std::optional<std::string> {
    const char* v = std::getenv(name);
    return v ? std::optional<std::string>(v) : std::nullopt;
  };
  const auto runtime = kept("PAPERBOAT_RUNTIME_DIR");
  ::setenv("PAPERBOAT_RUNTIME_DIR", (root / "run").c_str(), 1);
  ::setenv("PAPERBOAT_STATION", host.c_str(), 1);

  const std::string said =
      "It runs an FMU (fmu/MotorViz.fmu), which Simplicial doesn't run: a station runs from its "
      "WebAssembly module, and an FMU is native code. Export it again on the equations "
      "path, with Articula 0.4.0 or newer: articula export --from-pst ";
  CHECK(core::StationManager::fmu_refusal(old, root / "MotorViz.pst") == said + (root / "MotorViz.pst").string());
  CHECK(core::StationManager::fmu_refusal(old) == said + "<its .pst>");
  CHECK(core::StationManager::fmu_refusal(marked) == said + "<its .pst>");
  CHECK(core::StationManager::fmu_refusal(root / "host").empty());
  CHECK(core::StationManager::fmu_refusal(root / "with spaces", "/a b/Motor.pst").empty());  // no FMU there
  // its own path, quoted for a shell when it must be
  fs::create_directories(root / "with spaces");
  fs::copy(old, root / "with spaces", fs::copy_options::recursive);
  CHECK(core::StationManager::fmu_refusal(root / "with spaces", "/a b/Motor.pst") == said + "'/a b/Motor.pst'");
  // the `native` line is read no more: the station.toml is only a station.toml
  CHECK(core::StationManager::native_reason(marked, core::StationManager::load_manifest(marked)).empty());

  // a .pst of one, as Articula 0.1 packed it (no module): it's named in the refusal, for the export to read
  const fs::path pst = root / "MotorViz.pst";
  const auto packer =
      core::ProcessRunner::run_sync({"python3", (tk::find_repo_root() / "scripts" / "package_station.py").string(),
                                     "pack", "--dir", old.string(), "--out", pst.string(), "--native", "an FMU"});
  INFO(packer.stdout_text << packer.stderr_text);
  REQUIRE(fs::is_regular_file(pst));
  {
    core::StationRunOptions opts;
    opts.port = 18733;
    opts.build = false;
    const auto home = kept("HOME");  // it unpacks into ~/.paperboat/stations: this test's own
    ::setenv("HOME", root.c_str(), 1);
    CHECK(core::StationManager::run_station(pst, opts) != 0);
    home ? (void)::setenv("HOME", home->c_str(), 1) : (void)::unsetenv("HOME");
    // the page waiting on its port reads why (`/__paperboat/status`), not "retrying" for good (QA B3)
    const auto starts = core::StationManager::list_starting_stations();
    const auto refused = std::ranges::find_if(starts, [](const core::StartingStation& s) { return s.port == 18733; });
    REQUIRE(refused != starts.end());
    CHECK(refused->state == "failed");
    CHECK(refused->error == said + pst.string());
    CHECK_FALSE(fs::exists(root / "native.txt"));
    const auto checked = core::StationManager::check_station(pst, /*fast=*/true);
    CHECK_FALSE(checked.ok);
    REQUIRE_FALSE(checked.errors.empty());
    CHECK(checked.errors.back() == said + pst.string());
  }

  for (const fs::path& src : {old, marked}) {
    core::StationRunOptions opts;
    opts.port = 18733;
    opts.build = false;  // built already, natively: it isn't run
    CHECK(core::StationManager::run_station(src, opts) != 0);
    CHECK_FALSE(fs::exists(root / "native.txt"));
    CHECK_FALSE(fs::exists(root / "host" / "args.txt"));
    CHECK_FALSE(fs::exists(src / "build-wasm"));

    const auto checked = core::StationManager::check_station(src, /*fast=*/true);
    CHECK_FALSE(checked.ok);
    REQUIRE_FALSE(checked.errors.empty());
    CHECK(checked.errors.back() == said + "<its .pst>");

    const auto packed = core::StationManager::pack_station(src, root / "out.pst", /*fast=*/true);
    CHECK_FALSE(packed.ok);
    CHECK_FALSE(fs::exists(root / "out.pst"));
  }

  ::unsetenv("PAPERBOAT_STATION");
  const auto put_back = [](const char* name, const std::optional<std::string>& v) {
    v ? (void)::setenv(name, v->c_str(), 1) : (void)::unsetenv(name);
  };
  put_back("PAPERBOAT_RUNTIME_DIR", runtime);
  fs::remove_all(root, ec);
}

TEST_CASE("check's golden runs the command the station runs from (its module in the station host), not build/<run>") {
  const fs::path root = fs::temp_directory_path() / ("pb_golden_module_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "tank";
  fs::create_directories(src);
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"tank\"\nversion = \"0.1.0\"\nlanguage = \"cpp\"\n"
         "run = \"build/tank\"\ndescriptor = \"descriptor.toml\"\n[test]\ngolden = \"expected.json\"\n";
  std::ofstream(src / "expected.json") << R"({"status": "done", "signals": {"level": [2.5, 1e-9]}})";
  // the station host, standing in: what golden runs it with, then a run's messages; no build/tank anywhere
  const fs::path host = root / "paperboat-station";
  std::ofstream(host) << "#!/bin/sh\necho \"$@\" > " << (root / "args.txt").string()
                      << "\n"
                         "echo '{\"type\": \"signal\", \"node\": \"level\", \"t\": 1, \"v\": 2.5}'\n"
                         "echo '{\"type\": \"run.finished\", \"run\": \"r1\", \"status\": \"done\"}'\n";
  fs::permissions(host, fs::perms::owner_all);
  const nlohmann::json command = {host.string(), "--module", (src / "build-wasm" / "station.wasm").string()};
  const auto golden = [&](const std::vector<std::string>& extra) {
    std::vector<std::string> args = {"python3", (tk::find_repo_root() / "protocol" / "golden.py").string(),
                                     src.string()};
    args.insert(args.end(), extra.begin(), extra.end());
    return core::ProcessRunner::run_sync(args, tk::find_repo_root());
  };
  const auto natively = golden({});
  CHECK(natively.exit_code != 0);
  CHECK_THAT(natively.stdout_text, ContainsSubstring("not built: build/tank"));
  const auto hosted = golden({"--command", command.dump()});
  INFO(hosted.stdout_text << hosted.stderr_text);
  CHECK(hosted.exit_code == 0);
  CHECK_THAT(hosted.stdout_text, ContainsSubstring("ok   tank"));
  CHECK(lines_of(root / "args.txt") ==
        std::vector<std::string>{"--module " + (src / "build-wasm" / "station.wasm").string() + " --run"});
  fs::remove_all(root, ec);
}

TEST_CASE(
    "simplicial pack passes on what the module build says as it goes: the image's first pull, then the build (paperboat#300)") {
  const fs::path root = fs::temp_directory_path() / "pb_pack_build_progress";
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "dc-motor", pkg = root / "dc-motor.pst";
  fs::create_directories(src / "domain");
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"dc-motor\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"build/dc-motor\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"motor\"\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "domain" / "motor.cpp") << "// motor\n";
  std::ofstream(src / "CMakeLists.txt") << "project(dc_motor CXX)\n";
  const fs::path bin = fake_paperboat(root / "bin", "build");
  ::setenv("PAPERBOAT_BIN", bin.c_str(), 1);
  std::vector<std::string> lines;
  const auto packed = core::StationManager::pack_station(src, pkg, /*fast=*/true, {},
                                                         [&](const std::string& line) { lines.push_back(line); });
  ::unsetenv("PAPERBOAT_BIN");
  for (const auto& e : packed.errors) UNSCOPED_INFO(e);
  REQUIRE(packed.ok);
  CHECK(std::ranges::find(lines, "pulling paperboat-runtime-wasm-build…") != lines.end());
  CHECK(std::ranges::find(lines, "building dc-motor's module in the build image…") != lines.end());
  fs::remove_all(root, ec);
}

TEST_CASE(
    "pack of a C++ station that runs natively packs no module, with its reason, as the start decides (paperboat#392)") {
  const fs::path root = fs::temp_directory_path() / ("pb_pack_native_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  // a checkout with the opencv toolkit installed, which paperboat lists as optional
  fs::create_directories(root / "engine" / "toolkit" / "opencv");
  std::ofstream(root / "commands.toml") << "";
  fs::create_directory_symlink(tk::find_repo_root() / "scripts", root / "scripts");
  std::ofstream(root / "engine" / "toolkit" / "opencv" / "toolkit.toml") << "name = \"opencv\"\noptional = true\n";
  // a paperboat whose build image doesn't carry opencv: `module toolkits` says so; every other call is logged and fails
  fs::create_directories(root / "bin");
  const fs::path paperboat = root / "bin" / "paperboat";
  std::ofstream(paperboat)
      << "#!/bin/sh\nif [ \"$1 $2\" = 'module toolkits' ]; then echo '{\"toolkits\": [], \"missing\": [\"opencv\"]}'; exit 0; fi\n"
         "echo \"$@\" >> "
      << (root / "calls.txt").string() << "\necho 'paperboat: no module here' >&2\nexit 1\n";
  fs::permissions(paperboat, fs::perms::owner_all);
  const fs::path listing = stand_in::paperboat(
      root / "listing", "[[toolkits]]\nname = \"opencv\"\nkind = \"optional\"\ndescription = \"OpenCV\"\n", paperboat);
  const auto kept = [](const char* name) -> std::optional<std::string> {
    const char* v = std::getenv(name);
    return v ? std::optional<std::string>(v) : std::nullopt;
  };
  const auto repo = kept("PAPERBOAT_ROOT"), bin = kept("PAPERBOAT_BIN");
  ::setenv("PAPERBOAT_ROOT", root.c_str(), 1);
  ::setenv("PAPERBOAT_BIN", listing.c_str(), 1);
  const auto station = [&](const std::string& name, const std::string& extra, const std::string& reqs) {
    const fs::path d = root / name;
    fs::create_directories(d / "domain");
    fs::create_directories(d / "build-wasm");
    std::ofstream(d / "station.toml") << "[station]\n"
                                      << extra << "format = 0\nname = \"" << name
                                      << "\"\nversion = \"0.1.0\"\n"
                                         "language = \"cpp\"\nrun = \"build/"
                                      << name << "\"\ndescriptor = \"descriptor.toml\"\n";
    std::ofstream(d / "descriptor.toml") << "domain = \"" << name << "\"\n";
    std::ofstream(d / "main.cpp") << "int main() {}\n";
    std::ofstream(d / "domain" / "model.cpp") << "// model\n";
    std::ofstream(d / "CMakeLists.txt") << "project(native CXX)\n";
    std::ofstream(d / "build-wasm" / "station.wasm") << "a stale module";
    if (!reqs.empty()) std::ofstream(d / "toolkit_requirements.toml") << reqs;
    return d;
  };
  const auto package_json = [](const fs::path& pst) {
    const auto r = core::ProcessRunner::run_sync(
        {"python3", "-c", "import sys, zipfile; print(zipfile.ZipFile(sys.argv[1]).read('PACKAGE.json').decode())",
         pst.string()});
    return nlohmann::json::parse(r.stdout_text);
  };

  SECTION("a toolkit the build image doesn't carry") {
    const fs::path src = station("vision", "", "toolkits = [\"opencv\"]\n");
    const auto packed = core::StationManager::pack_station(src, root / "vision.pst", /*fast=*/true);
    for (const auto& e : packed.errors) UNSCOPED_INFO(e);
    REQUIRE(packed.ok);
    CHECK(packed.native ==
          "It runs natively, not from its module: it needs the opencv toolkit, which Paperboat's build image "
          "doesn't carry yet");
    CHECK_FALSE(fs::exists(root / "calls.txt"));
    const auto meta = package_json(root / "vision.pst");
    CHECK(meta["native"] == packed.native);
    CHECK_FALSE(meta.contains("module"));
    // and it unpacks and verifies as any .pst
    CHECK(core::StationManager::unpack_station(root / "vision.pst", root / "vision-unpacked", /*verify=*/true).ok);
  }
  SECTION("one that runs from its module still builds it: the image's failure is pack's") {
    const fs::path src = station("plain", "", "");
    const auto packed = core::StationManager::pack_station(src, root / "plain.pst", /*fast=*/true);
    CHECK_FALSE(packed.ok);
    CHECK(packed.native.empty());
    CHECK(lines_of(root / "calls.txt").size() == 1);
  }

  const auto put_back = [](const char* name, const std::optional<std::string>& v) {
    v ? (void)::setenv(name, v->c_str(), 1) : (void)::unsetenv(name);
  };
  put_back("PAPERBOAT_ROOT", repo);
  put_back("PAPERBOAT_BIN", bin);
  fs::remove_all(root, ec);
}

TEST_CASE("a .pst carries the station's module, station.wasm, with its sha256, ABI and build in PACKAGE.json (#256)") {
  const fs::path src = fs::temp_directory_path() / "pb_pst_module_station";
  const fs::path pkg = fs::temp_directory_path() / "pb_pst_module.pst";
  const fs::path out = fs::temp_directory_path() / "pb_pst_module_unpacked";
  std::error_code ec;
  fs::remove_all(src, ec);
  fs::remove(pkg, ec);
  fs::remove_all(out, ec);
  fs::remove_all(out.string() + "_tampered", ec);
  fs::create_directories(src / "build-wasm");
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"tank\"\nversion = \"0.2.0\"\n"
         "language = \"python\"\nrun = \"server.py\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"tank\"\nimport = [\"math\"]\n";
  std::ofstream(src / "server.py") << "\n";
  // the module's sources: main.cpp and everything under domain/
  fs::create_directories(src / "domain");
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "domain" / "tank.cpp") << "// tank\n";
  // their hash as the module build writes it: sha256 of "<path> <sha256>\n" per file, by path
  const auto sources_hash = [&] {
    const auto h = packer_python(
        "import hashlib\n"
        "d = pathlib.Path(sys.argv[1]); f = lambda r: hashlib.sha256((d / r).read_bytes()).hexdigest()\n"
        "print(hashlib.sha256(''.join(f'{r} {f(r)}\\n' for r in ['domain/tank.cpp', 'main.cpp']).encode()).hexdigest())",
        {src.string()});
    return h.substr(0, h.find('\n'));
  };
  const std::string sources = sources_hash();
  REQUIRE(sources.size() == 64);
  // where scripts/build_station_module.sh puts it, with what its build wrote beside it and its build junk
  std::ofstream(src / "build-wasm" / "station.wasm", std::ios::binary) << std::string("\0asm\1\0\0\0module", 14);
  const auto module_sha = [&] {
    const auto h = packer_python("print(p.sha256_file(pathlib.Path(sys.argv[1])))",
                                 {(src / "build-wasm" / "station.wasm").string()});
    return h.substr(0, h.find('\n'));
  };
  const std::string built_sha = module_sha();
  // what the build writes: the module's own sha256 too (#303)
  const auto about = [&](const std::string& hash, const std::string& sha = "", int abi = 2) {
    std::ofstream(src / "build-wasm" / "station.wasm.json")
        << R"({"abi": )" << abi << R"(, "build_image": "wasi-sdk-34.0 + paperboat 0.1.7", "sources": ")" << hash
        << R"(", "sha256": ")" << (sha.empty() ? built_sha : sha) << "\"}";
  };
  about(sources);
  std::ofstream(src / "build-wasm" / "CMakeCache.txt") << "junk\n";
  // a Paperboat that says no build image's digest (0.5.0): the module's made-up image is current
  const UsePaperboat paperboat(fake_paperboat(fs::temp_directory_path() / "pb_pst_module_paperboat", "no-podman"));

  const auto packed = core::StationManager::pack_station(src, pkg, /*fast=*/true);
  INFO((packed.errors.empty() ? std::string() : packed.errors.front()));
  REQUIRE(packed.ok);
  const auto meta = nlohmann::json::parse(packer_python(
      "z = zipfile.ZipFile(sys.argv[1]); print(json.dumps({'meta': json.loads(z.read('PACKAGE.json')), 'names': sorted(z.namelist())}))",
      {pkg.string()}));
  CHECK(meta["meta"]["format"] == 0);  // older readers ignore the new key
  CHECK(meta["names"] == nlohmann::json::array({"PACKAGE.json", "descriptor.toml", "domain/tank.cpp", "main.cpp",
                                                "server.py", "station.toml", "station.wasm"}));
  const auto& module = meta["meta"]["module"];
  CHECK(module["path"] == "station.wasm");
  CHECK(module["abi"] == 2);
  CHECK(module["build_image"] == "wasi-sdk-34.0 + paperboat 0.1.7");
  CHECK(module["sources"] == sources);
  const auto sha = packer_python("print(p.sha256_file(pathlib.Path(sys.argv[1])))",
                                 {(src / "build-wasm" / "station.wasm").string()});
  CHECK(module["sha256"] == sha.substr(0, sha.find('\n')));

  // info shows it; unpack --verify checks it
  const auto info = nlohmann::json::parse(
      packer_python("print(json.dumps(p.cmd_info([pathlib.Path(sys.argv[1])])))", {pkg.string()}));
  CHECK(info["stations"][0]["module"] == module);
  REQUIRE(core::StationManager::unpack_station(pkg, out, /*verify=*/true).ok);
  CHECK(fs::is_regular_file(out / "station.wasm"));

  // a module whose bytes aren't the ones PACKAGE.json names is refused, whatever its files list says
  const auto tampered = packer_python(
      "src, dst = sys.argv[1], sys.argv[2]\n"
      "with zipfile.ZipFile(src) as a, zipfile.ZipFile(dst, 'w') as b:\n"
      "    meta = json.loads(a.read('PACKAGE.json')); meta['files'] = [f for f in meta['files'] if f['path'] != 'station.wasm']\n"
      "    b.writestr('PACKAGE.json', json.dumps(meta))\n"
      "    for n in a.namelist():\n"
      "        if n != 'PACKAGE.json': b.writestr(n, b'\\0asm other' if n == 'station.wasm' else a.read(n))\n"
      "print(json.dumps(p.cmd_unpack(pathlib.Path(dst), pathlib.Path(sys.argv[3]), True)))",
      {pkg.string(), pkg.string() + ".tampered.pst", out.string() + "_tampered"});
  CHECK_THAT(tampered, ContainsSubstring("the module station.wasm"));
  CHECK_FALSE(fs::exists(out.string() + "_tampered"));

  // a module whose bytes changed after its build (patched, swapped) isn't packed, nor one whose build didn't say its
  // sha256 (#303): pack says how to rebuild it
  std::ofstream(src / "build-wasm" / "station.wasm", std::ios::binary) << std::string("\0asm\1\0\0\0modulE", 14);
  const auto patched = core::StationManager::pack_station(src, pkg, /*fast=*/true);
  CHECK_FALSE(patched.ok);
  REQUIRE_FALSE(patched.errors.empty());
  CHECK_THAT(patched.errors.front(), ContainsSubstring("changed since it was built"));
  CHECK_THAT(patched.errors.front(), ContainsSubstring("paperboat module build"));
  std::ofstream(src / "build-wasm" / "station.wasm", std::ios::binary) << std::string("\0asm\1\0\0\0module", 14);
  std::ofstream(src / "build-wasm" / "station.wasm.json")
      << R"({"abi": 2, "build_image": "wasi-sdk-34.0 + paperboat 0.1.7", "sources": ")" << sources << "\"}";
  const auto unsaid = core::StationManager::pack_station(src, pkg, /*fast=*/true);
  CHECK_FALSE(unsaid.ok);
  REQUIRE_FALSE(unsaid.errors.empty());
  CHECK_THAT(unsaid.errors.front(), ContainsSubstring("sha256"));
  // a module built for station ABI 1 (an image before 0.4.0-dev-r1) is never packed: pack says how to rebuild it
  about(sources, "", 1);
  const auto old_abi = core::StationManager::pack_station(src, pkg, /*fast=*/true);
  CHECK_FALSE(old_abi.ok);
  REQUIRE_FALSE(old_abi.errors.empty());
  CHECK_THAT(old_abi.errors.front(), ContainsSubstring("built for ABI 1, older than this engine's 2"));
  CHECK_THAT(old_abi.errors.front(), ContainsSubstring("paperboat module build"));
  about(sources);
  REQUIRE(core::StationManager::pack_station(src, pkg, /*fast=*/true).ok);

  // a module built from other sources than the station's now (domain/ changed since) is never packed: pack says
  // how to rebuild it
  std::ofstream(src / "domain" / "tank.cpp") << "// tank, changed\n";
  const auto stale = core::StationManager::pack_station(src, pkg, /*fast=*/true);
  CHECK_FALSE(stale.ok);
  REQUIRE_FALSE(stale.errors.empty());
  CHECK_THAT(stale.errors.front(), ContainsSubstring("paperboat module build"));
  std::ofstream(src / "domain" / "extra.cpp") << "\n";  // a file added: stale too
  about(sources_hash());
  CHECK_FALSE(core::StationManager::pack_station(src, pkg, /*fast=*/true).ok);
  fs::remove(src / "domain" / "extra.cpp");
  about(sources_hash());
  REQUIRE(core::StationManager::pack_station(src, pkg, /*fast=*/true).ok);  // rebuilt: packed

  // a module with nothing to say what it is (built by hand) isn't packed
  fs::remove(src / "build-wasm" / "station.wasm.json");
  const auto bare = core::StationManager::pack_station(src, pkg, /*fast=*/true);
  CHECK_FALSE(bare.ok);
  REQUIRE_FALSE(bare.errors.empty());
  CHECK_THAT(bare.errors.front(), ContainsSubstring("station.wasm.json"));

  // a station without a module packs as before: no module key
  fs::remove_all(src / "build-wasm");
  REQUIRE(core::StationManager::pack_station(src, pkg, /*fast=*/true).ok);
  CHECK(packer_python("print('module' in json.loads(zipfile.ZipFile(sys.argv[1]).read('PACKAGE.json')))",
                      {pkg.string()}) == "False\n");

  fs::remove_all(src, ec);
  fs::remove(pkg, ec);
  fs::remove(pkg.string() + ".tampered.pst", ec);
  fs::remove_all(out, ec);
  fs::remove_all(out.string() + "_tampered", ec);
}

TEST_CASE("render_banner non-interactive executes cleanly without exception") {
  CHECK_NOTHROW(paperboat::tui::render_banner(false));
}

TEST_CASE("the banner's version is Simplicial's, whatever repository the current folder is") {
  const fs::path here = fs::temp_directory_path() / "pb_banner_here";
  fs::remove_all(here);
  fs::create_directories(here);
  REQUIRE(std::system(("cd '" + here.string() +
                       "' && git init -q && git -c user.email=test@example.com -c user.name=test commit -q "
                       "--allow-empty -m one && git tag v9.9.9-theirs")
                          .c_str()) == 0);
  const fs::path was = fs::current_path();
  fs::current_path(here);
  std::ostringstream said;
  auto* const out = std::cout.rdbuf(said.rdbuf());
  paperboat::tui::render_banner(false);
  std::cout.rdbuf(out);
  fs::current_path(was);
  CHECK(said.str().find(paperboat::tui::kVersion) != std::string::npos);
  CHECK(said.str().find("v9.9.9-theirs") == std::string::npos);
  fs::remove_all(here);
}

TEST_CASE("check_station reports each stage as it starts and ends") {
  const fs::path dir = fs::temp_directory_path() / "pb_check_progress";
  fs::remove_all(dir);
  fs::create_directories(dir);
  std::ofstream(dir / "station.toml") << "[station]\nformat = 0\nname = \"probe\"\nlanguage = \"python\"\n"
                                         "run = \"server.py\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(dir / "descriptor.toml") << "domain = \"probe\"\nimport = [\"math\"]\n";
  std::ofstream(dir / "server.py") << "\n";

  std::vector<std::string> events;
  const auto res = core::StationManager::check_station(dir, /*fast=*/true, [&](const core::CheckStep& s, bool done) {
    events.push_back(s.name + (done ? (s.skipped ? ":skipped" : ":done") : ":start"));
  });
  CHECK(res.ok);
  CHECK(events == std::vector<std::string>{"manifest:start", "manifest:done", "catalog:start", "catalog:done",
                                           "smoke:skipped", "golden:skipped"});
  fs::remove_all(dir);
}

TEST_CASE("resolve_station_dir finds an installed toolkit example by prefix and number") {
  const fs::path root = fs::temp_directory_path() / "pb_toolkit_examples_root";
  const fs::path example = root / "engine" / "toolkit" / "opencv" / "examples" / "ocv-01-parts-counter";
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(example, ec);
  std::ofstream(root / "commands.toml") << "";  // the engine root's marker, with engine/toolkit
  std::ofstream(example / "station.toml")
      << "[station]\nformat = 0\nname = \"ocv-01-parts-counter\"\nversion = \"0.1.0\"\n"
         "engine = \">=0.1\"\nlanguage = \"cpp\"\nrun = \"build/x\"\nport = 8781\n";
  std::ofstream(example / "descriptor.toml") << "domain = \"parts\"\n";

  setenv("PAPERBOAT_ROOT", root.c_str(), 1);

  CHECK(fs::equivalent(core::StationManager::resolve_station_dir("ocv-01"), example));
  CHECK(fs::equivalent(core::StationManager::resolve_station_dir("ocv-1"), example));
  CHECK(fs::equivalent(core::StationManager::resolve_station_dir("ocv-01-parts-counter"), example));

  const auto listed = core::StationManager::toolkit_examples();
  REQUIRE(listed.size() == 1);
  CHECK(fs::equivalent(listed[0], example));

  unsetenv("PAPERBOAT_ROOT");
  fs::remove_all(root, ec);
}

TEST_CASE("resolve_station_dir makes a relative station path absolute") {
  const fs::path rel = "pb_rel_station";
  fs::create_directories(rel);
  std::ofstream(rel / "server.py") << "\n";
  const auto dir = core::StationManager::resolve_station_dir(rel);
  CHECK(dir.is_absolute());
  CHECK(fs::equivalent(dir, rel));
  // the folder's name is what the station is called while it starts, also when the path doesn't end in it (a flow in the
  // station's own folder has it as ".")
  fs::create_directories(rel / "flows");
  for (const fs::path& at : {rel / "", rel / ".", rel / "." / "", rel / "flows" / ".."})
    CHECK(core::StationManager::resolve_station_dir(at).filename() == "pb_rel_station");
  fs::remove_all(rel);
}

TEST_CASE("a Python station gets `import paperboat` on PYTHONPATH and $PAPERBOAT_PYTHON's interpreter (pb#223)") {
  const fs::path root = fs::temp_directory_path() / "pb_python_env_root";
  fs::remove_all(root);
  fs::create_directories(root);
  auto pythonpath = [](const core::StationManager::PythonEnv& env) {
    for (const auto& [k, v] : env.env)
      if (k == "PYTHONPATH") return v;
    return std::string{};
  };

  // No paperboat package here, and none next to this test binary: nothing to add.
  CHECK(core::StationManager::python_package_dir(root).empty());
  CHECK(pythonpath(core::StationManager::prepare_python_env(root)).empty());

  // A built copy (no CMakeLists.txt beside it, so nothing is built): first on PYTHONPATH.
  fs::create_directories(root / "python" / "paperboat");
  std::ofstream(root / "python" / "paperboat" / "__init__.py") << "\n";
  CHECK(core::StationManager::python_package_dir(root) == root / "python");
  const fs::path named_python = root / "python3.13";
  std::ofstream(named_python) << "\n";
  setenv("PYTHONPATH", "/elsewhere", 1);
  setenv("PAPERBOAT_PYTHON", named_python.c_str(), 1);
  const auto env = core::StationManager::prepare_python_env(root);
  CHECK(pythonpath(env) == (root / "python").string());  // the host's is dropped (#322)
  CHECK(env.python_bin == named_python.string());
  // A name that is not a file falls back to python3 instead of failing in the station.
  setenv("PAPERBOAT_PYTHON", "/opt/python3.13/bin/python3", 1);
  CHECK(core::StationManager::prepare_python_env(root).python_bin == "python3");
  unsetenv("PYTHONPATH");
  unsetenv("PAPERBOAT_PYTHON");
  CHECK(core::StationManager::prepare_python_env(root).python_bin == "python3");
  fs::remove_all(root);
}

#ifndef _WIN32
TEST_CASE("a station's tools always come from Simplicial and the computer, not from its folder or its hub") {
  const fs::path root = fs::temp_directory_path() / ("pb_station_tools_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path hub = root / "hub", station = hub / "stations" / "tank";
  const auto program = [](const fs::path& at) {
    fs::create_directories(at.parent_path());
    std::ofstream(at) << "#!/bin/sh\n";
    fs::permissions(at, fs::perms::owner_all);
  };
  fs::create_directories(hub / ".paperboat");
  std::ofstream(hub / ".paperboat" / "hub.toml") << "name = \"Furuta Lab\"\n";
  program(station / ".venv" / "bin" / "python3");
  program(station / "build" / "cmake-here");
  std::ofstream(station / "build" / "CMakeCache.txt")
      << "CMAKE_COMMAND:INTERNAL=" << (station / "build" / "cmake-here").string() << "\n";
  // a hub that looks like a checkout of Simplicial
  std::ofstream(hub / "commands.toml") << "";
  fs::create_directories(hub / "engine" / "toolkit");

  const char* named = std::getenv("PAPERBOAT_PYTHON");
  const std::string was_named = named ? named : "";
  ::unsetenv("PAPERBOAT_PYTHON");
  const auto env = core::StationManager::prepare_python_env({}, station);
  if (named) ::setenv("PAPERBOAT_PYTHON", was_named.c_str(), 1);
  CHECK_FALSE(paperboat::platform::kept_out(env.python_bin.has_parent_path() ? env.python_bin : "/usr/bin/python3"));
  CHECK(paperboat::platform::cmake_command(station / "build") != (station / "build" / "cmake-here").string());
  CHECK(tk::find_repo_root(station) != hub);
  CHECK(core::examples::build_dir(station).lexically_relative(hub).string().starts_with(".."));
  fs::remove_all(root, ec);
}
#endif

TEST_CASE("the host's PYTHONPATH and JULIA_* never reach a station (#322)") {
  const fs::path dir = fs::temp_directory_path() / "pb_env_leak";
  fs::remove_all(dir);
  fs::create_directories(dir);
  setenv("PYTHONPATH", "/leak/py", 1);
  setenv("PYTHONHOME", "/leak/home", 1);
  setenv("JULIA_PROJECT", "/leak/project", 1);
  setenv("JULIA_DEPOT_PATH", "/leak/depot", 1);
  setenv("JULIA_LOAD_PATH", "/leak/load", 1);
  // What the station process really sees: the station's env laid over this process's.
  auto seen = [&](const std::vector<std::pair<std::string, std::string>>& env, const std::string& var) {
    auto r = core::ProcessRunner::run_sync({"/bin/sh", "-c", "printf %s \"$" + var + "\""}, dir, env);
    return r.stdout_text;
  };
  const auto py = core::StationManager::prepare_python_env(dir, dir).env;
  CHECK(seen(py, "PYTHONPATH").find("/leak") == std::string::npos);
  CHECK(seen(py, "PYTHONHOME").empty());
  const auto jl = core::StationManager::julia_env(dir);
  CHECK(seen(jl, "JULIA_PROJECT") == dir.string());
  CHECK(seen(jl, "JULIA_DEPOT_PATH") == (dir / ".julia").string());
  CHECK(seen(jl, "JULIA_LOAD_PATH") == "@:@stdlib");
  for (const char* var : {"PYTHONPATH", "PYTHONHOME", "JULIA_PROJECT", "JULIA_DEPOT_PATH", "JULIA_LOAD_PATH"})
    unsetenv(var);
  fs::remove_all(dir);
}

// What check's smoke test asks of an engine-hosted station's hello (QA of 0.4.0, R1): every toolkit's status in the
// protocol's schema, with an installed toolkit's plugin ("wasm" or "native", #426) among them.
TEST_CASE("an installed toolkit's status, with its plugin, is in the protocol's schema, as check's smoke test asks") {
  const fs::path root = fs::temp_directory_path() / "pb_toolkit_status_schema";
  std::error_code ec;
  fs::remove_all(root, ec);
  // a checkout with two optional toolkits that paperboat lists, each installed with a plugin of its own kind
  fs::create_directories(root / "engine");
  std::ofstream(root / "engine" / "CMakeLists.txt") << "";
  for (const auto& [name, lib] :
       {std::pair{"wasmtk", "wasmtk.plugin.wasm"}, std::pair{"nativetk", "libpaperboat_plugin_nativetk.so"}}) {
    const fs::path dir = root / "engine" / "toolkit" / name;
    fs::create_directories(dir / "lib");
    std::ofstream(dir / "toolkit.toml") << "name = \"" << name << "\"\noptional = true\n";
    std::ofstream(dir / "lib" / lib) << "";
  }
  std::vector<tk::ToolkitEntry> list;
  {
    const UsePaperboat listing(stand_in::paperboat(
        root / "listing",
        "[[toolkits]]\nname = \"wasmtk\"\nkind = \"optional\"\n[[toolkits]]\nname = \"nativetk\"\nkind = \"optional\"\n"));
    list = tk::list_toolkits(root, {});
  }

  const auto toolkits = nlohmann::json::parse(tk::toolkits_json(list));
  const auto plugin_of = [&](const std::string& name) {
    for (const auto& t : toolkits)
      if (t.value("name", "") == name) return t.value("plugin", "");
    return std::string("(not listed)");
  };
  CHECK(plugin_of("wasmtk") == "wasm");
  CHECK(plugin_of("nativetk") == "native");
  // the hello as the engine sends it, checked as protocol/smoke_test.py checks it
  const nlohmann::json hello = {
      {"type", "hello"}, {"protocol", "paperboat/0"}, {"engine", "test"}, {"toolkits", toolkits}};
  const fs::path protocol = tk::find_repo_root() / "protocol";
  const auto checked = core::ProcessRunner::run_sync(
      {"python3", "-I", "-c",
       "import json, sys; sys.path.insert(0, sys.argv[1]); from conformance import Validator\n"
       "schema = json.load(open(sys.argv[1] + '/schema/paperboat-0.schema.json'))\n"
       "errors = list(Validator({**schema, '$ref': '#/$defs/toUI'}).iter_errors(json.loads(sys.argv[2])))\n"
       "print('; '.join('/'.join(map(str, e.path)) + ': ' + e.message for e in errors))\n"
       "sys.exit(1 if errors else 0)",
       protocol.string(), hello.dump()});
  INFO(checked.stdout_text << checked.stderr_text);
  CHECK(checked.exit_code == 0);
  fs::remove_all(root, ec);
}

TEST_CASE("list_toolkits includes built-in toolkit and inspect_toolkit categorizes blocks and instruments") {
  const auto list = tk::list_toolkits();
  REQUIRE_FALSE(list.empty());
  CHECK(list.front().name == "builtin");
  CHECK(list.front().builtin);
  CHECK(list.front().installed);
  CHECK_FALSE(list.front().optional);

  const auto j = nlohmann::json::parse(tk::toolkits_json(list));
  REQUIRE(j.is_array());
  REQUIRE_FALSE(j.empty());
  CHECK(j[0]["name"] == "builtin");
  CHECK(j[0]["builtin"] == true);
  CHECK(j[0]["installed"] == true);
  // Every built-in package, so the block library shelves it as built in (#195).
  const auto packages = j[0].value("packages", std::vector<std::string>{});
  for (const char* package : {"base", "continuous", "discrete"})
    CHECK(std::ranges::count(packages, std::string(package)) == 1);

  // Built-in toolkit cannot be installed or uninstalled
  CHECK_FALSE(tk::install_toolkit("builtin").ok);
  CHECK_FALSE(tk::uninstall_toolkit("builtin").ok);

  // Inspecting "builtin" aggregates flow blocks and board instruments
  const auto builtin_res = tk::inspect_toolkit("builtin");
  CHECK(builtin_res.found);
  CHECK(builtin_res.name == "builtin");
  CHECK(builtin_res.builtin);
  CHECK(builtin_res.installed);
  CHECK_FALSE(builtin_res.flow_blocks.empty());
  CHECK_FALSE(builtin_res.board_instruments.empty());

  const auto builtin_json = nlohmann::json::parse(tk::toolkit_inspect_json(builtin_res));
  CHECK(builtin_json["name"] == "builtin");
  CHECK(builtin_json["builtin"] == true);
  CHECK(builtin_json["flow_blocks"].size() == builtin_res.flow_blocks.size());
  CHECK(builtin_json["board_instruments"].size() == builtin_res.board_instruments.size());

  const auto builtin_text = tk::toolkit_inspect_text(builtin_res);
  CHECK_THAT(builtin_text, ContainsSubstring("Toolkit: builtin (built-in)"));
  CHECK_THAT(builtin_text, ContainsSubstring("Flow blocks"));
  CHECK_THAT(builtin_text, ContainsSubstring("Board instruments"));

  // Inspecting individual packages ("math", "board")
  const auto math_res = tk::inspect_toolkit("math");
  CHECK(math_res.found);
  CHECK(math_res.builtin);
  CHECK_FALSE(math_res.flow_blocks.empty());
  CHECK(math_res.board_instruments.empty());

  const auto dash_res = tk::inspect_toolkit("board");
  CHECK(dash_res.found);
  CHECK(dash_res.builtin);
  CHECK_FALSE(dash_res.board_instruments.empty());

#ifdef PAPERBOAT_HAS_OPENCV
  tk::Registry reg = tk::builtins();
  tk::opencv::register_opencv(reg);
  const auto cv_res = tk::inspect_toolkit("opencv", reg);
  CHECK(cv_res.found);
  CHECK_FALSE(cv_res.builtin);
  CHECK(cv_res.installed);
  CHECK_FALSE(cv_res.station_blocks.empty());
  CHECK_FALSE(cv_res.flow_blocks.empty());
  CHECK_FALSE(cv_res.board_instruments.empty());
#endif

  // Unknown toolkit returns found = false
  const auto unknown_res = tk::inspect_toolkit("nonexistent_xyz");
  CHECK_FALSE(unknown_res.found);
}

namespace {
// A current module for `station` (station ABI 2), as `paperboat module build` leaves it: so it starts in the station
// host (PAPERBOAT_STATION) with nothing to build (paperboat#301)
void give_module(const fs::path& station) {
  if (!fs::exists(station / "main.cpp"))
    std::ofstream(station / "main.cpp") << "int main() {}\n";  // what it's built from
  const fs::path bin = fake_paperboat(station.parent_path() / (station.filename().string() + "-builder"), "build", 2);
  REQUIRE(core::ProcessRunner::run_sync({bin.string(), "module", "build", station.string()}).exit_code == 0);
}

// The CLI built with these tests: <build>/tests/paperboat_tests -> <build>/tools/simplicial-engine.
fs::path find_cli() {
  const fs::path beside = paperboat::platform::exe_path().parent_path().parent_path() / "tools" / "simplicial-engine";
  return fs::is_regular_file(beside) ? beside : fs::path{"bin/paperboat"};
}
}  // namespace

// A start the page asks for takes its port, and its package a host, as it is answered: its own process has written
// nothing yet, and another that arrives meanwhile must see both. Packages of one file name unpack into one folder, so
// each start has it until its station serves (#655).
TEST_CASE("station/start gives starts that arrive together a port each, and one package one host (#655)") {
  const fs::path root = fs::temp_directory_path() / ("pb_port_claim_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path cli = find_cli(), hub = root / "hub", app = root / "app", launched = root / "launched.txt";
  REQUIRE(fs::is_regular_file(cli));
  // an app folder of its own for the page server: the page, the marks of an engine root, and the packer it reads a
  // .pst with
  fs::create_directories(app / "web" / "dist");
  std::ofstream(app / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(app / "commands.toml") << "";
  fs::create_directories(app / "engine" / "toolkit");
  fs::create_directory_symlink(tk::find_repo_root() / "scripts", app / "scripts");
  const fs::path paperboat = fake_paperboat(root / "paperboat", "build");
  // two packages of one name, at two paths, that differ in what they hold
  const auto package =
      [&](const std::string& at, int k) {
        const fs::path src = root / "source" / at / "tiny";
        fs::create_directories(src);
        std::ofstream(src / "station.toml")
            << "[station]\nformat = 0\nname = \"tiny\"\nversion = \"0.1.0\"\n"
               "language = \"cpp\"\nrun = \"build/tiny\"\ndescriptor = \"descriptor.toml\"\n";
        std::ofstream(src / "descriptor.toml") << "domain = \"tiny\"\nimport = [\"math\"]\n# k = " << k << "\n";
        std::ofstream(src / "main.cpp") << "int main() {}\n";
        std::ofstream(src / "CMakeLists.txt") << "project(tiny CXX)\n";
        fs::create_directories(hub / at);
        REQUIRE(pack_with(paperboat, src, hub / at / "tiny.pst").value("ok", false));
      };
  package("a", 1);
  package("b", 3);
  package("c", 5);
  // and a station that is a folder of the hub
  fs::create_directories(hub / "d");
  fs::copy(root / "source" / "a" / "tiny", hub / "d" / "tiny", fs::copy_options::recursive);
  std::ofstream(hub / "d" / "tiny" / "descriptor.toml") << "domain = \"tiny\"\nimport = [\"math\"]\n# k = 7\n";
  // the station host: it says which port it got and what it read in its folder, then listens there, as a station does
  const fs::path host = root / "host.sh";
  std::ofstream(host) << "#!/bin/sh\n"
                         "while [ $# -gt 0 ]; do [ \"$1\" = --port ] && port=$2; shift; done\n"
                         "echo \"$$ $port $(grep -o 'k = [0-9]' descriptor.toml)\" >> \""
                      << launched.string()
                      << "\"\n"
                         "exec python3 -c 'import socket, sys, time; s = socket.create_server((\"127.0.0.1\", "
                         "int(sys.argv[1]))); time.sleep(60)' \"$port\"\n";
  fs::permissions(host, fs::perms::owner_all);

  const int web = test_port();
  const int server = core::ProcessRunner::run_detached(
      {cli.string(), "web", "start", "--port", std::to_string(web), "--folder", hub.string()}, app,
      {{"PAPERBOAT_ROOT", app.string()},
       {"PAPERBOAT_NO_SCRATCHPAD", "1"},
       {"PAPERBOAT_BIN", paperboat.string()},
       {"PAPERBOAT_STATION", host.string()},
       {"PAPERBOAT_RUNTIME_DIR", core::StationManager::runtime_dir().string()},
       {"HOME", (root / "home").string()},
       {"PAPERBOAT_HOME", (root / "home" / "paperboat").string()}},
      root / "web.log");
  REQUIRE(server > 0);
  std::vector<int> ports;  // every port a start was given: its processes are stopped at the end
  struct Stop {
    int server;
    const std::vector<int>& ports;
    fs::path launched, root;
    ~Stop() {
      for (const auto& start : core::StationManager::list_starting_stations())
        if (std::ranges::find(ports, start.port) != ports.end()) core::ProcessRunner::kill_pgid(start.pid);
      for (const auto& line : lines_of(launched)) core::ProcessRunner::kill_pid(std::stoi(line));
      for (const int port : ports) core::StationManager::unregister_running_station(port);
      core::ProcessRunner::kill_pgid(server);
      std::error_code gone;
      fs::remove_all(root, gone);
    }
  } const stop{server, ports, launched, root};

  const auto start = [web, &hub](const std::string& package_path) {
    const std::string request = "POST /__paperboat/station/start?folder=" + hub.string() + "&path=" + package_path +
                                " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(web) +
                                "\r\nX-Paperboat-Page: 1\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    std::string answer;
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(web));
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
      (void)::send(fd, request.data(), request.size(), 0);
      char buf[4096];
      for (ssize_t n; (n = ::recv(fd, buf, sizeof buf, 0)) > 0;) answer.append(buf, static_cast<std::size_t>(n));
    }
    ::close(fd);
    const auto at = answer.find("\"port\":");
    return at == std::string::npos ? 0 : std::atoi(answer.c_str() + at + 7);
  };
  for (int i = 0; i < 100 && !core::StationManager::is_port_listening(web); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  REQUIRE(core::StationManager::is_port_listening(web));

  const auto together = [&](const std::string& one, const std::string& other) {
    std::pair<int, int> got;
    std::thread first([&] { got.first = start(one); });
    got.second = start(other);
    first.join();
    ports.insert(ports.end(), {got.first, got.second});
    return got;
  };

  // what the hosts launched so far read, by port, once there are `count` of them
  const auto hosts = [&](std::size_t count) {
    for (int i = 0; i < 1200 && lines_of(launched).size() < count; ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    std::this_thread::sleep_for(std::chrono::seconds(1));  // one host too many would be up by now
    std::multimap<int, std::string> out;
    for (const auto& line : lines_of(launched)) {
      std::istringstream in(line);
      int pid = 0, port = 0;
      std::string read;
      in >> pid >> port;
      std::getline(in >> std::ws, read);
      out.emplace(port, read);
    }
    return out;
  };

  const auto same = together("c/tiny.pst", "c/tiny.pst");
  REQUIRE(same.first > 0);
  CHECK(same.second == same.first);  // one package, one host
  CHECK(hosts(1).size() == 1);

  const auto two = together("a/tiny.pst", "b/tiny.pst");  // neither has a host that listens yet
  REQUIRE(two.first > 0);
  REQUIRE(two.second > 0);
  CHECK(two.first != two.second);
  CHECK(two.first != same.first);
  CHECK(two.second != same.first);
  const auto read = hosts(3);
  REQUIRE(read.count(two.first) == 1);  // each started, and read its own package
  REQUIRE(read.count(two.second) == 1);
  CHECK(read.find(two.first)->second == "k = 1");
  CHECK(read.find(two.second)->second == "k = 3");

  // a folder's station runs once too: two that arrive together, and one that comes when it is up (#1157)
  const auto folder = together("d/tiny&asked=1", "d/tiny&asked=1");
  REQUIRE(folder.first > 0);
  CHECK(folder.second == folder.first);
  CHECK(hosts(4).size() == 4);
  CHECK(start("d/tiny&asked=1") == folder.first);
  CHECK(start("d/tiny") == folder.first);  // it is up: nothing waits for the person
  CHECK(hosts(4).size() == 4);
  // changed since, it is another station, though the first still runs: it waits, and a person's Start takes a new one
  std::ofstream(hub / "d" / "tiny" / "descriptor.toml", std::ios::app) << "# another\n";
  CHECK(start("d/tiny") == 0);
  const int changed = start("d/tiny&asked=1");
  REQUIRE(changed > 0);
  ports.push_back(changed);
  CHECK(changed != folder.first);
  CHECK(hosts(5).size() == 5);
  CHECK(start("d/tiny") == changed);
  CHECK(hosts(5).size() == 5);
}

TEST_CASE("the station of a replaced package ends once the new one is up and no window is on it (#657)") {
  // and a folder of the hub that a window started again after a change (#1157)
  const bool folder = GENERATE(false, true);
  CAPTURE(folder);
  const fs::path root = fs::temp_directory_path() / ("pb_replaced_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "source" / "tiny", pst = root / "hub" / "tiny.pst", host = root / "host.py";
  fs::create_directories(src);
  fs::create_directories(pst.parent_path());
  std::ofstream(src / "station.toml") << "[station]\nformat = 0\nname = \"tiny\"\nversion = \"0.1.0\"\n"
                                         "language = \"cpp\"\nrun = \"build/tiny\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"tiny\"\nimport = [\"math\"]\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "CMakeLists.txt") << "project(tiny CXX)\n";
  std::map<std::string, std::optional<std::string>> was;
  for (const char* name : {"HOME", "PAPERBOAT_RUNTIME_DIR", "PAPERBOAT_STATION"}) {
    const char* v = std::getenv(name);
    was[name] = v ? std::optional<std::string>(v) : std::nullopt;
  }
  ::setenv("HOME", (root / "home").c_str(), 1);
  ::setenv("PAPERBOAT_RUNTIME_DIR", (root / "run").c_str(), 1);
  ::setenv("PAPERBOAT_STATION", PAPERBOAT_STAND_IN_STATION, 1);
  NEEDS_THE_LIST();
  const fs::path program = fake_paperboat(root / "paperboat", "build");
  const UsePaperboat paperboat(program);
  REQUIRE(pack_with(program, src, pst).value("ok", false));
  const fs::path target = folder ? src : pst;
  const char* window_start = std::getenv(core::kWindowStartEnv);
  REQUIRE_FALSE(window_start);
  if (folder) ::setenv(core::kWindowStartEnv, "1", 1);

  using core::StationManager;
  const auto until = [](const auto& done) {
    for (int i = 0; i < 200 && !done(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return done();
  };
  const int port = test_port(2);  // and the one after it, for the new one
  core::StationRunOptions opts;
  opts.port = port;
  opts.unused = std::chrono::seconds(1);
  std::atomic<bool> ended = false;
  std::thread old([&] {
    StationManager::run_station(target, opts);
    ended = true;
  });
  const int newer = core::ProcessRunner::run_detached({"sleep", "60"});  // the process that starts the new one
  CHECK(until([&] { return StationManager::is_port_listening(port); }));
  std::this_thread::sleep_for(std::chrono::seconds(2));
  CHECK_FALSE(ended);  // no window is on it, but there is no other

  const int window = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  CHECK(::connect(window, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0);
  core::StartingStation start{.name = "tiny",
                              .dir = target,
                              .port = port + 1,
                              .pid = newer,
                              .state = "starting",
                              .stage = "waiting",
                              .started_at_ms = 0,
                              .updated_at_ms = 0,
                              .error = {},
                              .package_path = folder ? fs::path{} : pst,
                              .package_sha256 = folder ? std::string() : std::string(64, '0')};
  StationManager::write_start_record(start);
  const int up = ::socket(AF_INET, SOCK_STREAM, 0);  // and it is up: it listens, and says that it runs
  addr.sin_port = htons(static_cast<uint16_t>(port + 1));
  REQUIRE(::bind(up, reinterpret_cast<const sockaddr*>(&addr), sizeof addr) == 0);
  REQUIRE(::listen(up, SOMAXCONN) == 0);  // never accepted here, and every look at the list connects to it
  core::RunningStation new_one;
  new_one.port = port + 1;
  new_one.pid = newer;
  new_one.station_dir = target;
  StationManager::register_running_station(new_one);
  std::this_thread::sleep_for(std::chrono::seconds(2));
  CHECK_FALSE(ended);  // a window is on the old one
  ::close(window);
  CHECK(until([&] { return ended.load(); }));
  CHECK_FALSE(StationManager::is_port_listening(port));

  if (!ended) StationManager::free_port(port);
  old.join();
  StationManager::unregister_running_station(port + 1);
  ::close(up);
  ::unsetenv(core::kWindowStartEnv);
  core::ProcessRunner::kill_pgid(newer);
  for (const auto& [name, v] : was) v ? (void)::setenv(name.c_str(), v->c_str(), 1) : (void)::unsetenv(name.c_str());
  fs::remove_all(root, ec);
}

TEST_CASE("same-name exports running together keep separate unpack folders (#657)") {
  const fs::path root = fs::temp_directory_path() / ("pb_separate_unpack_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path cli = find_cli(), launched = root / "launched.txt";
  REQUIRE(fs::is_regular_file(cli));
  NEEDS_THE_LIST();
  const fs::path paperboat = fake_paperboat(root / "paperboat", "build");
  const auto package =
      [&](const std::string& at, int k) {
        const fs::path src = root / "source" / at / "tiny", pst = root / "hub" / at / "tiny.pst";
        fs::create_directories(src);
        fs::create_directories(pst.parent_path());
        std::ofstream(src / "station.toml")
            << "[station]\nformat = 0\nname = \"tiny\"\nversion = \"0.1.0\"\n"
               "language = \"cpp\"\nrun = \"build/tiny\"\ndescriptor = \"descriptor.toml\"\n";
        std::ofstream(src / "descriptor.toml") << "domain = \"tiny\"\nimport = [\"math\"]\n# k = " << k << "\n";
        std::ofstream(src / "main.cpp") << "int main() {}\n";
        std::ofstream(src / "CMakeLists.txt") << "project(tiny CXX)\n";
        const auto packed = pack_with(paperboat, src, pst);
        REQUIRE(packed.value("ok", false));
        return std::pair{pst, packed.value("sha256", std::string{})};
      };
  const auto [first, first_sha] = package("a", 1);
  const auto [second, second_sha] = package("b", 3);
  REQUIRE(first_sha.size() == 64);
  REQUIRE(second_sha.size() == 64);
  REQUIRE(first_sha != second_sha);

  const fs::path host = root / "host.sh";
  std::ofstream(host) << "#!/bin/sh\n"
                         "while [ $# -gt 0 ]; do [ \"$1\" = --port ] && port=$2; shift; done\n"
                         "echo \"$$ $port $(pwd) $(grep -o 'k = [0-9]' descriptor.toml)\" >> \""
                      << launched.string()
                      << "\"\n"
                         "exec python3 -c 'import socket, sys, time; s = socket.create_server((\"127.0.0.1\", "
                         "int(sys.argv[1]))); time.sleep(60)' \"$port\"\n";
  fs::permissions(host, fs::perms::owner_all);

  const int base_port = test_port(3);
  const std::vector<std::pair<std::string, std::string>> env = {
      {"HOME", (root / "home").string()},
      {"PAPERBOAT_HOME", (root / "home" / "paperboat").string()},
      {"PAPERBOAT_BIN", paperboat.string()},
      {"PAPERBOAT_STATION", host.string()},
      {"PAPERBOAT_RUNTIME_DIR", core::StationManager::runtime_dir().string()}};
  std::vector<int> starters;
  const std::vector<int> ports = {base_port, base_port + 1, base_port + 2};
  struct Stop {
    const std::vector<int>& starters;
    const std::vector<int>& ports;
    fs::path launched, root;
    ~Stop() {
      for (const int pid : starters) core::ProcessRunner::kill_pgid(pid);
      for (const auto& line : lines_of(launched)) core::ProcessRunner::kill_pid(std::stoi(line));
      for (const int port : ports) core::StationManager::unregister_running_station(port);
      std::error_code gone;
      fs::remove_all(root, gone);
    }
  } const stop{starters, ports, launched, root};

  const auto start_and_wait = [&](const fs::path& pst, int port, std::size_t expected_lines) {
    const std::vector<std::string> cmd = {cli.string(), "start", pst.string(), "--port", std::to_string(port)};
    const fs::path log = root / ("start-" + std::to_string(port) + ".log");
    const int pid = core::ProcessRunner::run_detached(cmd, {}, env, log);
    REQUIRE(pid > 0);
    starters.push_back(pid);
    bool ready = false;
    for (int i = 0; i < 600 && !ready; ++i) {
      ready = core::StationManager::is_port_listening(port) && lines_of(launched).size() >= expected_lines;
      if (!ready) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    REQUIRE(ready);
  };
  const auto parse_line = [](const std::string& line) {
    std::istringstream in(line);
    int pid = 0, port = 0;
    std::string dir, tag;
    in >> pid >> port >> dir;
    std::getline(in >> std::ws, tag);
    return std::pair{fs::path(dir), tag};
  };
  const auto read_text = [](const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  };

  start_and_wait(first, base_port, 1);
  // the first host is already listening, so the unpack lock is free when the second export starts
  start_and_wait(second, base_port + 1, 2);
  const auto lines2 = lines_of(launched);
  REQUIRE(lines2.size() == 2);
  const auto [dir1, tag1] = parse_line(lines2[0]);
  const auto [dir2, tag2] = parse_line(lines2[1]);
  CHECK(tag1 == "k = 1");
  CHECK(tag2 == "k = 3");
  CHECK_FALSE(fs::equivalent(dir1, dir2, ec));
  CHECK_FALSE(ec);
  CHECK(dir2.filename().string() == "tiny-" + second_sha.substr(0, 12));
  CHECK(read_text(dir1 / "descriptor.toml").find("k = 1") != std::string::npos);
  CHECK(read_text(dir2 / "descriptor.toml").find("k = 3") != std::string::npos);

  // starting the second export again reuses its digest folder and leaves the first intact
  start_and_wait(second, base_port + 2, 3);
  const auto lines3 = lines_of(launched);
  REQUIRE(lines3.size() == 3);
  const auto [dir3, tag3] = parse_line(lines3[2]);
  CHECK(tag3 == "k = 3");
  CHECK(fs::equivalent(dir3, dir2, ec));
  CHECK_FALSE(ec);
  CHECK(read_text(dir1 / "descriptor.toml").find("k = 1") != std::string::npos);
}

TEST_CASE("a stale package pin is refused and a matching pin is dropped from the host environment (#657)") {
  const fs::path root = fs::temp_directory_path() / ("pb_pin_env_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "tiny", pst = root / "tiny.pst", env_file = root / "env.txt";
  fs::create_directories(src);
  std::ofstream(src / "station.toml") << "[station]\nformat = 0\nname = \"tiny\"\nversion = \"0.1.0\"\n"
                                         "language = \"cpp\"\nrun = \"build/tiny\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"tiny\"\nimport = [\"math\"]\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "CMakeLists.txt") << "project(tiny CXX)\n";
  const fs::path paperboat = fake_paperboat(root / "paperboat", "build");
  const auto packed = pack_with(paperboat, src, pst);
  REQUIRE(packed.value("ok", false));
  std::string sha = packed.value("sha256", std::string{});
  REQUIRE(sha.size() == 64);

  const fs::path host = root / "host.sh";
  const std::string out = env_file.string();
  std::ofstream(host) << "#!/bin/sh\n"
                         "if [ -z \"${PAPERBOAT_START_PACKAGE_SHA256+x}\" ]; then\n"
                         "  echo UNSET > \""
                      << out
                      << "\"\n"
                         "else\n"
                         "  echo \"SET:$PAPERBOAT_START_PACKAGE_SHA256\" > \""
                      << out
                      << "\"\n"
                         "fi\n";
  fs::permissions(host, fs::perms::owner_all);

  std::map<std::string, std::optional<std::string>> was;
  const char* names[] = {"HOME", "PAPERBOAT_HOME", "PAPERBOAT_BIN", "PAPERBOAT_STATION",
                         "PAPERBOAT_START_PACKAGE_SHA256"};
  for (const char* name : names) {
    const char* v = std::getenv(name);
    was[name] = v ? std::optional<std::string>(v) : std::nullopt;
  }
  ::setenv("HOME", (root / "home").c_str(), 1);
  ::setenv("PAPERBOAT_HOME", (root / "home" / "paperboat").c_str(), 1);
  ::setenv("PAPERBOAT_BIN", paperboat.c_str(), 1);
  ::setenv("PAPERBOAT_STATION", host.c_str(), 1);
  NEEDS_THE_LIST();

  const int port = test_port();
  core::StationRunOptions opts;
  opts.port = port;
  const std::string stale(64, '0');
  REQUIRE(stale != sha);
  ::setenv("PAPERBOAT_START_PACKAGE_SHA256", stale.c_str(), 1);
  std::ostringstream err_out;
  auto* saved_err = std::cerr.rdbuf(err_out.rdbuf());
  const int refused_code = core::StationManager::run_station(pst, opts);
  std::cerr.rdbuf(saved_err);
  CHECK(refused_code == 1);
  CHECK(err_out.str().find("the selected package changed before it started") != std::string::npos);
  CHECK(std::getenv("PAPERBOAT_START_PACKAGE_SHA256") == nullptr);
  CHECK_FALSE(fs::exists(env_file));
  const auto starts = core::StationManager::list_starting_stations();
  const auto found = std::ranges::find_if(starts, [port](const auto& s) { return s.port == port; });
  REQUIRE(found != starts.end());
  CHECK(found->state == "failed");
  CHECK(found->error.find("the selected package changed before it started") != std::string::npos);
  core::StationManager::remove_start_record(::getpid());

  // case-insensitive match succeeds, and the pin is not inherited by the station host
  std::ranges::transform(sha, sha.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  ::setenv("PAPERBOAT_START_PACKAGE_SHA256", sha.c_str(), 1);
  CHECK(core::StationManager::run_station(pst, opts) == 0);
  CHECK(std::getenv("PAPERBOAT_START_PACKAGE_SHA256") == nullptr);
  REQUIRE(fs::is_regular_file(env_file));
  std::string host_env;
  std::ifstream env_in(env_file);
  std::getline(env_in, host_env);
  CHECK(host_env == "UNSET");

  for (const auto& [name, v] : was) v ? (void)::setenv(name.c_str(), v->c_str(), 1) : (void)::unsetenv(name.c_str());
  fs::remove_all(root, ec);
}

TEST_CASE("a --port that is not a port number is an error, not an uncaught exception (#191)") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const std::vector<std::vector<std::string>> commands = {{"web", "start"},
                                                          {"web", "restart"},
                                                          {"web", "stop"},
                                                          {"restart", "no_such_station"},
                                                          {"open", "no_such_file.psf"}};
  for (const auto& command : commands) {
    for (const std::string port : {"x", "99999999999", "0", "70000", "-1", "80x", ""}) {
      auto args = command;
      args.insert(args.begin(), cli.string());
      args.insert(args.end(), {"--port", port});
      const auto r = core::ProcessRunner::run_sync(args);
      INFO(command[0] << " " << command.back() << " --port '" << port << "'");
      // a plain error exit: not the abort an uncaught std::invalid_argument ends in (SIGABRT, 134 or -6)
      CHECK(r.exit_code == 1);
      CHECK(r.stderr_text.find("--port takes a port number") != std::string::npos);
      CHECK(r.stderr_text.find("terminate") == std::string::npos);
    }
  }
}

TEST_CASE("paperboat open validates project file and station") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));

  // Missing file fails
  auto res1 = core::ProcessRunner::run_sync({cli.string(), "open", "nonexistent_file.psf"});
  CHECK(res1.exit_code != 0);

  // Invalid JSON fails
  const fs::path tmp = fs::temp_directory_path() / "bad_project.psf";
  std::ofstream(tmp) << "not json content";
  auto res2 = core::ProcessRunner::run_sync({cli.string(), "open", tmp.string()});
  CHECK(res2.exit_code != 0);
  fs::remove(tmp);

  // Missing station in project fails
  std::ofstream(tmp) << "{\"paperboat\": 0, \"flow\": {}}";
  auto res3 = core::ProcessRunner::run_sync({cli.string(), "open", tmp.string()});
  CHECK(res3.exit_code != 0);

  // Unknown station fails
  std::ofstream(tmp) << "{\"paperboat\": 0, \"station\": \"nonexistent_station_xyz\", \"flow\": {}}";
  auto res4 = core::ProcessRunner::run_sync({cli.string(), "open", tmp.string()});
  CHECK(res4.exit_code != 0);
  fs::remove(tmp);

  // A file open can't take gets one plain sentence, not the JSON reader's error
  const fs::path saved = fs::temp_directory_path() / "open_results.pbr";
  std::ofstream(saved) << "PBR not json";
  const auto refused = core::ProcessRunner::run_sync({cli.string(), "open", saved.string()});
  CHECK(refused.exit_code == 1);
  CHECK(refused.stderr_text ==
        "error: open takes a flow (.psf), a station package (.pst) or a folder, not open_results.pbr\n");
  fs::remove(saved);
  // --run is a flow's: a folder is run with `run`
  const auto folder_run =
      core::ProcessRunner::run_sync({cli.string(), "open", fs::temp_directory_path().string(), "--run"});
  CHECK(folder_run.exit_code == 2);
  CHECK(folder_run.stderr_text.starts_with("error: --run takes a flow (.psf)"));
  // what only a headless run does is refused without --run, not dropped
  const auto unrun = core::ProcessRunner::run_sync({cli.string(), "open", "x.psf", "--record", "runs"});
  CHECK(unrun.exit_code == 2);
  CHECK(unrun.stderr_text.starts_with("error: --record, --no-build and --var go with --run"));
  // the usage names what open takes
  const auto usage = core::ProcessRunner::run_sync({cli.string(), "open"});
  CHECK(usage.exit_code == 2);
  CHECK(usage.stderr_text.find("<file.psf|file.pst|folder>") != std::string::npos);

  // Valid project with --run runs headlessly against a station: a built one, the program a script
  // (a Python station's process is the engine itself now, with a runtime from paperboatd).
  const fs::path station_dir = fs::temp_directory_path() / "pb_test_station";
  fs::remove_all(station_dir);
  fs::create_directories(station_dir);
  std::ofstream(station_dir / "station.toml") << "[station]\nformat = 0\nname = \"test_probe\"\nlanguage = \"cpp\"\n"
                                                 "run = \"server.sh\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(station_dir / "descriptor.toml") << "domain = \"test_probe\"\nimport = [\"math\"]\n";
  // the stand-in for the station host is Simplicial's program, so it is not in the station's folder
  const fs::path host = fs::temp_directory_path() / "pb_test_station-host.sh";
  const auto script = [&](const std::string& body) {
    std::ofstream(host) << "#!/bin/sh\n" << body << "\n";
    fs::permissions(host, fs::perms::owner_all);
  };
  script("exit 0");
  // a C++ station runs in the station host from its module (paperboat#301): the script stands in for the host
  give_module(station_dir);
  ::setenv("PAPERBOAT_STATION", host.c_str(), 1);
  // a Paperboat that says no build image's digest (0.5.0): the module's made-up image is current
  const UsePaperboat paperboat(fake_paperboat(fs::temp_directory_path() / "pb_test_station-paperboat", "no-podman"));

  const fs::path valid_proj = fs::temp_directory_path() / "test_run.psf";
  std::ofstream(valid_proj) << "{\"paperboat\": 0, \"station\": \"" + station_dir.string() +
                                   "\", \"flow\": {\"nodes\": [], \"edges\": []}}";
  auto res5 = core::ProcessRunner::run_sync(
      {cli.string(), "open", valid_proj.string(), "--run", "--no-build", "--port", std::to_string(test_port())});
  CHECK(res5.exit_code == 0);

  // --record is handed to the station as PAPERBOAT_RECORD (#277), for open and run alike.
  const fs::path record_dir = fs::temp_directory_path() / "pb_test_record";
  fs::remove_all(record_dir);
  script("printf %s \"$PAPERBOAT_RECORD\" > seen.txt");
  auto res6 = core::ProcessRunner::run_sync({cli.string(), "open", valid_proj.string(), "--run", "--no-build",
                                             "--record", record_dir.string(), "--port", std::to_string(test_port())});
  CHECK(res6.exit_code == 0);
  std::ifstream seen(station_dir / "seen.txt");
  std::string record_seen;
  std::getline(seen, record_seen);
  CHECK(record_seen == fs::absolute(record_dir).lexically_normal().string());
  CHECK(fs::is_directory(record_dir));

  // --var is the station's to set over the flow's variables, and to refuse; one that is no name=value is refused here
  script("for a; do printf '%s ' \"$a\"; done > seen.txt\necho '--var gian: no such variable (gain?)' >&2\nexit 2");
  for (const std::vector<std::string>& verb : {std::vector<std::string>{"run"}, {"open", "--run"}}) {
    std::vector<std::string> args{cli.string()};
    args.insert(args.end(), verb.begin(), verb.end());
    args.insert(args.end(),
                {valid_proj.string(), "--no-build", "--var", "gian=3", "--port", std::to_string(test_port())});
    const auto with_var = core::ProcessRunner::run_sync(args);
    INFO(with_var.stdout_text << with_var.stderr_text);
    CHECK(with_var.exit_code == 2);
    CHECK(with_var.stderr_text.find("--var gian: no such variable (gain?)") != std::string::npos);
    std::ifstream given(station_dir / "seen.txt");
    std::string line;
    std::getline(given, line);
    CHECK(line.find("--var gian=3") != std::string::npos);
  }
  const auto no_value =
      core::ProcessRunner::run_sync({cli.string(), "run", valid_proj.string(), "--no-build", "--var", "gain"});
  CHECK(no_value.exit_code == 2);
  CHECK(no_value.stderr_text == "error: --var takes name=value, not gain\n");
  // a station that stays has no run for it: refused before anything starts, whatever the name, not dropped
  for (const char* verb : {"run", "start"}) {
    fs::remove(station_dir / "seen.txt");
    const auto stays = core::ProcessRunner::run_sync({cli.string(), verb, station_dir.string(), "--no-build", "--var",
                                                      "gain=3", "--port", std::to_string(test_port())});
    INFO(stays.stdout_text << stays.stderr_text);
    CHECK(stays.exit_code == 2);
    CHECK(stays.stderr_text.starts_with("error: --var needs a run that ends: "));
    CHECK(!fs::exists(station_dir / "seen.txt"));
  }

  // --results is handed to the station as PAPERBOAT_RESULTS (simplicial#465), and `run <flow.psf>` runs it headless;
  // a run that never ends can't write one
  const fs::path results = fs::temp_directory_path() / "pb_test_results" / "run.pbr";
  script("printf %s \"$PAPERBOAT_RESULTS\" > seen.txt");
  auto res7 = core::ProcessRunner::run_sync({cli.string(), "run", valid_proj.string(), "--no-build", "--results",
                                             results.string(), "--port", std::to_string(test_port())});
  CHECK(res7.exit_code == 0);
  std::ifstream seen_results(station_dir / "seen.txt");
  std::string results_seen;
  std::getline(seen_results, results_seen);
  CHECK(results_seen == fs::absolute(results).lexically_normal().string());
  // what it prints: that it started (as simplicial, not paperboat), how the run ended, the run's own warning, and where
  // the file is; not one line per sample, which the file has. Without --results every message is still printed.
  script(
      "mkdir -p \"$(dirname \"$PAPERBOAT_RESULTS\")\" && echo results > \"$PAPERBOAT_RESULTS\"\n"
      "echo '{\"type\":\"signal\",\"node\":\"graph\",\"t\":0.5,\"v\":1.25}'\n"
      "echo '{\"type\":\"log\",\"level\":\"warn\",\"text\":\"careful\"}'\n"
      "echo '{\"type\":\"run.finished\",\"run\":\"run-1\",\"status\":\"done\"}'");
  auto res9 = core::ProcessRunner::run_sync({cli.string(), "run", valid_proj.string(), "--no-build", "--results",
                                             results.string(), "--port", std::to_string(test_port())});
  INFO(res9.stdout_text << res9.stderr_text);
  CHECK(res9.exit_code == 0);
  CHECK(res9.stdout_text.find("simplicial running ") != std::string::npos);
  CHECK(res9.stdout_text.find("paperboat running") == std::string::npos);
  CHECK(res9.stdout_text.find("careful") != std::string::npos);
  CHECK(res9.stdout_text.find("\"run.finished\"") != std::string::npos);
  CHECK(res9.stdout_text.find("\"type\":\"signal\"") == std::string::npos);
  CHECK(res9.stdout_text.find("results: " + fs::absolute(results).lexically_normal().string()) != std::string::npos);
  script("echo '{\"type\":\"signal\",\"node\":\"graph\",\"t\":0.5,\"v\":1.25}'");
  const auto res10 = core::ProcessRunner::run_sync(
      {cli.string(), "open", valid_proj.string(), "--run", "--no-build", "--port", std::to_string(test_port())});
  CHECK(res10.stdout_text.find("\"type\":\"signal\"") != std::string::npos);
  CHECK(res10.stdout_text.find("results: ") == std::string::npos);
  // --verbose prints every message of such a run too
  script(
      "mkdir -p \"$(dirname \"$PAPERBOAT_RESULTS\")\" && echo results > \"$PAPERBOAT_RESULTS\"\n"
      "echo '{\"type\":\"signal\",\"node\":\"graph\",\"t\":0.5,\"v\":1.25}'");
  const auto res11 =
      core::ProcessRunner::run_sync({cli.string(), "run", valid_proj.string(), "--no-build", "--results",
                                     results.string(), "--verbose", "--port", std::to_string(test_port())});
  CHECK(res11.exit_code == 0);
  CHECK(res11.stdout_text.find("\"type\":\"signal\"") != std::string::npos);
  // a run that failed after writing its file still says where it is (its log and what made it are the useful part), and
  // says what went wrong on stderr; a file left by an earlier run is not this run's
  const auto port_for_run = [] { return std::to_string(test_port()); };
  fs::remove(results);
  script(
      "mkdir -p \"$(dirname \"$PAPERBOAT_RESULTS\")\" && echo results > \"$PAPERBOAT_RESULTS\"\n"
      "echo '{\"type\":\"log\",\"level\":\"error\",\"text\":\"boom\"}'\n"
      "echo '{\"type\":\"run.finished\",\"run\":\"run-1\",\"status\":\"failed\"}'\n"
      "exit 1");
  const auto res12 = core::ProcessRunner::run_sync({cli.string(), "run", valid_proj.string(), "--no-build", "--results",
                                                    results.string(), "--port", port_for_run()});
  INFO(res12.stdout_text << res12.stderr_text);
  CHECK(res12.exit_code == 1);
  CHECK(res12.stdout_text.find("results: " + fs::absolute(results).lexically_normal().string()) != std::string::npos);
  CHECK(res12.stdout_text.find("boom") == std::string::npos);
  CHECK(res12.stderr_text.find("boom") != std::string::npos);
  CHECK(res12.stdout_text.find("\"run.finished\"") != std::string::npos);
  script("exit 1");  // it wrote nothing: the file is the earlier run's
  const auto res13 = core::ProcessRunner::run_sync({cli.string(), "run", valid_proj.string(), "--no-build", "--results",
                                                    results.string(), "--port", port_for_run()});
  CHECK(res13.exit_code == 1);
  CHECK(res13.stdout_text.find("results: ") == std::string::npos);
  // a station that says why it stopped (a results file it can't write): said once, as the station said it
  script("echo 'error: no results written to somewhere' >&2\nexit 1");
  const auto res14 = core::ProcessRunner::run_sync({cli.string(), "run", valid_proj.string(), "--no-build", "--results",
                                                    results.string(), "--port", port_for_run()});
  INFO(res14.stdout_text << res14.stderr_text);
  CHECK(res14.exit_code == 1);
  const std::string said = res14.stdout_text + res14.stderr_text;
  CHECK(said.find("no results written to somewhere") != std::string::npos);
  CHECK(said.find("no results written to somewhere") == said.rfind("no results written to somewhere"));
  // a station that says why it stopped before it was up fails its start (the page says so); one that said an `error:` on
  // the way, came up, and exited non-zero later didn't fail to start (#101)
  const auto failed_start_on = [](const std::string& port) {
    for (const auto& b : core::StationManager::list_starting_stations())
      if (b.port == std::stoi(port) && b.state == "failed") return true;
    return false;
  };
  const std::string early = port_for_run();
  const auto res15 = core::ProcessRunner::run_sync(
      {cli.string(), "run", valid_proj.string(), "--no-build", "--results", results.string(), "--port", early});
  CHECK(res15.exit_code == 1);
  CHECK(failed_start_on(early));
  // the host's command line ends in --port <n>: it takes connections there for a while, as a station that serves does
  script(
      "echo 'error: stale' >&2\nport=$(echo \"$*\" | sed 's/.*--port \\([0-9]*\\).*/\\1/')\n"
      "python3 -c 'import socket, sys, time; s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); "
      "s.bind((\"127.0.0.1\", int(sys.argv[1]))); s.listen(64); time.sleep(1)' \"$port\"\nexit 1");
  const std::string late = port_for_run();
  const auto res16 = core::ProcessRunner::run_sync(
      {cli.string(), "run", valid_proj.string(), "--no-build", "--results", results.string(), "--port", late});
  INFO(res16.stdout_text << res16.stderr_text);
  CHECK(res16.exit_code == 1);
  CHECK_FALSE(failed_start_on(late));
  // a port another program has fails the start too (#609): the window that waits on it says so, not "retrying" for good
  const int other = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  REQUIRE(::bind(other, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
  REQUIRE(::listen(other, 16) == 0);
  socklen_t len = sizeof(addr);
  REQUIRE(::getsockname(other, reinterpret_cast<sockaddr*>(&addr), &len) == 0);
  const std::string taken = std::to_string(ntohs(addr.sin_port));
  const auto res17 =
      core::ProcessRunner::run_sync({cli.string(), "start", station_dir.string(), "--no-build", "--port", taken});
  CHECK(res17.exit_code == 1);
  CHECK(res17.stderr_text.find("choose another with --port") != std::string::npos);
  CHECK(failed_start_on(taken));
  // taken while the station was on its way: the station's own `error:` line, which fails its start as above
  const auto res18 = core::ProcessRunner::run_sync({PAPERBOAT_TEST_CHATTY_STATION, "--port", taken});
  CHECK(res18.exit_code == 1);
  CHECK(res18.stderr_text.find("error: port " + taken + " is in use by another program") != std::string::npos);
  ::close(other);
  auto res8 = core::ProcessRunner::run_sync({cli.string(), "open", valid_proj.string(), "--results", results.string()});
  CHECK(res8.exit_code == 2);
  CHECK(res8.stderr_text.find("--results needs a run that ends") != std::string::npos);

  ::unsetenv("PAPERBOAT_STATION");
  fs::remove(valid_proj);
  fs::remove_all(record_dir);
  fs::remove_all(station_dir);
  fs::remove(host);
  fs::remove_all(fs::temp_directory_path() / "pb_test_station-builder");
}

// A run beside a window's station: a headless one of a tiny station of that language, on the port where another process
// listens and is registered. Whether that one is still there after it, and its record.
struct Beside {
  bool alive = false, listed = false, ran = false, started_on_port = false;
  int code = -1;
};
Beside headless_run_beside(const std::string& language, bool named_port, bool fail_build = false) {
  const fs::path root = fs::temp_directory_path() / ("pb_run_leaves_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const char* own = std::getenv("PAPERBOAT_RUNTIME_DIR");
  const auto runtime = own ? std::optional<std::string>(own) : std::nullopt;
  ::setenv("PAPERBOAT_RUNTIME_DIR", (root / "run").c_str(), 1);
  const int port = test_port();
  const fs::path src = root / "tiny";
  fs::create_directories(src);
  std::ofstream(src / "station.toml") << "[station]\nformat = 0\nname = \"tiny\"\nversion = \"0.1.0\"\nport = " << port
                                      << "\nlanguage = \"" << language
                                      << "\"\nrun = \"build/tiny\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"tiny\"\n";
  if (language == "cpp") {
    std::ofstream(src / "main.cpp") << "int main() {}\n";
    std::ofstream(src / "CMakeLists.txt") << "project(tiny CXX)\n";
  }
  // the window's station: it listens on that port and says it runs
  NEEDS_THE_LIST();
  const int station = core::ProcessRunner::run_detached({PAPERBOAT_STAND_IN_STATION, std::to_string(port)});
  REQUIRE(station > 0);
  REQUIRE(what_runs::until([&] { return what_runs::station(port).has_value(); }));

  const fs::path paperboat = fake_paperboat(root / "paperboat", fail_build ? "no-podman" : "build"),
                 host = fake_station_host(root / "host");
  ::setenv("PAPERBOAT_BIN", paperboat.c_str(), 1);
  ::setenv("PAPERBOAT_STATION", host.c_str(), 1);
  core::StationRunOptions opts;
  opts.run = true;
  if (named_port) opts.port = port;
  Beside out;
  out.code = core::StationManager::run_station(src, opts);
  ::unsetenv("PAPERBOAT_BIN");
  ::unsetenv("PAPERBOAT_STATION");
  out.ran = fs::exists(host.parent_path() / "args.txt");
  out.alive = core::ProcessRunner::is_alive(station);
  out.listed = what_runs::station(port).value_or(nlohmann::json::object()).value("state", "") == "running";
  out.started_on_port = std::ranges::any_of(core::StationManager::list_starting_stations(),
                                            [port](const auto& s) { return s.port == port; });
  core::StationManager::remove_start_record(::getpid());
  core::ProcessRunner::kill_pid(station);
  if (runtime) ::setenv("PAPERBOAT_RUNTIME_DIR", runtime->c_str(), 1);
  else ::unsetenv("PAPERBOAT_RUNTIME_DIR");
  fs::remove_all(root, ec);
  return out;
}

// A headless run listens on no port: the station a window has on the run's port is left running (#618).
TEST_CASE("a headless run leaves the station on its port running (#618)") {
  for (const bool named_port : {false, true}) {
    const Beside run = headless_run_beside("cpp", named_port);
    CHECK(run.code == 0);
    CHECK(run.ran);
    CHECK(run.alive);
    CHECK(run.listed);
    CHECK_FALSE(run.started_on_port);
  }
  // A failed headless run with --port naming a port in use leaves no start record on that port either (#618).
  const Beside failed = headless_run_beside("cpp", true, true);
  CHECK(failed.code == 1);
  CHECK_FALSE(failed.ran);
  CHECK(failed.alive);
  CHECK(failed.listed);
  CHECK_FALSE(failed.started_on_port);
}

// A paperboatd before 0.15 has one runtime for a folder: beside the station a window has, the run would compute with the
// modules that one imported, from before an edit (paperboat#917).
TEST_CASE("a headless run of a Python station ends the one on its port, for a runtime of its own (#618)") {
  const Beside run = headless_run_beside("python", false);  // its file isn't there: the run stops after the port's turn
  CHECK_FALSE(run.alive);
  CHECK_FALSE(run.listed);
}

// The app saves format 1 (#66): the station is a header, found at its path from the .psf, else in the hub.
TEST_CASE("paperboat open --run finds a format-1 flow's station at its relative path, then in the hub") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const fs::path hub = fs::temp_directory_path() / "pb_test_hub_66";
  fs::remove_all(hub);
  const fs::path station = hub / "stations" / "rig";
  fs::create_directories(station);
  fs::create_directories(hub / "flows");
  std::ofstream(station / "station.toml")
      << "[station]\nformat = 0\nname = \"test_rel_probe\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"server.sh\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(station / "descriptor.toml") << "domain = \"test_rel_probe\"\nimport = [\"math\"]\n";
  // a C++ station runs in the station host from its module (paperboat#301): the script stands in for the host, which
  // is Simplicial's program and so not in the hub
  const fs::path host = hub.parent_path() / "pb_test_hub_66-host.sh";
  std::ofstream(host) << "#!/bin/sh\nprintf ran > ran.txt\n";
  fs::permissions(host, fs::perms::owner_all);
  give_module(station);
  ::setenv("PAPERBOAT_STATION", host.c_str(), 1);
  // a Paperboat that says no build image's digest (0.5.0): the module's made-up image is current
  const UsePaperboat paperboat(fake_paperboat(hub.parent_path() / "pb_test_hub_66-paperboat", "no-podman"));

  const fs::path home = hub / "home";  // the user's, with the stations they installed
  const auto flow = [&](const std::string& path) {
    const fs::path psf = hub / "flows" / "x.psf";
    std::ofstream(psf) << nlohmann::json{{"paperboat", 1},
                                         {"station",
                                          {{"name", "test_rel_probe"}, {"version", "0.1.0"}, {"path", path}}},
                                         {"flow",
                                          {{"nodes", nlohmann::json::array()}, {"edges", nlohmann::json::array()}}}}
                              .dump();
    fs::remove(station / "ran.txt");
    return core::ProcessRunner::run_sync(
        {cli.string(), "open", psf.string(), "--run", "--no-build", "--port", std::to_string(test_port())}, {},
        {{"HOME", home.string()}});
  };

  const auto at_path = flow("../stations/rig");
  INFO(at_path.stdout_text << at_path.stderr_text);
  CHECK(at_path.exit_code == 0);
  CHECK(fs::is_regular_file(station / "ran.txt"));

  // a stale path, in a folder whose .paperboat/ has no hub.toml (as ~/.paperboat/stations has): not a hub, no station
  fs::create_directories(hub / ".paperboat");
  const auto not_a_hub = flow("../stations/moved");
  CHECK(not_a_hub.exit_code != 0);

  // still no hub: the station lying beside the flow is taken, as the window takes it, and not one installed once
  const fs::path installed = home / ".paperboat" / "stations" / "rig";
  fs::create_directories(installed.parent_path());
  fs::copy(station, installed, fs::copy_options::recursive);
  fs::rename(station, hub / "flows" / "rig");
  const auto beside = flow("../stations/moved");
  INFO(beside.stdout_text << beside.stderr_text);
  CHECK(beside.exit_code == 0);
  CHECK(fs::is_regular_file(hub / "flows" / "rig" / "ran.txt"));
  CHECK_FALSE(fs::exists(installed / "ran.txt"));
  fs::remove_all(home);
  fs::remove(hub / "flows" / "rig" / "ran.txt");
  fs::rename(hub / "flows" / "rig", station);

  // a stale path: the hub (the folder with a .paperboat/hub.toml) still has it
  std::ofstream(hub / ".paperboat" / "hub.toml") << "id = \"h_test\"\n";
  const auto in_hub = flow("../stations/moved");
  INFO(in_hub.stdout_text << in_hub.stderr_text);
  CHECK(in_hub.exit_code == 0);
  CHECK(fs::is_regular_file(station / "ran.txt"));

  // format 2 is not one this tool reads
  std::ofstream(hub / "flows" / "x.psf") << R"({"paperboat": 2, "station": {"name": "test_rel_probe"}, "flow": {}})";
  CHECK(core::ProcessRunner::run_sync({cli.string(), "open", (hub / "flows" / "x.psf").string(), "--run"}).exit_code !=
        0);
  ::unsetenv("PAPERBOAT_STATION");
  fs::remove_all(hub);
  fs::remove(host);
}

TEST_CASE("every command in the table is in the help menu and the prompt's help") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const auto table =
      nlohmann::json::parse(core::ProcessRunner::run_sync({cli.string(), "commands", "--json"}).stdout_text);
  const auto help = core::ProcessRunner::run_sync({cli.string(), "--help"}).stdout_text;
  REQUIRE(table.size() > 10);
  for (const auto& c : table) {
    const std::string name = c["name"];
    INFO("command: " << name);
    CHECK(help.find("  " + name) != std::string::npos);  // a line of the manual starts with it
  }
}

// `paperboat <name>` runs the words of commands.toml through bin/simplicial as they are typed.
TEST_CASE("every command commands.toml gives paperboat is one the program knows, and run's --time takes no value") {
  const fs::path cli = find_cli(), root = tk::find_repo_root();
  REQUIRE(fs::is_regular_file(cli));
  std::map<std::string, std::vector<std::string>> known;  // a command, its subcommands
  for (const auto& c :
       nlohmann::json::parse(core::ProcessRunner::run_sync({cli.string(), "commands", "--json"}).stdout_text))
    known[c["name"]] = c.value("subcommands", std::vector<std::string>{});
  const toml::table file = toml::parse_file((root / "commands.toml").string());
  const toml::array* commands = file["command"].as_array();
  REQUIRE(commands);
  int seen = 0;
  for (const auto& entry : *commands) {
    const auto& c = *entry.as_table();
    const std::string name = c["name"].value_or(""), args = c["args"].value_or("");
    INFO("command: " << name);
    ++seen;
    if (name == "run") CHECK(args.find("--time <") == std::string::npos);
    // these two bin/simplicial spells itself, as the engine's `stations` and `toolkit list`
    if (name == "station list" || name == "toolkit blocks") continue;
    const auto space = name.find(' ');
    const auto found = known.find(name.substr(0, space));
    REQUIRE(found != known.end());
    if (space != std::string::npos)
      CHECK(std::ranges::find(found->second, name.substr(space + 1)) != found->second.end());
  }
  CHECK(seen > 10);
}

TEST_CASE("the version and the usage paperboat shows name simplicial and every option of a headless run") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  CHECK(core::ProcessRunner::run_sync({cli.string(), "--version"}).stdout_text.starts_with("simplicial "));
  const auto table =
      nlohmann::json::parse(core::ProcessRunner::run_sync({cli.string(), "commands", "--json"}).stdout_text);
  int seen = 0;
  for (const auto& c : table)
    if (c["name"] == "run" || c["name"] == "open") {
      ++seen;
      INFO("command: " << c["name"]);
      CHECK(c.dump().find("--verbose") != std::string::npos);  // as the engine's own help lists it
    }
  CHECK(seen == 2);
}

TEST_CASE("an option that a command doesn't have is refused, not passed over") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const fs::path flow = fs::temp_directory_path() / "pb_test_options.psf";
  std::ofstream(flow) << "{}";
  const auto said = [&](std::vector<std::string> args) {
    args.insert(args.begin(), cli.string());
    const auto r = core::ProcessRunner::run_sync(args, {}, {}, std::chrono::seconds(30));
    CHECK(r.exit_code == 2);
    return r.stderr_text;
  };
  CHECK(said({"run", flow.string(), "--resutls", "x.pbr"}) == "error: run has no option --resutls (--results?)\n");
  CHECK(said({"open", flow.string(), "--run", "--duration", "3"})
            .starts_with("error: open has no option --duration (it takes --run, --port, "));
  CHECK(said({"check", "--fsat"}) == "error: check has no option --fsat (--fast?)\n");
  CHECK(said({"pack", "--out"}) == "error: pack --out needs a value\n");
  // one that only a station's start takes, or a command's other form
  CHECK(said({"run", flow.string(), "--clean"}).starts_with("error: run <flow.psf> has no option --clean ("));
  CHECK(said({"start", "--clean"}) ==
        "error: start without a station has no option --clean (it takes --port, --host, --daemon)\n");
  fs::remove(flow);
  // a value is not an option, whatever it begins with; and help is every command's
  CHECK(said({"check", "--fast", "--json", "-x"}).starts_with("error: check has no option -x"));
  CHECK(said({"pack", "--out", "-x", "--what"}).starts_with("error: pack has no option --what"));
  const auto help = core::ProcessRunner::run_sync({cli.string(), "check", "--help"});
  CHECK(help.exit_code == 0);
  CHECK(help.stdout_text.starts_with("simplicial - "));
}

TEST_CASE("start, stop and restart are one command each, and run no longer aliases start") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const auto table =
      nlohmann::json::parse(core::ProcessRunner::run_sync({cli.string(), "commands", "--json"}).stdout_text);
  int starts = 0;
  for (const auto& c : table) {
    if (c["name"] == "start") ++starts;
    if (c["name"] == "run") CHECK(c["aliases"].empty());
  }
  CHECK(starts == 1);
}

TEST_CASE("start names what it could not find; apps are the platform's, not the engine's (#131)") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const auto missing = core::ProcessRunner::run_sync({cli.string(), "start", "no-such-thing-xyz"});
  CHECK(missing.exit_code == 1);
  CHECK(missing.stderr_text.find("is not a station") != std::string::npos);
  // `paperboat app` installs apps; the engine has no app manager and ships no apps.toml
  const auto squero = core::ProcessRunner::run_sync({cli.string(), "squero", "list"});
  CHECK(squero.exit_code != 0);
  CHECK(squero.stderr_text.find("unknown command") != std::string::npos);
  CHECK_FALSE(fs::exists(fs::path(PAPERBOAT_TEST_DATA) / ".." / ".." / ".." / "apps.toml"));
}

TEST_CASE("list --json says what kind each running thing is") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const auto rows = nlohmann::json::parse(core::ProcessRunner::run_sync({cli.string(), "list", "--json"}).stdout_text);
  REQUIRE(rows.is_array());
  for (const auto& r : rows) {
    CHECK((r["kind"] == "station" || r["kind"] == "paperboat"));
    CHECK(r.contains("port"));
    CHECK(r.contains("pid"));
  }
}

TEST_CASE("paperboat status: a start's stage, its failure, and stale records pruned (pb#332)") {
  NEEDS_THE_LIST();
  using paperboat::core::StationManager;
  using paperboat::core::StartingStation;
  const auto status = [](std::string_view filter = {}) {
    return nlohmann::json::parse(StationManager::status_json(filter))["stations"];
  };
  const auto clear = [](int pid) { StationManager::remove_start_record(pid); };

  // Building, from this (live) process: shown with its stage.
  StartingStation me{.name = "pb332-demo",
                     .dir = "/tmp/pb332-demo",
                     .port = 59331,
                     .pid = static_cast<int>(getpid()),
                     .state = "building",
                     .stage = "compile",
                     .started_at_ms = 0,
                     .updated_at_ms = 0,
                     .error = {}};
  StationManager::write_start_record(me);
  auto mine = status("pb332-demo");
  REQUIRE(mine.size() == 1);
  CHECK(mine[0]["state"] == "building");
  CHECK(mine[0]["stage"] == "compile");
  CHECK(status("59331").size() == 1);  // by port too
  CHECK(status("someone-else").empty());

  // A start whose process is gone, still building: pruned.
  const pid_t child = fork();
  if (child == 0) _exit(0);
  waitpid(child, nullptr, 0);
  StartingStation dead = me;
  dead.name = "pb332-dead";
  dead.port = 59332;
  dead.pid = static_cast<int>(child);
  StationManager::write_start_record(dead);
  CHECK(status("pb332-dead").empty());

  // Failed, its process gone: kept (a minute) with its error for a wait screen.
  dead.state = "failed";
  dead.error = "build failed: main.cpp:18:1: error: expected unqualified-id";
  StationManager::write_start_record(dead);
  auto failed = status("pb332-dead");
  REQUIRE(failed.size() == 1);
  CHECK(failed[0]["state"] == "failed");
  CHECK(failed[0]["error"] == dead.error);

  // A later start on the same port replaces the failure.
  std::this_thread::sleep_for(std::chrono::milliseconds(5));
  me.port = dead.port;
  me.started_at_ms = 0;  // a new start
  StationManager::write_start_record(me);
  auto now = status("59332");
  REQUIRE(now.size() == 1);
  CHECK(now[0]["state"] == "building");

  clear(me.pid);
  clear(dead.pid);
  CHECK(status("pb332-demo").empty());

  StartingStation waiting{.name = "pb332-waiting",
                          .dir = "/tmp/pb332-waiting",
                          .port = 59335,
                          .pid = static_cast<int>(getpid()),
                          .state = "starting",
                          .stage = "runtime:python",
                          .started_at_ms = 0,
                          .updated_at_ms = 0,
                          .error = {}};
  StationManager::write_start_record(waiting);
  CHECK(StationManager::update_start_stage(waiting.port, "podman", waiting.pid));
  auto podman = status("59335");
  REQUIRE(podman.size() == 1);
  CHECK(podman[0]["stage"] == "podman");
  CHECK_FALSE(StationManager::update_start_stage(waiting.port, "runtime:julia@1.11", waiting.pid + 1));
  CHECK(status("59335")[0]["stage"] == "podman");
  waiting.state = "failed";
  waiting.error = "the Podman machine is missing";
  StationManager::write_start_record(waiting);
  CHECK_FALSE(StationManager::update_start_stage(waiting.port, "runtime:python/3.12", waiting.pid));
  CHECK_FALSE(StationManager::update_start_stage(waiting.port, "runtime:python/3.12", waiting.pid));
  clear(waiting.pid);

  // Failed two minutes ago for toolkits it needs (#122): kept for the wait screen's Install, unlike a plain failure;
  // a new start on its port replaces it.
  paperboat::session::Holder earlier({what_runs::socket(), {}});  // says a start as it was said two minutes ago
  const auto old_record = [&](int pid, int port, const nlohmann::json& missing) {
    const int64_t then =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
            .count() -
        120'000;
    nlohmann::json doc = {{"name", "pb122"},       {"dir", "/tmp/pb122"},   {"port", port},
                          {"start_pid", pid},      {"state", "failed"},     {"stage", "prepare"},
                          {"started_at_ms", then}, {"updated_at_ms", then}, {"error", "needs the control toolkit"}};
    if (!missing.empty()) doc["missing"] = missing;
    earlier.station(std::move(doc));
    REQUIRE(earlier.said(std::chrono::seconds(5)));
  };
  old_record(999921, 59333, nlohmann::json::array({"control"}));
  old_record(999922, 59334, nlohmann::json::array());
  const auto kept = status("59333");
  REQUIRE(kept.size() == 1);
  CHECK(kept[0]["missing"] == nlohmann::json::array({"control"}));
  CHECK(status("59334").empty());  // a plain failure: gone after a minute
  StartingStation again{.name = "pb122",
                        .dir = "/tmp/pb122",
                        .port = 59333,
                        .pid = static_cast<int>(getpid()),
                        .state = "building",
                        .stage = "prepare",
                        .started_at_ms = 0,
                        .updated_at_ms = 0,
                        .error = {}};
  StationManager::write_start_record(again);
  auto now_at = status("59333");
  REQUIRE(now_at.size() == 1);
  CHECK(now_at[0]["state"] == "building");
  clear(again.pid);
}

TEST_CASE("Installed package discovers sibling scratchpad binary when engine/scratchpad is absent") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));

  // Checkout root (where tests run): resolves source engine/scratchpad and built binary.
  const fs::path repo_root = cli.parent_path().parent_path().parent_path().parent_path();
  if (fs::is_directory(repo_root / "engine" / "scratchpad")) {
    CHECK(core::StationManager::resolve_station_dir("scratchpad") == repo_root / "engine" / "scratchpad");
    const fs::path built_wb = core::StationManager::scratchpad_binary(repo_root);
    if (!built_wb.empty()) CHECK(fs::is_regular_file(built_wb));
  }

  // Simulated installed prefix (<tmp>/bin/paperboat + sibling paperboat-scratchpad, <tmp>/share/paperboat, no checkout).
  const fs::path prefix = fs::temp_directory_path() / ("pb_wb_install_" + std::to_string(getpid()));
  std::error_code ec;
  fs::remove_all(prefix, ec);
  const fs::path bin_dir = prefix / "bin";
  const fs::path share_dir = prefix / "share" / "paperboat";
  fs::create_directories(bin_dir);
  fs::create_directories(share_dir);
  fs::create_directories(share_dir / "protocol");  // an installed engine's marker
  const fs::path installed_cli = bin_dir / "paperboat";
  fs::copy_file(cli, installed_cli, fs::copy_options::overwrite_existing);

  // Without sibling paperboat-scratchpad, scratchpad is not listed.
  const auto without_wb = core::ProcessRunner::run_sync({installed_cli.string(), "stations", "--json"}, prefix,
                                                        {{"HOME", prefix.string()}});
  REQUIRE(without_wb.ok());
  const auto rows_before = nlohmann::json::parse(without_wb.stdout_text);
  const bool has_before = std::any_of(rows_before.begin(), rows_before.end(),
                                      [](const auto& r) { return r.value("name", "") == "scratchpad"; });
  CHECK_FALSE(has_before);

  // With sibling executable paperboat-scratchpad, stations --json exposes it as builtin prebuilt scratchpad.
  const fs::path installed_wb = bin_dir / "paperboat-scratchpad";
  {
    std::ofstream out(installed_wb);
    out << "#!/bin/sh\nexit 0\n";
  }
  fs::permissions(installed_wb, fs::perms::owner_exec | fs::perms::owner_read | fs::perms::owner_write,
                  fs::perm_options::replace);

  const auto with_wb = core::ProcessRunner::run_sync({installed_cli.string(), "stations", "--json"}, prefix,
                                                     {{"HOME", prefix.string()}});
  REQUIRE(with_wb.ok());
  const auto rows_after = nlohmann::json::parse(with_wb.stdout_text);
  auto it = std::find_if(rows_after.begin(), rows_after.end(),
                         [](const auto& r) { return r.value("name", "") == "scratchpad"; });
  REQUIRE(it != rows_after.end());
  CHECK((*it)["source"] == "builtin");
  CHECK((*it)["port"] == 51301);
  CHECK((*it)["dir"] == fs::weakly_canonical(installed_wb).string());

  fs::remove_all(prefix, ec);
}

TEST_CASE("the station list keeps a gap after a long name") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const fs::path home = fs::temp_directory_path() / ("pb_long_name_" + std::to_string(getpid()));
  fs::remove_all(home);
  const std::string name = "two-tank-level-control-rig";  // longer than the column used to be
  const fs::path dir = home / ".paperboat" / "stations" / name;
  fs::create_directories(dir);
  std::ofstream(dir / "station.toml") << "[station]\nformat = 0\nname = \"" + name +
                                             "\"\nversion = \"0.1.0\"\nlanguage = \"python\"\nrun = \"station.py\"\n";
  std::ofstream(dir / "station.py") << "import paperboat_runtime as pb\n";

  const auto listed = core::ProcessRunner::run_sync({cli.string(), "stations"}, home, {{"HOME", home.string()}});
  REQUIRE(listed.ok());
  CHECK(listed.stdout_text.find(name + "  python") != std::string::npos);
  fs::remove_all(home);
}

TEST_CASE("ps and status keep a gap after a long name") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const char* kept = std::getenv("PAPERBOAT_RUNTIME_DIR");
  const auto own = kept ? std::optional<std::string>(kept) : std::nullopt;
  const fs::path tmp = fs::temp_directory_path() / ("pb_long_row_" + std::to_string(getpid()));
  fs::remove_all(tmp);
  setenv("PAPERBOAT_RUNTIME_DIR", (tmp / "paperboat").c_str(), 1);  // only these records, and no other station's
  const int sock = socket(AF_INET, SOCK_STREAM, 0);
  REQUIRE(sock >= 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  REQUIRE(bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
  REQUIRE(listen(sock, 128) == 0);
  socklen_t len = sizeof(addr);
  REQUIRE(getsockname(sock, reinterpret_cast<sockaddr*>(&addr), &len) == 0);

  // longer than the columns used to be
  const std::string name = "two-tank-level-control-rig-of-the-lab";
  const std::string detail = "two-tank-level-control-rig-0.1.0-rc";
  core::RunningStation running;
  running.port = ntohs(addr.sin_port);
  running.pid = getpid();
  running.domain = name;
  running.engine = detail;
  core::StationManager::register_running_station(running);
  const auto ps = core::ProcessRunner::run_sync({cli.string(), "ps"});
  REQUIRE(ps.ok());
  CHECK(ps.stdout_text.find(name + "  " + detail + "  ") != std::string::npos);

  const std::string stage = "runtime:python/3.12-slim-bookworm";
  core::StartingStation start{.name = name,
                              .dir = tmp,
                              .port = 59337,
                              .pid = static_cast<int>(getpid()),
                              .state = "starting",
                              .stage = stage,
                              .started_at_ms = 0,
                              .updated_at_ms = 0,
                              .error = {}};
  core::StationManager::write_start_record(start);
  const auto status = core::ProcessRunner::run_sync({cli.string(), "status", "59337"});
  REQUIRE(status.ok());
  CHECK(status.stdout_text.find(stage + "  59337") != std::string::npos);
  CHECK(status.stdout_text.find(name + "  ") != std::string::npos);

  core::StationManager::remove_start_record(start.pid);
  ::close(sock);
  own ? (void)setenv("PAPERBOAT_RUNTIME_DIR", own->c_str(), 1) : (void)unsetenv("PAPERBOAT_RUNTIME_DIR");
  fs::remove_all(tmp);
}

TEST_CASE("the station list calls a Julia station julia") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const fs::path home = fs::temp_directory_path() / ("pb_julia_name_" + std::to_string(getpid()));
  fs::remove_all(home);
  const fs::path dir = home / ".paperboat" / "stations" / "pendulum";
  fs::create_directories(dir);
  std::ofstream(dir / "station.toml")
      << "[station]\nformat = 0\nname = \"pendulum\"\nversion = \"0.1.0\"\nlanguage = \"julia\"\nrun = \"station.jl\"\n";
  std::ofstream(dir / "station.jl") << "using PaperboatRuntime\n";

  const auto listed =
      core::ProcessRunner::run_sync({cli.string(), "stations", "--json"}, home, {{"HOME", home.string()}});
  REQUIRE(listed.ok());
  std::string language;
  for (const auto& station : nlohmann::json::parse(listed.stdout_text))
    if (station["name"] == "pendulum") language = station["language"];
  CHECK(language == "julia");
  fs::remove_all(home);
}

TEST_CASE("a detached run's log is its own: never written through a planted link, nor readable by others (#176)") {
  const fs::path dir = fs::temp_directory_path() / ("pb_log_test_" + std::to_string(getpid()));
  fs::remove_all(dir);
  fs::create_directories(dir);
  {
    std::ofstream(dir / "victim") << "keep";
  }
  fs::create_symlink(dir / "victim", dir / "planted.log");
  int pid = core::ProcessRunner::run_detached({"sh", "-c", "echo written"}, dir, {}, dir / "planted.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && core::ProcessRunner::is_alive(pid); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  {
    std::ifstream in(dir / "victim");
    CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == "keep");
  }
  pid = core::ProcessRunner::run_detached({"sh", "-c", "echo written"}, dir, {}, dir / "own.log");
  REQUIRE(pid > 0);
  for (int i = 0; i < 100 && !fs::exists(dir / "own.log"); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  CHECK((fs::status(dir / "own.log").permissions() & (fs::perms::group_all | fs::perms::others_all)) ==
        fs::perms::none);
  fs::remove_all(dir);
}

TEST_CASE("without a session runtime dir, the one in the temp dir is used only when it is ours (#176)") {
  const auto saved = [](const char* name) {
    const char* v = std::getenv(name);
    return v ? std::optional<std::string>(v) : std::nullopt;
  };
  const auto own = saved("PAPERBOAT_RUNTIME_DIR"), xdg = saved("XDG_RUNTIME_DIR"), tmpdir = saved("TMPDIR");
  const fs::path tmp = fs::temp_directory_path() / ("pb_rt_test_" + std::to_string(getpid()));
  fs::remove_all(tmp);
  fs::create_directories(tmp / "elsewhere");
  ::unsetenv("PAPERBOAT_RUNTIME_DIR");
  ::unsetenv("XDG_RUNTIME_DIR");
  ::setenv("TMPDIR", tmp.c_str(), 1);
  const fs::path shared = tmp / ("paperboat-" + std::to_string(getuid()));

  // none yet: made, ours alone
  CHECK(paperboat::platform::runtime_dir() == shared);
  CHECK((fs::status(shared).permissions() & fs::perms::all) == fs::perms::owner_all);
  // one an older version made under the umask: tightened
  fs::permissions(shared, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec |
                              fs::perms::others_read | fs::perms::others_exec);
  CHECK(paperboat::platform::runtime_dir() == shared);
  CHECK((fs::status(shared).permissions() & fs::perms::all) == fs::perms::owner_all);
  // a link planted in its place: not used
  fs::remove(shared);
  fs::create_directory_symlink(tmp / "elsewhere", shared);
  CHECK(paperboat::platform::runtime_dir() != shared);
  CHECK_FALSE(paperboat::platform::runtime_dir().string().starts_with(tmp.string()));

  const auto restore = [](const char* name, const std::optional<std::string>& v) {
    v ? ::setenv(name, v->c_str(), 1) : ::unsetenv(name);
  };
  restore("PAPERBOAT_RUNTIME_DIR", own);
  restore("XDG_RUNTIME_DIR", xdg);
  restore("TMPDIR", tmpdir);
  fs::remove_all(tmp);
}

TEST_CASE("free_port stops only what a record of ours names, never another program on the port (#177)") {
  const int port = test_port();
  const std::string listen =
      "import socket,time\ns=socket.socket()\ns.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)\n"
      "s.bind(('127.0.0.1'," +
      std::to_string(port) + "))\ns.listen()\ntime.sleep(60)\n";
  const int other = core::ProcessRunner::run_detached({"python3", "-c", listen}, {}, {}, {});
  REQUIRE(other > 0);
  for (int i = 0; i < 100 && !core::StationManager::is_port_listening(port); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  REQUIRE(core::StationManager::is_port_listening(port));

  // another app's server: left alone
  CHECK_FALSE(core::StationManager::free_port(port, 500));
  CHECK(core::ProcessRunner::is_alive(other));
  CHECK(core::StationManager::is_port_listening(port));

  // a record of ours names it: stopped
  core::RunningStation ours;
  ours.port = port;
  ours.pid = other;
  core::StationManager::register_running_station(ours);
  CHECK(core::StationManager::free_port(port, 2000));
  CHECK_FALSE(core::StationManager::is_port_listening(port));
  core::StationManager::unregister_running_station(port);
  core::ProcessRunner::kill_pid(other, SIGKILL, 200);
}

TEST_CASE("a paperboat user unit is stopped only when it runs a process of ours, never by name alone") {
  // a stand-in systemctl, first on PATH: it logs each call, and says a unit's main process is the one in `mainpid`
  // (the owner's real systemd is never asked, nor reachable from the sandbox: its own XDG_RUNTIME_DIR, no session bus)
  const fs::path tmp = fs::temp_directory_path() / ("pb-units-" + std::to_string(::getpid()));
  fs::create_directories(tmp);
  const fs::path log = tmp / "calls", mainpid = tmp / "mainpid";
  {
    std::ofstream(tmp / "systemctl") << "#!/bin/sh\necho \"$*\" >> '" << log.string() << "'\n"
                                     << "[ \"$2\" = show ] && cat '" << mainpid.string() << "'\nexit 0\n";
  }
  fs::permissions(tmp / "systemctl", fs::perms::owner_all);
  const std::string path = std::getenv("PATH") ? std::getenv("PATH") : "";
  ::setenv("PATH", (tmp.string() + ":" + path).c_str(), 1);
  const auto calls = [&] {
    std::ifstream in(log);
    std::string text((std::istreambuf_iterator<char>(in)), {});
    fs::remove(log);
    return text;
  };
  const auto main_is = [&](int pid) { std::ofstream(mainpid) << pid << "\n"; };

  // no record of ours: nothing asked, nothing stopped
  CHECK_FALSE(core::StationManager::stop_user_service("paperboat-web.service", 0));
  CHECK(calls().empty());
  // a unit of that name running someone else's process (the owner's session): asked, left alone
  main_is(1);
  CHECK_FALSE(core::StationManager::stop_user_service("paperboat-web.service", ::getpid()));
  CHECK_THAT(calls(), !ContainsSubstring("stop"));
  // its main process is ours: stopped
  main_is(::getpid());
  CHECK(core::StationManager::stop_user_service("paperboat-web.service", ::getpid()));
  CHECK_THAT(calls(), ContainsSubstring("--user stop paperboat-web.service"));

  // free_port on a port a record of ours names, whose paperboat-station-<port> unit is another's: the process goes,
  // the unit is never stopped
  const int port = test_port();
  const std::string listen =
      "import socket,time\ns=socket.socket()\ns.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)\n"
      "s.bind(('127.0.0.1'," +
      std::to_string(port) + "))\ns.listen()\ntime.sleep(60)\n";
  NEEDS_THE_LIST();
  const int ours = core::ProcessRunner::run_detached({"python3", "-c", listen}, {}, {}, {});
  REQUIRE(ours > 0);
  for (int i = 0; i < 100 && !core::StationManager::is_port_listening(port); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  core::RunningStation record;
  record.port = port;
  record.pid = ours;
  core::StationManager::register_running_station(record);
  main_is(1);
  CHECK(core::StationManager::free_port(port, 2000));
  const std::string made = calls();
  CHECK_THAT(made, ContainsSubstring("show --property=MainPID --value paperboat-station-" + std::to_string(port) +
                                     ".service"));
  CHECK_THAT(made, !ContainsSubstring("stop"));
  core::StationManager::unregister_running_station(port);
  core::ProcessRunner::kill_pid(ours, SIGKILL, 200);

  ::setenv("PATH", path.c_str(), 1);
  fs::remove_all(tmp);
}

TEST_CASE("with an older paperboatd, which keeps no list of what runs, the page server says so and starts nothing") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const fs::path run = fs::temp_directory_path() / ("pb_older_" + std::to_string(::getpid()));
  fs::create_directories(run);
  const fs::path socket = run / "control.sock";
  // answers `hello` as a paperboatd from before the list: no "holds" among its features
  const int older = core::ProcessRunner::run_detached(
      {"python3", "-I", "-c",
       "import socket, sys\n"
       "s = socket.socket(socket.AF_UNIX)\n"
       "s.bind(sys.argv[1])\n"
       "s.listen()\n"
       "while True:\n"
       "    c = s.accept()[0]\n"
       "    c.recv(4096)\n"
       "    c.sendall(b'{\"id\": 1, \"ok\": true, \"result\": {\"features\": []}}\\n')\n"
       "    c.close()\n",
       socket.string()});
  REQUIRE(older > 0);
  for (int i = 0; i < 200 && !fs::exists(socket); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
  const fs::path app = run / "app";  // an app folder of its own: a page, and the marks of an engine root
  fs::create_directories(app / "web" / "dist");
  fs::create_directories(app / "engine" / "toolkit");
  std::ofstream(app / "web" / "dist" / "index.html") << "<!doctype html>";
  std::ofstream(app / "commands.toml") << "";
  const int port = test_port();
  const auto web = core::ProcessRunner::run_sync(
      {cli.string(), "web", "start", "--port", std::to_string(port), "--folder", app.string()}, app,
      {{"PAPERBOAT_ROOT", app.string()}, {"PAPERBOAT_RUNTIME_DIR", run.string()}}, std::chrono::seconds(30));
  core::ProcessRunner::kill_pid(older);
  INFO(web.stdout_text << web.stderr_text);
  CHECK(web.exit_code == 1);
  CHECK(web.stderr_text.find("needs Paperboat 0.21.0 or newer") != std::string::npos);
  CHECK_FALSE(core::StationManager::is_port_listening(port));
  fs::remove_all(run);
}

TEST_CASE("stop and web stop on a port another program holds say so and fail, and stop nothing") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const int port = test_port();
  const std::string listen =
      "import socket,time\ns=socket.socket()\ns.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)\n"
      "s.bind(('127.0.0.1'," +
      std::to_string(port) + "))\ns.listen()\ntime.sleep(60)\n";
  const int other = core::ProcessRunner::run_detached({"python3", "-c", listen}, {}, {}, {});
  REQUIRE(other > 0);
  for (int i = 0; i < 100 && !core::StationManager::is_port_listening(port); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

  CHECK_FALSE(core::StationManager::free_port(port, 500));
  const auto web = core::ProcessRunner::run_sync({cli.string(), "web", "stop", "--port", std::to_string(port)});
  CHECK(web.exit_code != 0);
  CHECK_THAT(web.stderr_text, ContainsSubstring("held by another program"));
  CHECK_THAT(web.stdout_text, !ContainsSubstring("stopped"));
  const auto stop = core::ProcessRunner::run_sync({cli.string(), "stop", std::to_string(port)});
  CHECK(stop.exit_code != 0);
  CHECK_THAT(stop.stderr_text, ContainsSubstring("held by another program"));
  CHECK(core::ProcessRunner::is_alive(other));
  CHECK(core::StationManager::is_port_listening(port));

  core::ProcessRunner::kill_pid(other, SIGKILL, 200);
}

TEST_CASE(
    "toolkit list as a command: paperboat's answer when it gives one; a hung paperboat holds it 10 s at most and never holds exit (pb#256)") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const fs::path tmp = fs::temp_directory_path() / "pb_cli_toolkit_list_paperboat";
  fs::remove_all(tmp);
  fs::create_directories(tmp);
  const auto fake = [&](const std::string& name, const std::string& body) {
    const fs::path f = tmp / name;
    std::ofstream(f) << "#!/bin/sh\n[ \"$1 $2 $3\" = \"toolkit list --json\" ] || exit 2\n" << body << "\n";
    fs::permissions(f, fs::perms::owner_all, fs::perm_options::replace);
    return f.string();
  };
  const auto run = [&](const std::string& pb, std::vector<std::string> args) {
    args.insert(args.begin(), cli.string());
    return core::ProcessRunner::run_sync(args, {}, {{"PAPERBOAT_BIN", pb}}, std::chrono::seconds(60));
  };
  // a working paperboat: its list, at once
  auto t0 = std::chrono::steady_clock::now();
  auto r = run(
      fake(
          "works",
          R"(echo '[{"name":"fromcli","kind":"optional","repo":"r","commits":{"v1.0.0":"1111111111111111111111111111111111111111"}}]')"),
      {"toolkit", "list", "--json"});
  INFO(r.stderr_text);
  CHECK(r.exit_code == 0);
  CHECK_THAT(r.stdout_text, ContainsSubstring("\"fromcli\""));
  CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(5));
  // a hung one: the list answers by 10 s (the built-in toolkit alone) and the process ends then, not when paperboat would; its
  // child, whose pid it writes down, ends with it (its process group). Only that pid is looked at: another program's
  // `sleep 90` on this machine is none of this test's business (#331).
  const fs::path sleeper = tmp / "sleep.pid";
  for (const auto& args : {std::vector<std::string>{"toolkit", "list", "--json"},
                           std::vector<std::string>{"toolkit", "install", "no-such-kit"}}) {
    t0 = std::chrono::steady_clock::now();
    r = run(fake("hangs", "sleep 90 & echo $! > " + sleeper.string() + "\nwait\necho '[]'"), args);
    const auto took = std::chrono::steady_clock::now() - t0;
    INFO(args[1] << ": " << std::chrono::duration_cast<std::chrono::seconds>(took).count() << " s; " << r.stderr_text);
    CHECK(took < std::chrono::seconds(13));
    CHECK_THAT(r.stderr_text, ContainsSubstring("didn't answer in 10 s"));
    int child = 0;
    std::ifstream(sleeper) >> child;
    REQUIRE(child > 0);
    bool gone = false;
    for (int i = 0; i < 20 && !gone; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(100)))
      gone = ::kill(child, 0) != 0;
    CHECK(gone);  // killed with its process group
    fs::remove(sleeper);
  }
  fs::remove_all(tmp);
}

TEST_CASE("toolkit list ended by SIGTERM or SIGINT while it asks paperboat: paperboat ends with it (pb#256)") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const fs::path tmp = fs::temp_directory_path() / "pb_cli_toolkit_list_signal";
  fs::remove_all(tmp);
  fs::create_directories(tmp);
  const fs::path fake = tmp / "hangs";
  const fs::path sleeper = tmp / "sleep.pid";  // its child's pid: that one must end too (a process group, not just sh)
  std::ofstream(fake) << "#!/bin/sh\nsleep 93 & echo $! > " << sleeper.string() << "\nwait\necho '[]'\n";
  fs::permissions(fake, fs::perms::owner_all, fs::perm_options::replace);
  // signalled once that pid is written, waited for at most 20 s: a fixed wait was too short on a busy computer
  const std::string until_asked =
      "end=time.time()+20\n"
      "while time.time()<end and not (os.path.exists(sys.argv[-1]) and open(sys.argv[-1]).read().strip().isdigit()):\n"
      " time.sleep(0.05)\n";
  // python starts it (SIGINT not ignored, as a shell's background job would have it), signals it while it waits
  const std::string drive =
      "import os,signal,subprocess,sys,time\n"
      "p=subprocess.Popen([sys.argv[1],'toolkit','list','--json'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)\n" +
      until_asked +
      "p.send_signal(getattr(signal,sys.argv[2]))\n"
      "t=time.time()\nr=p.wait(timeout=5)\nprint(r, round(time.time()-t,1))\n";
  for (const char* sig : {"SIGTERM", "SIGINT"}) {
    const auto r = core::ProcessRunner::run_sync({"python3", "-c", drive, cli.string(), sig, sleeper.string()}, {},
                                                 {{"PAPERBOAT_BIN", fake.string()}}, std::chrono::seconds(30));
    INFO(sig << ": " << r.stdout_text << r.stderr_text);
    CHECK(r.exit_code == 0);  // it ended within 5 s of the signal
    CHECK_THAT(r.stdout_text,
               ContainsSubstring(std::string("-") + (std::string(sig) == "SIGTERM" ? "15" : "2")));  // by that signal
    int child = 0;
    std::ifstream(sleeper) >> child;
    REQUIRE(child > 0);
    bool gone = false;
    for (int i = 0; i < 20 && !gone; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(100)))
      gone = ::kill(child, 0) != 0;
    CHECK(gone);
    fs::remove(sleeper);
  }
  // started with SIGINT ignored (a shell's background job): it stays ignored; the ask ends at its 10 s as ever
  const std::string ignoring =
      "import os,signal,subprocess,sys,time\n"
      "p=subprocess.Popen([sys.argv[1],'toolkit','list','--json'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,"
      "preexec_fn=lambda: signal.signal(signal.SIGINT, signal.SIG_IGN))\n"
      "t=time.time()\n" +
      until_asked + "p.send_signal(signal.SIGINT)\nprint(p.wait(timeout=20), int(time.time()-t))\n";
  const auto r = core::ProcessRunner::run_sync({"python3", "-c", ignoring, cli.string(), sleeper.string()}, {},
                                               {{"PAPERBOAT_BIN", fake.string()}}, std::chrono::seconds(40));
  INFO(r.stdout_text << r.stderr_text);
  // not ended by it, nor was paperboat: it listed (the built-in toolkit alone) once paperboat's 10 s were up
  int code = -1, took = 0;
  std::istringstream(r.stdout_text) >> code >> took;
  CHECK(code == 0);
  CHECK(took >= 9);
  int child = 0;
  std::ifstream(sleeper) >> child;
  REQUIRE(child > 0);
  bool gone = false;
  for (int i = 0; i < 20 && !gone; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(100)))
    gone = ::kill(child, 0) != 0;
  CHECK(gone);
  fs::remove_all(tmp);
}

TEST_CASE(
    "library install, list and uninstall: a package's subsystems, as paperboat package install runs them (paperboat#259)") {
  const fs::path cli = find_cli();
  REQUIRE(fs::is_regular_file(cli));
  const fs::path tmp = fs::temp_directory_path() / "pb_cli_library";
  fs::remove_all(tmp);
  fs::create_directories(tmp / "mytools" / "subsystem-library");
  std::ofstream(tmp / "mytools" / "subsystem-library" / "tank.pss")
      << R"({"paperboat": 1, "kind": "subsystem", "name": "tank", "flow": {"nodes": [], "edges": []}})";
  const auto run = [&](std::vector<std::string> args) {
    args.insert(args.begin(), cli.string());
    return core::ProcessRunner::run_sync(args, {}, {{"PAPERBOAT_HOME", (tmp / "home").string()}},
                                         std::chrono::seconds(30));
  };
  auto r = run({"library", "install", "mytools", "--path", (tmp / "mytools" / "subsystem-library").string()});
  INFO(r.stderr_text);
  CHECK(r.exit_code == 0);
  CHECK(r.stdout_text == "installed mytools: 1 subsystem on the library shelf (mytools/…)\n");
  CHECK(fs::is_regular_file(tmp / "home" / "subsystems" / "mytools" / "tank.pss"));
  r = run({"library", "list", "--json"});
  CHECK(nlohmann::json::parse(r.stdout_text) ==
        nlohmann::json::parse(R"([{"name": "mytools", "installed": true, "files": ["tank.pss"]}])"));
  CHECK(run({"library", "list"}).stdout_text == "mytools/tank\n");
  r = run({"library", "install", "mytools", "--path", (tmp / "nowhere").string()});
  CHECK(r.exit_code == 1);
  CHECK_THAT(r.stderr_text, ContainsSubstring("simplicial library: no folder"));
  CHECK(run({"library", "uninstall", "mytools"}).exit_code == 0);
  CHECK(run({"library", "list", "--json"}).stdout_text == "[]\n");
  CHECK(run({"library", "uninstall", "mytools"}).exit_code == 1);
  fs::remove_all(tmp);
}

#ifndef _WIN32
// Two checks started in the same moment pick the same free port, and only one station gets it. The other check asked
// the port, got the first one's answers, and passed a station it never spoke to.
TEST_CASE("simplicial check speaks to its own station, not to one that took its port first") {
  const fs::path root = fs::temp_directory_path() / ("pb_check_own_port_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(root, ec);
  const fs::path src = root / "motor", run = root / "run";
  fs::create_directories(src);
  fs::create_directories(run);
  std::ofstream(src / "station.toml")
      << "[station]\nformat = 0\nname = \"motor\"\nversion = \"0.1.0\"\n"
         "language = \"cpp\"\nrun = \"build/motor\"\ndescriptor = \"descriptor.toml\"\n";
  std::ofstream(src / "descriptor.toml") << "domain = \"motor\"\nimport = [\"math\"]\n";
  std::ofstream(src / "main.cpp") << "int main() {}\n";
  std::ofstream(src / "CMakeLists.txt") << "project(motor CXX)\n";
  const fs::path paperboat = fake_paperboat(root / "bin", "build", 2);

  // The station host, which starts `own` as this check's station. The first time, a station of somebody else's (a
  // session of its own, as another check's is) has the port before `own` asks for it.
  const auto check = [&](const std::string& own) {
    fs::remove_all(root / "taken", ec);
    const fs::path host = root / "paperboat-station";
    std::ofstream(host) << "#!/bin/sh\n"
                           "while [ $# -gt 0 ]; do [ \"$1\" = --port ] && port=$2; shift; done\n"
                           "cd '" +
                               root.string() +
                               "'\n"
                               "if mkdir taken 2>/dev/null; then\n"
                               "  echo $port > taken/port\n"
                               "  python3 -c 'import os, sys; os.setsid(); os.execv(sys.argv[1], sys.argv[1:])' '"
                        << PAPERBOAT_SOLVER_STATION
                        << "' --port $port > taken/log 2>&1 < /dev/null &\n"
                           "  echo $! > taken/pid\n"
                           "  while ! grep -q ws:// taken/log; do sleep 0.1; done\n"
                           "fi\n"
                        << own << "\n";
    fs::permissions(host, fs::perms::owner_all);
    const auto r = core::ProcessRunner::run_sync({PAPERBOAT_TEST_CLI, "check", src.string()}, root,
                                                 {{"PAPERBOAT_STATION", host.string()},
                                                  {"PAPERBOAT_BIN", paperboat.string()},
                                                  {"PAPERBOAT_HOME", (root / "home").string()},
                                                  {"PAPERBOAT_RUNTIME_DIR", run.string()}},
                                                 std::chrono::seconds(120));
    int taken = 0;
    std::ifstream(root / "taken" / "port") >> taken;
    int other = 0;
    std::ifstream(root / "taken" / "pid") >> other;
    REQUIRE(taken > 0);
    REQUIRE(other > 0);
    // the other check's station is left running: it isn't this check's to stop
    CHECK(core::ProcessRunner::is_alive(other));
    core::ProcessRunner::kill_pid(other);
    return std::tuple{r.ok(), r.stdout_text + r.stderr_text, taken};
  };

  SECTION("one that never serves fails, whatever the other answers") {
    const auto [ok, said, taken] = check("exec sleep 60");
    INFO(said);
    CHECK_FALSE(ok);
    CHECK_THAT(said, ContainsSubstring("station failed to start on port"));
    CHECK_THAT(said, !ContainsSubstring("station failed to start on port " + std::to_string(taken)));
  }
  SECTION("one that serves is asked, on the next port") {
    const auto [ok, said, taken] = check(std::string("exec '") + PAPERBOAT_SOLVER_STATION + "' --port $port");
    INFO(said);
    CHECK(ok);
    CHECK_THAT(said, ContainsSubstring("protocol smoke test passed on port"));
    CHECK_THAT(said, !ContainsSubstring("passed on port " + std::to_string(taken)));
  }
  fs::remove_all(root, ec);
}
#endif
