// A board's program: written into a folder with what it includes, built and sent by the target's commands, and kept
// beside its flow. The tools here are scripts that say what they were given.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "paperboat/core/board_build.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/toolkit/target.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
namespace fs = std::filesystem;
using Catch::Matchers::ContainsSubstring;

namespace {

const std::string kUno = R"(
name = "Arduino Uno R3"
short = "Uno R3"
usb = ["2341:0043"]
flash = 32256
ram = 2048
signals = 28
tools = ["avr-gcc", "avrdude"]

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

[commands]
compile = ["{avr-gcc}/bin/avr-g++", "{optimize}", "-I{library}", "-c", "{source}", "-o", "{object}"]
archive = ["{avr-gcc}/bin/avr-gcc-ar", "rcs", "{archive}", "{objects}"]
link = ["{avr-gcc}/bin/avr-g++", "{optimize}", "{objects}", "{archive}", "-o", "{elf}"]
image = ["{avr-gcc}/bin/avr-objcopy", "-O", "ihex", "{elf}", "{image}"]
size = ["{avr-gcc}/bin/avr-size", "{elf}"]
send = ["{avrdude}/bin/avrdude", "-P", "{port}", "-U", "flash:w:{image}:i"]
)";

std::string text_of(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

void write(const fs::path& path, const std::string& text) {
  fs::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary) << text;
}

// A package of one board, its tools, and a place to build and to keep, all in a folder that goes with it.
struct Board {
  fs::path root = paperboat::platform::new_temp_dir("pb-board-test-");
  fs::path package = root / "package", tools = root / "tools", folder = root / "build", flows = root / "flows";
  tk::Target target = tk::read_target(kUno, "blocks-for-arduino", "uno-r3", package);
  std::vector<std::string> said;
  core::BoardLog log = [this](const std::string& line) { said.push_back(line); };

  Board() {
    fs::create_directories(folder);
    fs::create_directories(flows);
    write(package / "board" / "simplicial.h", "#pragma once\n");
    write(package / "board" / "simplicial_core.cpp", "// the timer\n");
    write(package / "board" / "simplicial_main.cpp", "// main\n");
    // Each says what it was given in tools/log, beside the folders of the tools.
    const std::string head =
        "#!/bin/sh\ntools=\"$(dirname \"$0\")/../..\"\necho \"$(basename \"$0\") $*\" >> \"$tools/log\"\n";
    tool("avr-gcc/bin/avr-g++", head + R"(prev=; out=; source=
for a in "$@"; do
  [ "$prev" = -o ] && out="$a"
  [ "$prev" = -c ] && source="$a"
  prev="$a"
done
if [ -n "$source" ] && grep -q FAIL_HERE "$source"; then echo "program.cpp:2: error: no such thing" >&2; exit 1; fi
if [ -n "$source" ] && grep -q HUGE_HERE "$source"; then echo "ld: region 'text' overflowed by 4 bytes" >&2; exit 1; fi
: > "$out"
)");
    tool("avr-gcc/bin/avr-gcc-ar", head + ": > \"$2\"\n");
    tool("avr-gcc/bin/avr-objcopy", head + "for a; do last=\"$a\"; done\n: > \"$last\"\n");
    tool("avr-gcc/bin/avr-size",
         head + "echo '   text\t   data\t    bss\t    dec\t    hex\tfilename'\ncat \"$tools/sizes\"\n");
    tool("avrdude/bin/avrdude", head + R"(echo "avrdude: writing" >&2
[ -e "$tools/unplugged" ] && { echo "avrdude: ser_open(): can't open device" >&2; exit 1; }
exit 0
)");
    sizes(1000, 20, 300);
  }
  ~Board() {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
  Board(const Board&) = delete;
  Board& operator=(const Board&) = delete;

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
  core::BoardImage build(const std::string& sketch, core::BoardWay way = core::BoardWay::small) {
    fs::remove_all(folder);
    fs::create_directories(folder);
    core::write_board_folder(target, sketch, folder);
    return core::build_board(target, core::board_tools(target, tools), folder, way, log);
  }
};

core::BoardRefusal refused(const std::function<void()>& what) {
  try {
    what();
  } catch (const core::BoardRefusal& e) {
    return e;
  }
  FAIL("not refused");
  return {"", ""};
}

}  // namespace

