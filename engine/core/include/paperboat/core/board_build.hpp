// A program for a board: written into a folder with what it includes, built by the target's own commands, sent to the
// board, and kept beside its flow when the flow says so.
#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <stdexcept>
#include <stop_token>
#include <string>

#include "paperboat/toolkit/target.hpp"

namespace paperboat::core {

// Why it can't be done: one sentence for the person, and the protocol's refused.why.
struct BoardRefusal : std::runtime_error {
  BoardRefusal(std::string why_, const std::string& sentence) : std::runtime_error(sentence), why(std::move(why_)) {}
  std::string why;  // "tools", "size", "build", "send", "flow" or "package"
};

// A tool's lines, for the Console: given only for a command that failed.
using BoardLog = std::function<void(const std::string& line)>;

// The folder of each tool the target calls, <tools_dir>/<name>, where Paperboat's installer puts them. Refuses
// "tools", naming the first that isn't there.
using BoardTools = std::map<std::string, std::filesystem::path>;
BoardTools board_tools(const toolkit::Target& target, const std::filesystem::path& tools_dir);

// The program, the library's files and simplicial_math.h, written into `folder`, which is there and empty.
void write_board_folder(const toolkit::Target& target, const std::string& sketch, const std::filesystem::path& folder);

// The way a program is built: what {optimize} in the target's commands stands for, where its file says.
enum class BoardWay { small, fast };

struct BoardImage {
  std::filesystem::path image;
  std::size_t flash = 0, ram = 0;  // what it takes of the board's, bytes
};

// Builds what write_board_folder wrote into `folder`. Refuses "build" and "size". A stop ends the command under way,
// and the build refuses: the caller, who asked for it, says nothing of that.
BoardImage build_board(const toolkit::Target& target, const BoardTools& tools, const std::filesystem::path& folder,
                       BoardWay way, const BoardLog& log, std::stop_token stop = {});

// Sends a built program to the board at `port`, one that this computer lists as a serial port. Refuses "send".
void send_board(const toolkit::Target& target, const BoardTools& tools, const std::filesystem::path& image,
                const std::string& port, const BoardLog& log, std::stop_token stop = {});

// Keep the sketch: writes <beside>/<name>/<name>.ino with the library and simplicial_math.h, `name` made from the
// flow's, and returns the .ino's path. It writes into no folder but one it wrote, and over no sketch a person has
// changed since: refuses "flow".
std::filesystem::path keep_sketch(const toolkit::Target& target, const std::string& sketch,
                                  const std::filesystem::path& beside, const std::string& flow_name);

}  // namespace paperboat::core
