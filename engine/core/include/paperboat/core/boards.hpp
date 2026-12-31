// What a session asks of the boards, for the page's target.*: a flow run or uploaded on a board plugged into this
// computer. Core and the run core know no board: a program that serves pages gives sessions one
// (paperboat::board_run's use_boards()), and without it a flow for a board is refused.
#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "paperboat/core/run.hpp"
#include "paperboat/toolkit/target.hpp"

namespace paperboat::core {

class Page;

// One run, upload or end of a board's program.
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
  Page* page = nullptr;  // runs the model of a run with one behind the pins
  json confirmed;  // an upload's: each control's value as the person saw it, {block: number}; null: none
};

// What the boards need of the session they are asked by.
struct BoardsHost {
  std::function<void(const json&)> emit;  // to the page
  std::function<void(const std::string& level, const std::string& text)> log;  // to its Console
  std::function<std::vector<toolkit::Target>()> targets;  // those of the installed packages
  std::function<std::shared_ptr<void>()> counted;  // held by each job from its start until it is over
  std::function<std::shared_ptr<void>()> sending;  // held while a program is being sent: nothing may cut that off
  // A run's program is written: the settings its results keep, which may not be those asked. Before its run.started.
  std::function<void(const std::string& run, json settings)> written;
};

// The boards of one session: one job at a time.
class Boards {
 public:
  virtual ~Boards() = default;
  // target.watch: says how the board stands now, and again whenever that changes. `on` empty: watches nothing.
  virtual void watch(const std::string& on, const std::string& port) = 0;
  // A new job takes the place of the one under way.
  virtual void start(BoardJob job) = 0;
  // What is under way stops; a send under way finishes first. False: nothing was.
  virtual bool cancel() = 0;
  // As cancel, and waits until it has ended: what it says then comes before whatever the caller says.
  virtual void stop() = 0;
  virtual bool busy() const = 0;
  virtual std::string run() const = 0;  // the id of the run that follows a board, else ""
  // A number of a block changed while a run follows the board: false when the program has no such value.
  virtual bool set(const std::string& node, const std::string& setting, double value) = 0;
  // What a person does in the app for a run on a board (the protocol's input): a key goes down or up, or a control of
  // the Board is given a number. The blocks that read it say what the board is to have. Nothing without such a job.
  virtual void key(const std::string& key, bool down) = 0;
  virtual void control(const std::string& node, double value) = 0;
  // The flow's variables changed while a run follows the board: its tunable ones, and what follows from them, go to the
  // board where the program has a value for them.
  virtual void variables(const json& list) = 0;
};

using MakeBoards = std::function<std::unique_ptr<Boards>(BoardsHost)>;
// The boards that the sessions of this process ask from now on. Call it before the first page is served.
void set_boards(MakeBoards make);

}  // namespace paperboat::core
