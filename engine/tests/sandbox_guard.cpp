// The engine's tests write a Paperboat home (its examples cache, stations) and start paperboatd and podman: never the
// user's own. Run directly or by ctest, they refuse to start unless scripts/sandbox.sh --check passes
// (scripts/test.sh puts them in a sandbox of their own). In it, each test has a folder of its own for the records of
// stations: a start that failed stays listed for a minute, and a station another test runs is not this one's.
#include <catch2/catch_test_case_info.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "stop_daemon.hpp"

namespace {
struct SandboxGuard : Catch::EventListenerBase {
  using EventListenerBase::EventListenerBase;
  void testRunStarting(Catch::TestRunInfo const&) override {  // not on --list-tests: ctest's discovery runs anywhere
#ifndef _WIN32
    if (std::system("'" SIMPLICIAL_SANDBOX "' --check") == 0) return;
    std::fputs("paperboat_tests: not in a sandbox: run scripts/test.sh\n", stderr);
    std::exit(2);
#endif
  }
#ifndef _WIN32
  std::filesystem::path records;
  void testCaseStarting(Catch::TestCaseInfo const& test) override {
    records = std::filesystem::temp_directory_path() / ("rt-" + std::to_string(::getpid()));
    std::filesystem::create_directories(records);
    std::filesystem::permissions(records, std::filesystem::perms::owner_all);  // as paperboatd makes it
    ::setenv("PAPERBOAT_RUNTIME_DIR", records.c_str(), 1);
    EventListenerBase::testCaseStarting(test);
  }
  void testCaseEnded(Catch::TestCaseStats const& stats) override {
    stop_daemon(records / "control.sock");
    std::error_code gone;
    std::filesystem::remove_all(records, gone);
    EventListenerBase::testCaseEnded(stats);
  }
#endif
};
}  // namespace

CATCH_REGISTER_LISTENER(SandboxGuard)
