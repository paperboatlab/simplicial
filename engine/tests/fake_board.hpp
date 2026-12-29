// A board that isn't there, for the tests: the package that declares it, tools that are scripts, and a port that
// speaks the line as the board's library does.
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "paperboat/boards/board_link.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/toolkit/target.hpp"

namespace fake_board {

namespace core = paperboat::core;
namespace fs = std::filesystem;

inline const std::string kRover = R"(
name = "Rover Mk2"
short = "Mk2"
usb = ["1209:0001"]
flash = 32256
ram = 2048
signals = 28
tools = ["rover-gcc", "rover-send"]

[step]
min = 0.001
max = 60.0
unit = 0.001

[optimize]
small = "-Os"
fast = "-O3"

[library]
folder = "board"
main = "simplicial_main.cpp"

[send_progress]
bars = ["Writing |", "Reading |"]
mark = "#"
full = 4

[commands]
compile = ["{rover-gcc}/bin/rover-g++", "{optimize}", "-I{library}", "-c", "{source}", "-o", "{object}"]
archive = ["{rover-gcc}/bin/rover-gcc-ar", "rcs", "{archive}", "{objects}"]
link = ["{rover-gcc}/bin/rover-g++", "{optimize}", "{objects}", "{archive}", "-o", "{elf}"]
image = ["{rover-gcc}/bin/rover-objcopy", "-O", "ihex", "{elf}", "{image}"]
size = ["{rover-gcc}/bin/rover-size", "{elf}"]
send = ["{rover-send}/bin/rover-send", "-P", "{port}", "-U", "flash:w:{image}:i"]
)";

inline std::string text_of(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

inline void write(const fs::path& path, const std::string& text) {
  fs::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary) << text;
}

// A package of one board, its tools, and places to build and to keep, all in a folder that goes with this.
struct Package {
  fs::path root = paperboat::platform::new_temp_dir("pb-fake-board-");
  fs::path package = root / "package", tools = root / "tools", folder = root / "build", flows = root / "flows";
  std::string more;  // lines of the board's file that stand before kRover's

  Package() {
    fs::create_directories(folder);
    fs::create_directories(flows);
    write(package / "board" / "simplicial.h", "#pragma once\n");
    write(package / "board" / "simplicial_core.cpp", "// the timer\n");
    write(package / "board" / "simplicial_main.cpp", "// main\n");
    // Each says what it was given in tools/log, beside the folders of the tools. The compiler keeps the program it was
    // last given; `FAIL_HERE` and `HUGE_HERE` in it fail the build.
    const std::string head =
        "#!/bin/sh\ntools=\"$(dirname \"$0\")/../..\"\necho \"$(basename \"$0\") $*\" >> \"$tools/log\"\n";
    tool("rover-gcc/bin/rover-g++", head + R"(prev=; out=; source=
for a in "$@"; do
  [ "$prev" = -o ] && out="$a"
  [ "$prev" = -c ] && source="$a"
  prev="$a"
done
case "$source" in */program.cpp) cp "$source" "$tools/program.cpp" ;; esac
if [ -n "$source" ] && grep -q FAIL_HERE "$source"; then echo "program.cpp:2: error: no such thing" >&2; exit 1; fi
if [ -n "$source" ] && grep -q HUGE_HERE "$source"; then echo "ld: region 'text' overflowed by 4 bytes" >&2; exit 1; fi
: > "$out"
)");
    tool("rover-gcc/bin/rover-gcc-ar", head + ": > \"$2\"\n");
    tool("rover-gcc/bin/rover-objcopy", head + "for a; do last=\"$a\"; done\n: > \"$last\"\n");
    tool("rover-gcc/bin/rover-size",
         head + "echo '   text\t   data\t    bss\t    dec\t    hex\tfilename'\ncat \"$tools/sizes\"\n");
    tool("rover-send/bin/rover-send", head + R"(echo "rover-send: writing" >&2
[ -e "$tools/unplugged" ] && { echo "rover-send: ser_open(): can't open device" >&2; exit 1; }
[ -e "$tools/bars" ] && for bar in Writing Reading; do
  printf '%s | ' "$bar" >&2
  for mark in 1 2 3 4; do printf '#' >&2; sleep 0.05; done
  printf ' | 100%%\n' >&2
done
exit 0
)");
    sizes(1000, 20, 300);
  }
  ~Package() {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
  Package(const Package&) = delete;
  Package& operator=(const Package&) = delete;

  paperboat::toolkit::Target target() const {
    return paperboat::toolkit::read_target(more + kRover, "blocks-for-rover", "mk2", package);
  }
  void tool(const std::string& path, const std::string& script) {
    write(tools / path, script);
    fs::permissions(tools / path, fs::perms::owner_all);
  }
  void sizes(int text, int data, int bss) {
    write(tools / "sizes", std::to_string(text) + "\t" + std::to_string(data) + "\t" + std::to_string(bss) + "\n");
  }
  // What the tools were given, a line a call.
  std::vector<std::string> calls() const {
    std::istringstream in(text_of(tools / "log"));
    std::vector<std::string> out;
    for (std::string line; std::getline(in, line);) out.push_back(line);
    return out;
  }
};

