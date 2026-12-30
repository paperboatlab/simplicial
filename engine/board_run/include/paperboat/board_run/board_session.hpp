// A flow on a board, for one page's connection: the protocol's target.* messages. A run writes the flow as a program,
// builds it, sends it and follows the board, saying what it does in target.state and what the flow shows as any run
// does (run.started, signal, run.finished). An upload leaves the board to run by itself; ending it sends a program that
// does nothing. One such job at a time, on a thread of its own.
#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "paperboat/boards/board_access.hpp"
#include "paperboat/boards/board_link.hpp"
#include "paperboat/core/boards.hpp"

namespace paperboat::core {

// The session's side (BoardsHost) and the computer's: what is plugged in and how a port is opened, where the tools are
// and where the uploads are kept.
struct BoardHost : BoardsHost {
  std::function<std::vector<FoundBoard>()> boards;  // what is plugged in
  std::function<OpenedPort(const std::string& path, std::uint32_t baud)> open;  // at the line's speed
  std::function<OpenedLine()> line = open_line;                                  // an emulated board's
  std::filesystem::path tools;  // <paperboat home>/tools
  std::filesystem::path remembered;  // where the uploads are kept, a JSON file
  // what stands between the person and a board (boards/board_access.hpp); unset: nothing does
  std::function<std::optional<Hindrance>(const FoundBoard&)> in_the_way;
  std::function<std::optional<Hindrance>(const std::vector<FoundBoard>&)> without_port;
  std::function<std::string(const std::string& path)> holder;  // the program that has a port open
};

class BoardSession final : public Boards {
 public:
  explicit BoardSession(BoardHost host);
  ~BoardSession() override;  // stops what runs: a board in a run switches its outputs off
  BoardSession(const BoardSession&) = delete;
  BoardSession& operator=(const BoardSession&) = delete;

  void watch(const std::string& on, const std::string& port) override;
  void start(BoardJob job) override;
  bool cancel() override;
  void stop() override;
  bool busy() const override;
  std::string run() const override;
  bool set(const std::string& node, const std::string& setting, double value) override;
  void key(const std::string& key, bool down) override;
  void control(const std::string& node, double value) override;
  void variables(const json& list) override;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

// Gives the sessions of this program the boards plugged into this computer (set_boards): the program calls it before it
// serves a page.
void use_boards();

}  // namespace paperboat::core
