#include "paperboat/boards/board_build.hpp"

#include "paperboat/boards/board_protocol.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>
#include <vector>

#include "paperboat/core/process.hpp"
#include "paperboat/files/files.hpp"

namespace fs = std::filesystem;
namespace files = paperboat::files;

namespace paperboat::core {

extern const char* const kBoardProtocol;  // board_protocol.h
extern const char* const kPinsLine;       // simplicial_pins_line.cpp

namespace {

constexpr std::string_view kProgram = "program.cpp";
// What every board's library includes for the line, whatever the package brings.
constexpr std::string_view kProtocol = "simplicial_protocol.h";
// In the place of the board's pins, for a model behind them.
constexpr std::string_view kPinsFile = "simplicial_pins_line.cpp";

// The line's header as a program of this board is built with it: what the board's file says of the line comes first.
std::string protocol_of(const toolkit::Target& target) {
  return "#define SBP_BAUD " + std::to_string(target.baud.value_or(sbp::BAUD)) + "\n#define SBP_SIGNALS " +
         std::to_string(target.signals) + "\n" + kBoardProtocol;
}

// At most this many of a failed command's lines go to the Console.
constexpr std::size_t kLines = 200;
// What is kept of a send's output to read its progress from: a few bars of a few dozen marks.
constexpr std::size_t kPrinted = 64 * 1024;

struct Ran {
  int code = 0;
  std::string out;  // what it wrote to stdout
  std::vector<std::string> lines;
};

// `word` with each {name} of `places` filled, in one pass: what a path holds is not read again.
std::string with_places(const std::string& word, const std::map<std::string, std::string>& places) {
  std::string out;
  std::size_t done = 0;
  for (std::size_t from = word.find('{'); from != std::string::npos; from = word.find('{', done)) {
    const std::size_t to = word.find('}', from);
    if (to == std::string::npos) break;
    const auto place = places.find(word.substr(from + 1, to - from - 1));
    out.append(word, done, from - done);
    out += place == places.end() ? word.substr(from, to - from + 1) : place->second;
    done = to + 1;
  }
  return out.append(word, done);
}

Ran run(const std::vector<std::string>& command, const std::map<std::string, std::string>& places,
        const std::vector<std::string>& objects, const fs::path& cwd, std::stop_token stop,
        ProcessOutputCallback on_chunk = nullptr) {
  std::vector<std::string> args;
  for (const std::string& word : command) {
    if (word == "{objects}")  // alone: each is an argument of its own
      args.insert(args.end(), objects.begin(), objects.end());
    else args.push_back(with_places(word, places));
  }
  Ran ran;
  ran.code = ProcessRunner::run_stream(
      args, cwd, {},
      [&](std::string_view stream, std::string_view line) {
        if (stream == "stdout") ran.out.append(line).push_back('\n');
        if (ran.lines.size() < kLines) ran.lines.emplace_back(line);
      },
      stop, /*background=*/true, std::move(on_chunk));
  return ran;
}

void say(const Ran& ran, const BoardLog& log) {
  if (log)
    for (const std::string& line : ran.lines) log(line);
}

std::string text_of(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

bool write_text(const fs::path& path, std::string_view text) {
  std::ofstream out(path, std::ios::binary);
  out << text;
  out.close();
  return !out.fail();
}

// The files of the package's library: what a program is built with, and what a kept sketch holds.
std::vector<fs::path> library_of(const toolkit::Target& target) {
  const fs::path folder = target.dir / target.library.folder;
  std::vector<fs::path> out;
  std::error_code ec;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
    if (it->is_regular_file(ec) && !it->path().filename().string().starts_with('.')) out.push_back(it->path());
  std::ranges::sort(out);
  if (out.empty() || (!target.library.main.empty() && !fs::is_regular_file(folder / target.library.main, ec)))
    throw BoardRefusal("package", "the package of the " + target.short_name + " lacks its library: install it again");
  return out;
}

// A flow's name as a sketch's folder and file are named: letters, digits, _ and -, at most 63, no - at its start.
std::string sketch_name(const std::string& flow_name) {
  std::string name = flow_name.substr(0, 63);
  for (char& c : name)
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) c = '_';
  if (name.empty()) return "sketch";
  if (name.front() == '-') name.front() = '_';
  return name;
}

// FNV-1a, 64 bit: whether a sketch is still what was written.
std::string hash_of(std::string_view text) {
  std::uint64_t hash = 14695981039346656037ULL;
  for (const char c : text) hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ULL;
  char out[17];
  std::snprintf(out, sizeof out, "%016llx", static_cast<unsigned long long>(hash));
  return out;
}

constexpr std::string_view kKept = "// Kept by Simplicial, which writes this file again while nobody changes it. ";

// Whether `text` is a sketch this wrote and nobody has changed since. The app of another system may have ended its
// lines otherwise.
bool unchanged(std::string text) {
  std::erase(text, '\r');
  if (!text.starts_with(kKept)) return false;
  const std::size_t end = text.find('\n');
  return end != std::string::npos && text.substr(kKept.size(), end - kKept.size()) == hash_of(text.substr(end + 1));
}

}  // namespace

BoardTools board_tools(const toolkit::Target& target, const fs::path& tools_dir) {
  BoardTools out;
  for (const std::string& name : target.tools) {
    std::error_code ec;
    if (!fs::is_directory(tools_dir / name, ec))
      throw BoardRefusal("tools", "the " + target.short_name + " needs " + name + ", which isn't installed here");
    out.emplace(name, tools_dir / name);
  }
  return out;
}

void write_board_folder(const toolkit::Target& target, const std::string& sketch, const BoardFiles& own,
                        const fs::path& folder, bool model) {
  const std::vector<fs::path> library = library_of(target);
  const std::vector<std::string>& pins = target.library.pins;
  if (model && pins.empty())
    throw BoardRefusal("package",
                       "the package of the " + target.short_name + " can't run a model behind its pins: update it");
  std::error_code ec;
  for (const fs::path& file : library) {
    if (model && std::ranges::find(pins, file.filename().string()) != pins.end()) continue;
    fs::copy_file(file, folder / file.filename(), ec);
    if (ec) throw BoardRefusal("build", "the program couldn't be written: " + ec.message());
  }
  bool written = write_text(folder / kProgram, sketch) && write_text(folder / kProtocol, protocol_of(target)) &&
                 (!model || write_text(folder / kPinsFile, kPinsLine));
  for (const auto& [name, text] : own) written = written && write_text(folder / name, text);
  if (!written) throw BoardRefusal("build", "the program couldn't be written: is the disk full?");
}

BoardImage build_board(const toolkit::Target& target, const BoardTools& tools, const fs::path& folder, BoardWay way,
                       const BoardLog& log, std::stop_token stop) {
  std::map<std::string, std::string> places = {
      {"optimize", way == BoardWay::fast ? target.optimize.fast : target.optimize.small},
      {"library", folder.string()},
      {"archive", (folder / "board.a").string()},
      {"elf", (folder / "program.elf").string()},
      {"image", (folder / "program.hex").string()}};
  for (const auto& [name, at] : tools) places[name] = at.string();

  const std::string no_build = "the program couldn't be built for the " + target.short_name + ": see the Console";
  const std::string too_big = "the program is too big for the " + target.short_name + ": ";
  const auto step = [&](const std::vector<std::string>& command, const std::vector<std::string>& objects) {
    if (stop.stop_requested()) throw BoardRefusal("build", "the build was stopped");
    const Ran ran = run(command, places, objects, folder, stop);
    if (ran.code == 0) return ran;
    say(ran, log);
    // past the chip's own end, which is beyond the room its bootloader leaves, the linker stops first
    if (std::ranges::any_of(ran.lines, [](const std::string& l) { return l.find("overflowed by") != l.npos; }))
      throw BoardRefusal("size", too_big + "it has " + std::to_string(target.flash) + " bytes for a program and " +
                                     std::to_string(target.ram) + " of memory");
    throw BoardRefusal("build", no_build);
  };

  std::vector<fs::path> sources;
  for (const fs::directory_entry& entry : fs::directory_iterator(folder))
    if (entry.path().extension() == ".cpp") sources.push_back(entry.path());
  std::ranges::sort(sources);
  std::vector<std::string> archived, linked;
  for (const fs::path& source : sources) {
    const std::string object = fs::path(source).replace_extension(".o").string();
    places["source"] = source.string();
    places["object"] = object;
    step(target.commands.compile, {});
    const std::string name = source.filename().string();
    // not from the archive: nothing would take the file that stands for the pins out of it for a core that only asks
    // whether its functions are there
    (name == kProgram || name == target.library.main || name == kPinsFile ? linked : archived).push_back(object);
  }
  step(target.commands.archive, archived);
  step(target.commands.link, linked);
  step(target.commands.image, {});

  // as GNU's size says it: text, data and bss under a line of their names
  std::istringstream size(step(target.commands.size, {}).out);
  std::string names;
  std::size_t text = 0, data = 0, bss = 0;
  if (!std::getline(size, names) || !(size >> text >> data >> bss))
    throw BoardRefusal("build", "the program was built, but its size couldn't be read");
  BoardImage image{.image = folder / "program.hex", .flash = text + data, .ram = data + bss};
  if (image.flash > target.flash || image.ram > target.ram)
    throw BoardRefusal("size", too_big + std::to_string(image.flash) + " of its " + std::to_string(target.flash) +
                                   " bytes of program, " + std::to_string(image.ram) + " of its " +
                                   std::to_string(target.ram) + " bytes of memory");
  return image;
}

double sent_of(const toolkit::Target::SendProgress& progress, std::string_view printed) {
  if (progress.bars.empty() || progress.mark.empty() || progress.full == 0) return 0;
  double done = 0;
  std::size_t from = 0;
  for (std::size_t i = 0; i < progress.bars.size(); ++i) {
    std::size_t at = printed.find(progress.bars[i], from);
    if (at == std::string_view::npos) break;
    at += progress.bars[i].size();
    while (at < printed.size() && printed[at] == ' ') ++at;
    std::size_t marks = 0;
    for (; printed.substr(at).starts_with(progress.mark); at += progress.mark.size()) ++marks;
    done = (static_cast<double>(i) +
            static_cast<double>(std::min(marks, progress.full)) / static_cast<double>(progress.full)) /
           static_cast<double>(progress.bars.size());
    from = at;
  }
  return done;
}

void send_board(const toolkit::Target& target, const BoardTools& tools, const fs::path& image, const std::string& port,
                const BoardLog& log, std::stop_token stop, const std::function<void(double)>& sent) {
  std::map<std::string, std::string> places = {{"image", image.string()}, {"port", port}};
  for (const auto& [name, at] : tools) places[name] = at.string();
  std::array<std::string, 2> printed;  // stdout, stderr: a sender draws its bars on one of them
  double told = 0;
  ProcessOutputCallback progress;
  if (sent && !target.send_progress.bars.empty())
    progress = [&](std::string_view stream, std::string_view chunk) {
      std::string& so_far = printed[stream == "stderr" ? 1 : 0];
      if (so_far.size() < kPrinted) so_far.append(chunk);
      const double done = sent_of(target.send_progress, so_far);
      if (done > told) sent(told = done);
    };
  const Ran ran = run(target.commands.send, places, {}, image.parent_path(), stop, std::move(progress));
  if (ran.code == 0) return;
  say(ran, log);
  throw BoardRefusal("send",
                     "the program couldn't be sent to the " + target.short_name + " at " + port + ": see the Console");
}

void emulate_board(const toolkit::Target& target, const BoardTools& tools, const fs::path& image,
                   const std::string& line, const BoardLog& log, std::stop_token stop) {
  std::map<std::string, std::string> places = {{"image", image.string()}, {"line", line}};
  for (const auto& [name, at] : tools) places[name] = at.string();
  const Ran ran = run(target.commands.emulate, places, {}, image.parent_path(), stop);
  if (!stop.stop_requested()) say(ran, log);
}

fs::path keep_sketch(const toolkit::Target& target, const std::string& sketch, const BoardFiles& own,
                     const fs::path& beside, const std::string& flow_name) {
  const std::vector<fs::path> library = library_of(target);
  const std::string name = sketch_name(flow_name), file = name + ".ino";
  const std::string turn_off = ": rename it, or turn Keep the sketch off";
  try {
    const files::Beneath folder = files::Beneath::under(beside, name);
    const files::Beneath ino = folder.in(file);
    using What = files::Beneath::What;
    if (const What there = folder.what(); there == What::nothing) {
      folder.make_folder();
    } else if (there != What::folder || (ino.what() == What::nothing && !folder.list().empty()) ||
               (ino.what() != What::nothing && ino.what() != What::file)) {
      throw BoardRefusal("flow", name + " beside the flow isn't a sketch Simplicial wrote" + turn_off);
    } else if (ino.what() == What::file && !unchanged(ino.whole())) {
      throw BoardRefusal("flow", name + "/" + file + " isn't as Simplicial wrote it" + turn_off);
    }
    for (const fs::path& from : library) folder.in(from.filename().string()).put(text_of(from));
    folder.in(std::string(kProtocol)).put(protocol_of(target));
    for (const auto& [own_name, text] : own) folder.in(own_name).put(text);
    ino.put(std::string(kKept) + hash_of(sketch) + "\n" + sketch);
    return ino.at();
  } catch (const files::Error& e) {
    throw BoardRefusal("flow", std::string("the sketch couldn't be kept: ") + e.what());
  } catch (const fs::filesystem_error& e) {
    throw BoardRefusal("flow", "the sketch couldn't be kept: " + e.code().message());
  }
}

}  // namespace paperboat::core
