// A board's program: written into a folder with what it includes, built and sent by the target's commands, and kept
// beside its flow. The tools here are scripts that say what they were given.

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "fake_board.hpp"
#include "paperboat/boards/board_build.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
namespace fs = std::filesystem;
using Catch::Matchers::ContainsSubstring;

namespace {

using fake_board::kRover;
using fake_board::text_of;
using fake_board::write;

const core::BoardFiles kOwn = {{"simplicial_math.h", "namespace simplicial {}\n"}};  // what a caller writes beside

struct Board : fake_board::Package {
  tk::Target target = Package::target();
  std::vector<std::string> said;
  core::BoardLog log = [this](const std::string& line) { said.push_back(line); };

  core::BoardImage build(const std::string& sketch, core::BoardWay way = core::BoardWay::small, bool model = false) {
    fs::remove_all(folder);
    fs::create_directories(folder);
    core::write_board_folder(target, sketch, kOwn, folder, model);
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
  // and the line's protocol, which no package brings
  CHECK_THAT(text_of(board.folder / "simplicial_protocol.h"), ContainsSubstring("namespace sbp"));
  // it is built into the program, so it says that the program passes on under its board's terms
  CHECK_THAT(text_of(board.folder / "simplicial_protocol.h"),
             ContainsSubstring("under the terms of that board's package"));
  // what the board's file says of the line stands first: its signals, and, as it says no speed, the line's own
  CHECK(
      text_of(board.folder / "simplicial_protocol.h").starts_with("#define SBP_BAUD 500000\n#define SBP_SIGNALS 28\n"));

  const std::vector<std::string> calls = board.calls();
  REQUIRE(calls.size() == 7);  // three to compile, the archive, the link, the image, the size
  CHECK_THAT(calls[0], ContainsSubstring("-I" + board.folder.string()));
  // the library's own are archived; the program and main are linked as they are, with the archive after them
  CHECK(calls[3] == "rover-gcc-ar rcs " + (board.folder / "board.a").string() + " " +
                        (board.folder / "simplicial_core.o").string());
  CHECK(calls[4] == "rover-g++ -Os " + (board.folder / "program.o").string() + " " +
                        (board.folder / "simplicial_main.o").string() + " " + (board.folder / "board.a").string() +
                        " -o " + (board.folder / "program.elf").string());

  core::send_board(board.target, core::board_tools(board.target, board.tools), image.image, "/dev/ttyACM0", board.log);
  CHECK(board.calls().back() == "rover-send -P /dev/ttyACM0 -U flash:w:" + image.image.string() + ":i");
  CHECK(board.said.empty());
}

TEST_CASE("The way a program is built is what stands for {optimize} in the target's commands") {
  Board board;
  const auto flags = [&](const std::string& flag) {
    const std::vector<std::string> calls = board.calls();
    return std::ranges::count_if(calls, [&](const std::string& c) { return c.starts_with("rover-g++ " + flag + " "); });
  };
  board.build("", core::BoardWay::small);
  CHECK(flags("-Os") == 4);  // three to compile and the link
  CHECK(flags("-O3") == 0);
  board.build("", core::BoardWay::fast);
  CHECK(flags("-O3") == 4);

  // a file without the table builds with what its commands say
  std::string plain = kRover;
  for (const std::string cut : {"[optimize]\nsmall = \"-Os\"\nfast = \"-O3\"\n", "\"{optimize}\", "})
    for (std::size_t at; (at = plain.find(cut)) != std::string::npos;) plain.erase(at, cut.size());
  board.target = tk::read_target(plain, "blocks-for-rover", "mk2", board.package);
  CHECK(board.build("", core::BoardWay::fast).flash == 1020);
}

TEST_CASE("With a model behind the pins, Simplicial's file is built in the place of the library's pins") {
  Board board;
  write(board.package / "board" / "simplicial_pins.cpp", "// pins\n");
  // a file that names no pins' files can't say which to leave out
  CHECK(std::string(refused([&] { board.build("", core::BoardWay::small, true); }).what()) ==
        "the package of the Mk2 can't run a model behind its pins: update it");

  std::string named = kRover;
  const std::string folder = "folder = \"board\"\n";
  named.insert(named.find(folder) + folder.size(), "pins = [\"simplicial_pins.cpp\"]\n");
  board.target = tk::read_target(named, "blocks-for-rover", "mk2", board.package);
  board.build("", core::BoardWay::small, true);
  CHECK_FALSE(fs::exists(board.folder / "simplicial_pins.cpp"));
  CHECK_THAT(text_of(board.folder / "simplicial_pins_line.cpp"),
             ContainsSubstring("sbp::") || ContainsSubstring("namespace sbp"));
  // linked as it is, not archived: a core only asks whether its functions are there, which takes nothing out of an
  // archive
  const std::vector<std::string> calls = board.calls();
  const std::string object = (board.folder / "simplicial_pins_line.o").string();
  CHECK_THAT(calls[calls.size() - 3], ContainsSubstring(object));  // the link; then the image and the size
  CHECK_THAT(calls[calls.size() - 4], !ContainsSubstring(object));  // the archive

  board.build("");  // the real pins: the library as it is
  CHECK(fs::exists(board.folder / "simplicial_pins.cpp"));
  CHECK_FALSE(fs::exists(board.folder / "simplicial_pins_line.cpp"));
}

TEST_CASE("A board's program that can't be built or sent is refused, and says why") {
  Board board;

  SECTION("too big for the board's memory or its room for a program, with both sizes") {
    board.sizes(32200, 100, 10);
    core::BoardRefusal no = refused([&] { board.build(""); });
    CHECK(no.why == "size");
    CHECK(std::string(no.what()) ==
          "the program is too big for the Mk2: 32300 of its 32256 bytes of program, 110 of its 2048 bytes of memory");
    board.sizes(100, 2000, 100);
    CHECK(refused([&] { board.build(""); }).why == "size");
    board.sizes(32200, 56, 1992);  // exactly full
    CHECK(board.build("").flash == 32256);
  }
  SECTION("past the chip's end, where the linker stops first") {
    const core::BoardRefusal no = refused([&] { board.build("HUGE_HERE\n"); });
    CHECK(no.why == "size");
    CHECK(std::string(no.what()) ==
          "the program is too big for the Mk2: it has 32256 bytes for a program and 2048 of memory");
  }
  SECTION("a build that fails, its lines for the Console") {
    const core::BoardRefusal no = refused([&] { board.build("FAIL_HERE\n"); });
    CHECK(no.why == "build");
    CHECK(std::string(no.what()) == "the program couldn't be built for the Mk2: see the Console");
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
    CHECK(std::string(no.what()) == "the program couldn't be sent to the Mk2 at /dev/ttyACM0: see the Console");
    CHECK(board.said == std::vector<std::string>{"rover-send: writing", "rover-send: ser_open(): can't open device"});
  }
  SECTION("a tool that isn't installed") {
    fs::remove_all(board.tools / "rover-send");
    const core::BoardRefusal no = refused([&] { core::board_tools(board.target, board.tools); });
    CHECK(no.why == "tools");
    CHECK(std::string(no.what()) == "the Mk2 needs rover-send, which isn't installed here");
  }
  SECTION("a package without its library") {
    fs::remove(board.package / "board" / "simplicial_main.cpp");
    CHECK(refused([&] { board.build(""); }).why == "package");
  }
}

TEST_CASE("How far a send is comes from the bars the sender draws, one after another") {
  const tk::Target::SendProgress bars{.bars = {"Writing |", "Reading |"}, .mark = "#", .full = 4};
  CHECK(core::sent_of(bars, "") == 0);
  CHECK(core::sent_of(bars, "Writing 8800 bytes to flash\n") == 0);  // not yet a bar
  CHECK(core::sent_of(bars, "Writing 8800 bytes to flash\nWriting | ##") == 0.25);
  CHECK(core::sent_of(bars, "Writing | #### | 100% 0.1s\n") == 0.5);
  CHECK(core::sent_of(bars, "Writing | #### | 100%\nReading | #") == 0.625);
  CHECK(core::sent_of(bars, "Writing | #### | 100%\nReading | ###### | 100%\n") == 1);
  CHECK(core::sent_of({}, "Writing | ##") == 0);

  // and a send tells it as it grows, from the sender's lines before they end
  Board board;
  const core::BoardImage image = board.build("");
  std::ofstream(board.tools / "bars").put('\n');
  std::vector<double> told;
  core::send_board(board.target, core::board_tools(board.target, board.tools), image.image, "/dev/ttyACM0", board.log,
                   {}, [&](double done) { told.push_back(done); });
  REQUIRE(told.size() > 2);
  CHECK(std::ranges::is_sorted(told));
  CHECK(told.front() < 0.5);
  CHECK(told.back() == 1);
}

TEST_CASE("A board's file says the line's speed, in a build and in a kept sketch") {
  Board board;
  std::string said = fake_board::kRover;
  said.replace(said.find("signals = 28"), 12, "signals = 40\nbaud = 115200");
  board.target = tk::read_target(said, "blocks-for-rover", "mk2", board.package);
  const std::string first = "#define SBP_BAUD 115200\n#define SBP_SIGNALS 40\n";
  board.build("#include \"simplicial.h\"\n");
  CHECK(text_of(board.folder / "simplicial_protocol.h").starts_with(first));
  const fs::path ino = core::keep_sketch(board.target, "// one\n", kOwn, board.flows, "motor speed");
  CHECK(text_of(ino.parent_path() / "simplicial_protocol.h").starts_with(first));
}

TEST_CASE("Keep the sketch writes it beside the flow, and over nothing but its own") {
  Board board;
  const auto keep = [&](const std::string& sketch, const std::string& flow) {
    return core::keep_sketch(board.target, sketch, kOwn, board.flows, flow);
  };

  const fs::path ino = keep("// one\n", "motor speed");
  CHECK(ino == board.flows / "motor_speed" / "motor_speed.ino");
  CHECK_THAT(text_of(ino), ContainsSubstring("// Kept by Simplicial") && ContainsSubstring("\n// one\n"));
  for (const char* file :
       {"simplicial.h", "simplicial_core.cpp", "simplicial_main.cpp", "simplicial_math.h", "simplicial_protocol.h"})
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
