// A program for a board: written into a folder with the files it includes, built by the target's own commands, sent to
// the board, and kept beside its flow when the flow says so. What the program is made from is nothing to this.
#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>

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
// What the caller writes beside a program, by name: the board's commands have no place for Simplicial's own folder.
using BoardFiles = std::map<std::string, std::string>;
BoardTools board_tools(const toolkit::Target& target, const std::filesystem::path& tools_dir);

// The program, the library's files and `own`, written into `folder`, which is there and empty. `model`: a model is
// behind the program's pins, so Simplicial's file stands in the place of the library's pins' files. Refuses
// "package" for a target whose file names none.
void write_board_folder(const toolkit::Target& target, const std::string& sketch, const BoardFiles& own,
                        const std::filesystem::path& folder, bool model = false);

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

// How far a send is, 0 to 1, from what the sender has printed so far, by the target's description of its bars: the
// bars one after another, each an equal part. 0 where the file says nothing of them.
double sent_of(const toolkit::Target::SendProgress& progress, std::string_view printed);

// Sends a built program to the board at `port`, one that this computer lists as a serial port. Refuses "send". `sent` is
// told how far it is as that grows, for a target whose file says how to read it.
void send_board(const toolkit::Target& target, const BoardTools& tools, const std::filesystem::path& image,
                const std::string& port, const BoardLog& log, std::stop_token stop = {},
                const std::function<void(double)>& sent = {});

// Runs the target's emulator with the program at `image` and the line at `line` (open_line) until `stop`, or until the
// line hangs up. What it said is for the Console if it ends by itself.
void emulate_board(const toolkit::Target& target, const BoardTools& tools, const std::filesystem::path& image,
                   const std::string& line, const BoardLog& log, std::stop_token stop);

// Keep the sketch: writes <beside>/<name>/<name>.ino with the library and `own`, `name` made from the flow's, and
// returns the .ino's path. It writes into no folder but one it wrote, and over no sketch a person has changed since:
// refuses "flow".
std::filesystem::path keep_sketch(const toolkit::Target& target, const std::string& sketch, const BoardFiles& own,
                                  const std::filesystem::path& beside, const std::string& flow_name);

}  // namespace paperboat::core
