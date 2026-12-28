#include "paperboat/board_run/board_results.hpp"

#include <exception>
#include <utility>

namespace paperboat::core {

BoardResults::BoardResults(std::function<void(const json&)> emit, std::function<void(const std::string&)> warn)
    : emit_(std::move(emit)), warn_(std::move(warn)) {}

void BoardResults::next(ResultsStart start, const BoardJob& job) {
  if (!job.spec) return;  // no program can be written: the job is refused before a run starts
  start.run = job.id;
  start.settings = settings_json(on_board(job.settings, job.spec->run));
  // the file says which board computed it; a board keeps real time, and has nothing between its steps
  start.settings["on"] = job.on;
  start.settings["speed"] = 1;
  start.settings.erase("refine");
  start.settings.erase("output_step");
  start.guaranteed = false;
  std::lock_guard lock(mutex_);
  next_ = std::move(start);
}

void BoardResults::says(const json& message) {
  const std::string type = message.value("type", "");
  if (type == "run.started") {
    std::optional<ResultsStart> start;
    {
      std::lock_guard lock(mutex_);
      if (next_ && next_->run == message.value("run", "")) start = std::exchange(next_, std::nullopt);
    }
    going_.reset();
    try {
      if (start) going_ = std::make_shared<RunResults>(std::move(*start));
    } catch (const std::exception& err) {
      warn_(std::string("this run's results are not kept: ") + err.what());
    }
    last_ = going_;
  } else if ((type == "signal" || type == "run.finished") && going_) {
    going_->add(message);  // a sample the board left out is no row at its time: nothing stands in for it
    if (type == "run.finished") {
      json said = message;
      if (!going_->error().empty()) warn_("this run's results are not kept: " + going_->error());
      if (going_->finished()) said["results"] = going_->summary();
      going_.reset();
      return emit_(said);
    }
  }
  emit_(message);
}

}  // namespace paperboat::core
