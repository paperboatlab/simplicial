// The results of a board's run (simplicial#465), beside what its session says: started at the run's run.started, fed
// its samples, and named by its run.finished, for Save results….
#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "paperboat/board_run/board_session.hpp"
#include "paperboat/core/results.hpp"

namespace paperboat::core {

class BoardResults {
 public:
  // `emit` takes what the board says on to the page; `warn` hears why a run's results aren't kept.
  BoardResults(std::function<void(const json&)> emit, std::function<void(const std::string&)> warn);

  // What the next run's results start from, as any run's; `job` is the one it runs under. The file's settings are the
  // ones its program is written with, and name the board.
  void next(ResultsStart start, const BoardJob& job);
  // A message of the board's. A run's come from its job alone; the others pass, from whichever thread says them.
  void says(const json& message);

 private:
  const std::function<void(const json&)> emit_;
  const std::function<void(const std::string&)> warn_;
  std::mutex mutex_;
  std::optional<ResultsStart> next_;  // under `mutex_`
  std::shared_ptr<RunResults> going_;  // the run's, until its end
  std::shared_ptr<RunResults> last_;  // held on after it, so its folder stays while the page may save it
};

}  // namespace paperboat::core
