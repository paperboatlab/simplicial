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
#include <functional>
#include <map>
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
  // The board has the pins of the tests' rig, and its library a file that touches them: a run can have a model behind.
  bool rig_pins = false;
  // The board's file names an emulator of its chip, which runs until it is told to end. `tools/broken` ends it at once.
  bool emulator = false;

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
    // it says it has started once it can say that it ended
    tool("rover-emu/bin/rover-emu", R"(#!/bin/sh
tools="$(dirname "$0")/../.."
[ -e "$tools/broken" ] && { echo "rover-emu: no such chip" >&2; exit 1; }
trap 'echo "rover-emu ended" >> "$tools/log"; exit 0' TERM
echo "rover-emu $*" >> "$tools/log"
while :; do sleep 0.05; done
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
    std::string text = more + kRover;
    if (emulator) {  // kRover ends in its [commands]
      text += "emulate = [\"{rover-emu}/bin/rover-emu\", \"{image}\", \"{line}\"]\n";
      text.insert(text.find("tools = [") + 9, "\"rover-emu\", ");
    }
    if (rig_pins) {
      const std::string main = "main = \"simplicial_main.cpp\"\n";
      text.insert(text.find(main) + main.size(), "pins = [\"simplicial_pins.cpp\"]\n");
      text += "[pins]\nanalog = [\"A0\"]\ndigital = [\"D2\", \"D3\", \"D9\"]\npwm = [\"D9\"]\ninterrupt = [\"D2\"]\n";
      write(package / "board" / "simplicial_pins.cpp", "// the pins\n");
    }
    return paperboat::toolkit::read_target(text, "blocks-for-rover", "mk2", package);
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
  std::uint8_t line = sbp::VERSION;  // the version of the line its library was written for
  std::vector<std::pair<int, float>> sets;
  std::set<std::uint32_t> lost;  // the steps whose signals the line had no room for
  int signals_sent = 0, stops = 0;
  // A program with a model behind its pins: what it makes of what they read, by their names.
  struct Step {
    std::vector<float> written, signals;
  };
  std::function<Step(const std::map<std::string, float>&)> program_step;
  bool says_pins = true;  // its library has the lines for a model behind the pins
  std::vector<std::uint32_t> pin_steps;  // the step of each set of values that came
  std::vector<std::uint8_t> pin_flags;  // and its flags
  std::map<std::string, float> pins_came;  // the last values
  std::uint32_t ends_at = 0;  // not 0: the board stops by itself in place of answering this step
  // Not 0: it starts slowly. The first values it is sent wait in its buffer, this many, and from then on it answers what
  // came in the order it came, one a read and `apart` from one another, so what it says is that far behind.
  std::size_t starts_after = 0;
  std::chrono::milliseconds apart{0};
  bool up = false;
  std::chrono::steady_clock::time_point answered_at{};
  std::deque<std::vector<std::uint8_t>> answers;
  void answer(const std::vector<std::uint8_t>& body) {
    if (starts_after) answers.push_back(body);
    else say(body);
  }

  std::string program_text() const { return text_of(sketch); }
  std::uint32_t program() const {
    const std::string s = program_text();
    const auto at = s.find("PROGRAM = 0x");
    return at == std::string::npos ? 0 : static_cast<std::uint32_t>(std::stoul(s.substr(at + 12, 8), nullptr, 16));
  }
  // The pins a program with a model behind them reads, and those it writes, from its table:
  // simplicial_pins[] = {n, reads…, m, writes…}. Both empty: a program of the real pins.
  std::pair<std::vector<std::string>, std::vector<std::string>> table() const {
    const std::string s = program_text();
    const std::string head = "simplicial_pins[] = {";
    auto at = s.find(head);
    if (at == std::string::npos) return {};
    at += head.size();
    std::istringstream list(s.substr(at, s.find('}', at) - at));
    std::vector<std::string> words;
    for (std::string word; std::getline(list, word, ',');) words.push_back(word.substr(word.find_first_not_of(' ')));
    std::pair<std::vector<std::string>, std::vector<std::string>> pins;
    std::size_t i = 0;
    for (auto* side : {&pins.first, &pins.second})
      for (std::size_t n = std::stoul(words.at(i++)); n; --n) side->push_back(words.at(i++));
    return pins;
  }
  bool model() const { return program_text().find("simplicial_pins[] = {") != std::string::npos; }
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
    for (const std::uint8_t b :
         {static_cast<std::uint8_t>((running ? sbp::FLAG_STEPPING : 0) | (says_pins && model() ? sbp::FLAG_PINS : 0)),
          std::uint8_t{sbp::RUNNING}, std::uint8_t{0}, static_cast<std::uint8_t>(signals())})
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
  void take_pins(const std::uint8_t* body) {
    std::uint32_t k = 0;
    std::memcpy(&k, body + 1, 4);
    pin_steps.push_back(k);
    pin_flags.push_back(body[5]);
    const auto [reads, writes] = table();
    for (std::size_t i = 0; i < reads.size(); ++i) std::memcpy(&pins_came[reads[i]], body + 6 + 4 * i, 4);
    if (ends_at && k >= ends_at) {
      running = false;
      std::vector<std::uint8_t> stopped = {sbp::STOPPED, sbp::LATE};
      put32(stopped, k);
      say(stopped);
      return;
    }
    const Step made = program_step(pins_came);
    std::vector<std::uint8_t> answer = {sbp::OUTS};
    put32(answer, k);
    answer.insert(answer.end(), {0, 0, 200, 0, 0, 0});  // late, µs, waited
    for (const auto* side : {&made.written, &made.signals})
      for (const float v : *side) {
        std::uint32_t bits;
        std::memcpy(&bits, &v, 4);
        put32(answer, bits);
      }
    this->answer(answer);
  }
  void take(const std::uint8_t* body) {
    if (body[0] == sbp::PINS) take_pins(body);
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
      answer({sbp::ACK, body[1]});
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
  sbp::Reader<256> reader;
  explicit Port(std::shared_ptr<Board> b) : board(std::move(b)) {
    std::lock_guard lock(board->mutex);
    ++board->opens;
    board->out.clear();
    board->running = false;
    board->up = false;  // it starts again
    board->answers.clear();
    board->hello();
  }
  int read(std::uint8_t* to, int n, std::chrono::milliseconds wait) override {
    std::this_thread::sleep_for(std::min(wait, std::chrono::milliseconds(2)));
    std::lock_guard lock(board->mutex);
    if (board->gone) return -1;
    if (board->running && board->out.empty() && !board->model()) board->frame();
    board->up = board->up || (board->starts_after && board->answers.size() >= board->starts_after);
    const auto now = std::chrono::steady_clock::now();
    if (board->up && board->out.empty() && !board->answers.empty() && now - board->answered_at >= board->apart) {
      board->say(board->answers.front());
      board->answers.pop_front();
      board->answered_at = now;
    }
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