// The board's side of the line. It says hello when its port opens (as many boards restart), steps once a read while it
// runs, and reports the program it finds in the sketch the compiler was last given.
struct Board {
  fs::path sketch;  // tools/program.cpp
  std::mutex mutex;
  std::deque<std::uint8_t> out;
  int every = 0, opens = 0, goes = 0;
  std::uint32_t step = 0;
  bool running = false, gone = false;
  std::uint16_t late = 0;
  std::uint8_t stops_by_itself = sbp::RUNNING;  // not RUNNING: at the third signals, why
  std::uint8_t line = sbp::VERSION;             // the version of the line its library was written for
  std::vector<std::pair<int, float>> sets;
  std::set<std::uint32_t> lost;  // the steps whose signals the line had no room for
  int signals_sent = 0, stops = 0;

  std::string program_text() const { return text_of(sketch); }
  std::uint32_t program() const {
    const std::string s = program_text();
    const auto at = s.find("PROGRAM = 0x");
    return at == std::string::npos ? 0 : static_cast<std::uint32_t>(std::stoul(s.substr(at + 12, 8), nullptr, 16));
  }
  int signals() const {  // computer.begin(PROGRAM, VALUES, n, SIGNALS, m…
    const std::string s = program_text();
    const auto at = s.find("computer.begin(PROGRAM, ");
    const auto m = s.find("SIGNALS, ", at);
    return m == std::string::npos ? 0 : std::stoi(s.substr(m + 9));
  }
  void say(const std::vector<std::uint8_t>& body) {
    std::vector<std::uint8_t> wire(sbp::frame_size(static_cast<std::uint16_t>(body.size())));
    wire.resize(sbp::frame(body.data(), static_cast<std::uint16_t>(body.size()), wire.data()));
    out.insert(out.end(), wire.begin(), wire.end());
  }
  static void put32(std::vector<std::uint8_t>& body, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) body.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
  }
  void hello() {
    std::vector<std::uint8_t> body = {sbp::HELLO, line};
    put32(body, program());
    put32(body, 0);
    put32(body, 0);
    for (const std::uint8_t b : {static_cast<std::uint8_t>(running ? sbp::FLAG_STEPPING : 0),
                                 std::uint8_t{sbp::RUNNING}, std::uint8_t{0}, std::uint8_t{0}})
      body.push_back(b);
    say(body);
  }
  // As after its reset button, or a supply that dipped: not stepping, and it says so until it is told to go.
  void restart() {
    running = false;
    hello();
  }
  void frame() {
    std::vector<std::uint8_t> body = {sbp::SIGNALS};
    put32(body, step);
    body.push_back(static_cast<std::uint8_t>(late & 0xFF));
    body.push_back(static_cast<std::uint8_t>(late >> 8));
    body.push_back(200);  // µs
    body.push_back(0);
    for (int i = 0; i < signals(); ++i) {
      const float v = static_cast<float>(i) + 0.5f;
      std::uint32_t bits;
      std::memcpy(&bits, &v, 4);
      put32(body, bits);
    }
    if (!lost.contains(step)) say(body);
    step += static_cast<std::uint32_t>(every);
    if (++signals_sent == 3 && stops_by_itself != sbp::RUNNING) {
      running = false;
      std::vector<std::uint8_t> stopped = {sbp::STOPPED, stops_by_itself};
      put32(stopped, step);
      say(stopped);
    }
  }
  void take(const std::uint8_t* body) {
    if (body[0] == sbp::ASK) hello();
    if (body[0] == sbp::GO) {
      ++goes;
      every = body[1];
      if (!running) step = 0, signals_sent = 0;
      running = true;
    }
    if (body[0] == sbp::SET) {
      float v;
      std::memcpy(&v, body + 3, 4);
      sets.emplace_back(body[2], v);
      say({sbp::ACK, body[1]});
    }
    if (body[0] == sbp::STOP) {
      running = false;
      ++stops;
      std::vector<std::uint8_t> stopped = {sbp::STOPPED, sbp::BY_COMPUTER};
      put32(stopped, step);
      say(stopped);
    }
  }
};

struct Port final : core::BoardPort {
  std::shared_ptr<Board> board;
  sbp::Reader<64> reader;
  explicit Port(std::shared_ptr<Board> b) : board(std::move(b)) {
    std::lock_guard lock(board->mutex);
    ++board->opens;
    board->out.clear();
    board->running = false;
    board->hello();
  }
  int read(std::uint8_t* to, int n, std::chrono::milliseconds wait) override {
    std::this_thread::sleep_for(std::min(wait, std::chrono::milliseconds(2)));
    std::lock_guard lock(board->mutex);
    if (board->gone) return -1;
    if (board->running && board->out.empty()) board->frame();
    int got = 0;
    while (got < n && !board->out.empty()) {
      to[got++] = board->out.front();
      board->out.pop_front();
    }
    return got;
  }
  bool write(const std::uint8_t* data, int n) override {
    std::lock_guard lock(board->mutex);
    if (board->gone) return false;
    for (int i = 0; i < n; ++i)
      if (reader.feed(data[i])) board->take(reader.body);
    return true;
  }
};

}  // namespace fake_board