TEST_CASE("A board's program is built with the target's commands, in a folder that holds all it needs") {
  Board board;
  const core::BoardImage image = board.build("#include \"simplicial.h\"\n#include \"simplicial_math.h\"\n");

  CHECK(image.image == board.folder / "program.hex");
  CHECK(image.flash == 1020);  // text and data
  CHECK(image.ram == 320);     // data and bss
  CHECK(board.said.empty());   // a build that goes through says nothing
  for (const char* file : {"program.cpp", "simplicial.h", "simplicial_core.cpp", "simplicial_main.cpp"})
    CHECK(fs::exists(board.folder / file));
  CHECK_THAT(text_of(board.folder / "simplicial_math.h"), ContainsSubstring("namespace simplicial"));

  const std::vector<std::string> calls = board.calls();
  REQUIRE(calls.size() == 7);  // three to compile, the archive, the link, the image, the size
  CHECK_THAT(calls[0], ContainsSubstring("-I" + board.folder.string()));
  // the library's own are archived; the program and main are linked as they are, with the archive after them
  CHECK(calls[3] ==
        "avr-gcc-ar rcs " + (board.folder / "board.a").string() + " " + (board.folder / "simplicial_core.o").string());
  CHECK(calls[4] == "avr-g++ -Os " + (board.folder / "program.o").string() + " " +
                        (board.folder / "simplicial_main.o").string() + " " + (board.folder / "board.a").string() +
                        " -o " + (board.folder / "program.elf").string());

  core::send_board(board.target, core::board_tools(board.target, board.tools), image.image, "/dev/ttyACM0", board.log);
  CHECK(board.calls().back() == "avrdude -P /dev/ttyACM0 -U flash:w:" + image.image.string() + ":i");
  CHECK(board.said.empty());
}

TEST_CASE("The way a program is built is what stands for {optimize} in the target's commands") {
  Board board;
  const auto flags = [&](const std::string& flag) {
    const std::vector<std::string> calls = board.calls();
    return std::ranges::count_if(calls, [&](const std::string& c) { return c.starts_with("avr-g++ " + flag + " "); });
  };
  board.build("", core::BoardWay::small);
  CHECK(flags("-Os") == 4);  // three to compile and the link
  CHECK(flags("-O3") == 0);
  board.build("", core::BoardWay::fast);
  CHECK(flags("-O3") == 4);

  // a file without the table builds with what its commands say
  std::string plain = kUno;
  for (const std::string cut : {"[optimize]\nsmall = \"-Os\"\nfast = \"-O3\"\n", "\"{optimize}\", "})
    for (std::size_t at; (at = plain.find(cut)) != std::string::npos;) plain.erase(at, cut.size());
  board.target = tk::read_target(plain, "blocks-for-arduino", "uno-r3", board.package);
  CHECK(board.build("", core::BoardWay::fast).flash == 1020);
}

TEST_CASE("A board's program that can't be built or sent is refused, and says why") {
  Board board;

  SECTION("too big for the board's memory or its room for a program, with both sizes") {
    board.sizes(32200, 100, 10);
    core::BoardRefusal no = refused([&] { board.build(""); });
    CHECK(no.why == "size");
    CHECK(
        std::string(no.what()) ==
        "the program is too big for the Uno R3: 32300 of its 32256 bytes of program, 110 of its 2048 bytes of memory");
    board.sizes(100, 2000, 100);
    CHECK(refused([&] { board.build(""); }).why == "size");
    board.sizes(32200, 56, 1992);  // exactly full
    CHECK(board.build("").flash == 32256);
  }
  SECTION("past the chip's end, where the linker stops first") {
    const core::BoardRefusal no = refused([&] { board.build("HUGE_HERE\n"); });
    CHECK(no.why == "size");
    CHECK(std::string(no.what()) ==
          "the program is too big for the Uno R3: it has 32256 bytes for a program and 2048 of memory");
  }
  SECTION("a build that fails, its lines for the Console") {
    const core::BoardRefusal no = refused([&] { board.build("FAIL_HERE\n"); });
    CHECK(no.why == "build");
    CHECK(std::string(no.what()) == "the program couldn't be built for the Uno R3: see the Console");
    CHECK(board.said == std::vector<std::string>{"program.cpp:2: error: no such thing"});
  }
  SECTION("a send that fails") {
    const core::BoardImage image = board.build("");
    write(board.tools / "unplugged", "");
    const core::BoardRefusal no = refused([&] {
      core::send_board(board.target, core::board_tools(board.target, board.tools), image.image, "/dev/ttyACM0",
                       board.log);
    });
    CHECK(no.why == "send");
    CHECK(std::string(no.what()) == "the program couldn't be sent to the Uno R3 at /dev/ttyACM0: see the Console");
    CHECK(board.said == std::vector<std::string>{"avrdude: writing", "avrdude: ser_open(): can't open device"});
  }
  SECTION("a tool that isn't installed") {
    fs::remove_all(board.tools / "avrdude");
    const core::BoardRefusal no = refused([&] { core::board_tools(board.target, board.tools); });
    CHECK(no.why == "tools");
    CHECK(std::string(no.what()) == "the Uno R3 needs avrdude, which isn't installed here");
  }
  SECTION("a package without its library") {
    fs::remove(board.package / "board" / "simplicial_main.cpp");
    CHECK(refused([&] { board.build(""); }).why == "package");
  }
}

