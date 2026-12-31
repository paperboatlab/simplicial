// What runs, in a test: paperboatd's list on the case's runtime dir (paperboat/docs/control.md, "What runs"), from a
// paperboatd that keeps one ($PAPERBOATD, scripts/build_pbr_service.sh), which the engine starts at the first thing it
// holds. stand_in_station.py is a station that says it runs there.
#pragma once

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include <chrono>
#include <optional>
#include <thread>

#include "paperboat/core/remote.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/session/session.hpp"
#include "stop_daemon.hpp"

namespace what_runs {

inline std::filesystem::path socket() { return paperboat::core::StationManager::runtime_dir() / "control.sock"; }

// A paperboatd on the runtime dir of this moment, for the scope it is made in: stopped when that ends.
struct Daemon {
  const std::filesystem::path at;
  int kept = -1;  // a test that removes its folder first still stops its paperboatd, on this
  explicit Daemon(std::filesystem::path socket = what_runs::socket()) : at(std::move(socket)) {}
  Daemon(const Daemon&) = delete;
  Daemon& operator=(const Daemon&) = delete;
  ~Daemon() { shut_down_daemon(kept >= 0 ? kept : dial_daemon(at)); }
  // False where there is none that keeps the list.
  bool start() {
    try {
      paperboat::core::start_paperboatd();
    } catch (const std::exception&) {
      return false;
    }
    kept = dial_daemon(at);
    return paperboat::session::keeps_list(at).value_or(false);
  }
};

// The entry of the station on `port`, running or starting: the running one, where a start is listed beside it.
inline std::optional<nlohmann::json> station(int port) {
  std::optional<nlohmann::json> found;
  for (const auto& entry : paperboat::session::list(socket(), "station.list").value_or(nlohmann::json::array()))
    if (entry.value("port", 0) == port && (!found || entry.value("state", "") == "running")) found = entry;
  return found;
}

// Waits for `done`, 20 s at most.
template <typename Done>
bool until(const Done& done) {
  for (int i = 0; i < 200 && !done(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  return done();
}

}  // namespace what_runs

// After the test has set its runtime dir, if it sets one.
#define NEEDS_THE_LIST()        \
  what_runs::Daemon the_daemon; \
  if (!the_daemon.start())      \
  SKIP("no paperboatd that keeps the list of what runs: set PAPERBOATD (scripts/build_pbr_service.sh)")
