// A flow on a board, for one page's connection: the protocol's target.* messages. A run writes the flow as a program,
// builds it, sends it and follows the board, saying what it does in target.state and what the flow shows as any run
// does (run.started, signal, run.finished). An upload leaves the board to run by itself; ending it sends a program that
// does nothing. One such job at a time, on a thread of its own.
#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "paperboat/boards/board_link.hpp"
#include "paperboat/core/run.hpp"
#include "paperboat/toolkit/target.hpp"

namespace paperboat::core {

// What a board session needs of the station and the computer it is on.
struct BoardHost {
  std::function<void(const json&)> emit;  // to the page
  std::function<void(const std::string& level, const std::string& text)> log;  // to its Console
  std::function<std::vector<toolkit::Target>()> targets;  // those of the installed packages
  std::function<std::vector<FoundBoard>()> boards;  // what is plugged in
  std::function<OpenedPort(const std::string& path)> open;
  std::filesystem::path tools;  // <paperboat home>/tools
  std::filesystem::path remembered;  // where the uploads are kept, a JSON file
  std::function<std::shared_ptr<void>()> counted;  // held by each job from its start until it is over
  std::function<std::shared_ptr<void>()> sending;  // held while a program is being sent: nothing may cut that off
};

struct BoardJob {
  enum class Kind { run, upload, end };
  Kind kind = Kind::run;
  std::string on;  // the target's id
  std::string port;  // the Port setting; empty: the board that is found by itself
  json graph, station, variables;  // as graph.run has them
  RunSettings settings;
  std::string id;  // the run's, for run.started
  std::string name;  // the flow's, for the program's first line and the kept sketch
  std::filesystem::path beside;  // the flow's folder; empty: the flow is in no file
  const Station* spec = nullptr;  // null: this station can't write a program
};

class BoardSession {
 public:
  explicit BoardSession(BoardHost host);
  ~BoardSession();  // stops what runs: a board in a run switches its outputs off
  BoardSession(const BoardSession&) = delete;
  BoardSession& operator=(const BoardSession&) = delete;

  // target.watch: says how the board stands now, and again whenever that changes. `on` empty: watches nothing.
  void watch(const std::string& on, const std::string& port);
  // A new job takes the place of the one under way.
  void start(BoardJob job);
  // What is under way stops; a send under way finishes first. False: nothing was.
  bool cancel();
  // As cancel, and waits until it has ended: what it says then comes before whatever the caller says.
  void stop();
  bool busy() const;
  std::string run() const;  // the id of the run that follows a board, else ""
  // A number of a block changed while a run follows the board: false when the program has no such value.
  bool set(const std::string& node, const std::string& setting, double value);
  // The flow's variables changed while a run follows the board: its tunable ones, and what follows from them, go to the
  // board where the program has a value for them.
  void variables(const json& list);

 private:
  struct State;
  std::unique_ptr<State> state_;
};

}  // namespace paperboat::core