TEST_CASE("Keep the sketch writes it beside the flow, and over nothing but its own") {
  Board board;
  const auto keep = [&](const std::string& sketch, const std::string& flow) {
    return core::keep_sketch(board.target, sketch, board.flows, flow);
  };

  const fs::path ino = keep("// one\n", "motor speed");
  CHECK(ino == board.flows / "motor_speed" / "motor_speed.ino");
  CHECK_THAT(text_of(ino), ContainsSubstring("// Kept by Simplicial") && ContainsSubstring("\n// one\n"));
  for (const char* file : {"simplicial.h", "simplicial_core.cpp", "simplicial_main.cpp", "simplicial_math.h"})
    CHECK(fs::exists(ino.parent_path() / file));

  // written again over what nobody changed, a person's own files beside it left alone
  write(ino.parent_path() / "notes.txt", "mine");
  keep("// two\n", "motor speed");
  CHECK_THAT(text_of(ino), ContainsSubstring("\n// two\n"));
  CHECK(text_of(ino.parent_path() / "notes.txt") == "mine");

  // an editor of another system may end the lines otherwise
  std::string other = text_of(ino);
  for (std::size_t at = 0; (at = other.find('\n', at)) != std::string::npos; at += 2) other.insert(at, "\r");
  write(ino, other);
  keep("// three\n", "motor speed");
  CHECK_THAT(text_of(ino), ContainsSubstring("\n// three\n"));

  // a sketch a person changed is theirs
  write(ino, text_of(ino) + "// my own line\n");
  const std::string changed = text_of(ino);
  core::BoardRefusal no = refused([&] { keep("// four\n", "motor speed"); });
  CHECK(no.why == "flow");
  CHECK(std::string(no.what()) ==
        "motor_speed/motor_speed.ino isn't as Simplicial wrote it: rename it, or turn Keep the sketch off");
  CHECK(text_of(ino) == changed);

  // nor is a folder, a file or a link of that name that it didn't write
  write(board.flows / "theirs" / "theirs.ino", "void setup() {}\n");
  write(board.flows / "full" / "data.csv", "1,2\n");
  write(board.flows / "a_file", "text");
  fs::create_directories(board.root / "elsewhere");
  fs::create_directory_symlink(board.root / "elsewhere", board.flows / "linked");
  for (const char* flow : {"theirs", "full", "a_file", "linked"}) {
    INFO(flow);
    CHECK(refused([&] { keep("// x\n", flow); }).why == "flow");
  }
  CHECK(text_of(board.flows / "theirs" / "theirs.ino") == "void setup() {}\n");
  CHECK(!fs::exists(board.flows / "full" / "full.ino"));
  CHECK(fs::is_empty(board.root / "elsewhere"));

  // a flow's name never leads out of its folder
  CHECK(keep("// x\n", "../up") == board.flows / "___up" / "___up.ino");
  CHECK(keep("// x\n", "-o") == board.flows / "_o" / "_o.ino");
}
