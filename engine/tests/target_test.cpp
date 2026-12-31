// Targets (the boards a flow can be built for): their files, which of them a computer has, and what a flow and the page
// say of them.

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <unistd.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "paperboat/core/server.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/plugin_wire.hpp"
#include "paperboat/toolkit/target.hpp"
#include "received.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
namespace fs = std::filesystem;
using core::json;
using Catch::Matchers::ContainsSubstring;

namespace {

const std::string kRover = R"(
name = "Rover Mk2"
short = "Mk2"
usb = ["1209:0001", "1209:000A"]
flash = 32256
mhz = 16
ram = 2048
signals = 28
tools = ["rover-gcc", "rover-send"]

[step]
min = 0.001
max = 60.0
unit = 0.001
run_max = 0.5

[pins]
analog = ["A0"]
digital = ["2", "3"]
pwm = ["3"]
interrupt = ["2", "3"]

[[pins.taken]]
pins = ["3"]
why = "A Servo takes their timer"
of = "pwm"
by = "servo"

[[pins.taken]]
pins = ["2"]
why = "Wired on the board"

[library]
folder = "lib"
main = "simplicial_main.cpp"

[send_progress]
bars = ["Writing |", "Reading |"]
mark = "#"
full = 4

[commands]
compile = ["{rover-gcc}/bin/rover-g++", "-I{library}", "-c", "{source}", "-o", "{object}"]
archive = ["{rover-gcc}/bin/rover-gcc-ar", "rcs", "{archive}", "{objects}"]
link = ["{rover-gcc}/bin/rover-g++", "{objects}", "{archive}", "-o", "{elf}"]
image = ["{rover-gcc}/bin/rover-objcopy", "-O", "ihex", "{elf}", "{image}"]
size = ["{rover-gcc}/bin/rover-size", "{elf}"]
send = ["{rover-send}/bin/rover-send", "-P", "{port}", "-U", "flash:w:{image}:i"]
)";

// kRover with its first `from` said as `to`.
std::string mk2_with(const std::string& from, const std::string& to) {
  std::string text = kRover;
  const auto at = text.find(from);
  REQUIRE(at != std::string::npos);
  return text.replace(at, from.size(), to);
}

// A folder of its own, gone at the end.
struct Folder {
  fs::path path;
  explicit Folder(const std::string& name)
      : path(fs::temp_directory_path() / ("targets-" + name + "-" + std::to_string(::getpid()))) {
    fs::remove_all(path);
    fs::create_directories(path);
  }
  ~Folder() {
    std::error_code gone;
    fs::remove_all(path, gone);
  }
  void write(const fs::path& file, const std::string& text) const {
    fs::create_directories((path / file).parent_path());
    std::ofstream(path / file) << text;
  }
};

}  // namespace

TEST_CASE("a target file says what a board is and how its programs are built") {
  const tk::Target mk2 = tk::read_target(kRover, "rover", "mk2", "/packages/rover");
  CHECK(mk2.id == "rover/mk2");
  CHECK(mk2.usb == std::vector<std::string>{"1209:0001", "1209:000a"});  // in small letters
  CHECK(mk2.signals == 28);
  CHECK(mk2.tools == std::vector<std::string>{"rover-gcc", "rover-send"});
  CHECK(mk2.library.folder == "lib");
  CHECK(mk2.library.pins.empty());
  CHECK(tk::read_target(mk2_with("folder = \"lib\"", "folder = \"lib\"\npins = [\"pins.cpp\"]"), "rover", "mk2")
            .library.pins == std::vector<std::string>{"pins.cpp"});
  CHECK(mk2.commands.send.front() == "{rover-send}/bin/rover-send");
  CHECK(mk2.dir == "/packages/rover");

  const json told = json::parse(R"({
    "id": "rover/mk2", "name": "Rover Mk2", "short": "Mk2", "usb": ["1209:0001", "1209:000a"],
    "flash": 32256, "ram": 2048, "mhz": 16, "signals": 28,
    "step": {"min": 0.001, "max": 60.0, "unit": 0.001, "run_max": 0.5},
    "pins": {"analog": ["A0"], "digital": ["2", "3"], "pwm": ["3"], "interrupt": ["2", "3"],
             "taken": [{"pins": ["3"], "why": "A Servo takes their timer", "of": "pwm", "by": "servo"},
                       {"pins": ["2"], "why": "Wired on the board"}]}})");
  CHECK(tk::target_json(mk2) == told);

  // without them: no run limit of its own, no clock rate to say, and no pins
  std::string less = mk2_with("run_max = 0.5", "");
  less.erase(less.find("mhz = 16\n"), 9);
  const auto pins = less.find("[pins]");
  less.erase(pins, less.find("[library]") - pins);
  const tk::Target bare = tk::read_target(less, "rover", "mk2");
  CHECK(bare.step.run_max == 60.0);
  CHECK_FALSE(tk::target_json(bare).contains("mhz"));
  CHECK(bare.pins.analog.empty());
}

TEST_CASE("a target file may give the line a written program says in its head") {
  const std::string said = mk2_with("mhz = 16", "mhz = 16\nnotice = \"For noncommercial use only.\"");
  CHECK(tk::read_target(said, "rover", "mk2").notice == "For noncommercial use only.");
  CHECK(tk::read_target(kRover, "rover", "mk2").notice.empty());
  CHECK_THROWS_WITH(tk::read_target(mk2_with("mhz = 16", "mhz = 16\nnotice = 3"), "rover", "mk2"),
                    ContainsSubstring("notice must be a text"));
}

TEST_CASE("a target file may name a small and a fast way to build") {
  std::string both = mk2_with("[library]", "[optimize]\nsmall = \"-Os\"\nfast = \"-O3\"\n\n[library]");
  const std::string flag = "\"-I{library}\"";
  both.replace(both.find(flag), flag.size(), flag + ", \"{optimize}\"");
  const tk::Target mk2 = tk::read_target(both, "rover", "mk2");
  CHECK(mk2.optimize.small == "-Os");
  CHECK(mk2.optimize.fast == "-O3");
  CHECK(tk::read_target(kRover, "rover", "mk2").optimize.small.empty());

  std::string within = both;
  within.replace(within.find("\"{optimize}\""), 12, "\"-f{optimize}\"");
  CHECK_THROWS_WITH(tk::read_target(within, "rover", "mk2"), ContainsSubstring("{optimize} stands alone"));
}

TEST_CASE("a target file may say how its sender draws how far a send is") {
  const tk::Target mk2 = tk::read_target(kRover, "rover", "mk2");
  CHECK(mk2.send_progress.bars == std::vector<std::string>{"Writing |", "Reading |"});
  CHECK(mk2.send_progress.mark == "#");
  CHECK(mk2.send_progress.full == 4);
  const std::string without =
      mk2_with("[send_progress]\nbars = [\"Writing |\", \"Reading |\"]\nmark = \"#\"\nfull = 4\n", "");
  CHECK(tk::read_target(without, "rover", "mk2").send_progress.bars.empty());
}

TEST_CASE("a target file may name an emulator of its chip") {
  const tk::Target without = tk::read_target(kRover, "rover", "mk2");
  CHECK(without.commands.emulate.empty());
  CHECK_FALSE(tk::target_json(without).contains("emulator"));

  const std::string send = "send = [\"{rover-send}/bin/rover-send\"";
  const auto with = [&](const std::string& emulate) { return mk2_with(send, "emulate = " + emulate + "\n" + send); };
  const tk::Target mk2 =
      tk::read_target(with("[\"{rover-gcc}/bin/rover-emu\", \"{image}\", \"{line}\"]"), "rover", "mk2");
  CHECK(mk2.commands.emulate == std::vector<std::string>{"{rover-gcc}/bin/rover-emu", "{image}", "{line}"});
  CHECK(tk::target_json(mk2).at("emulator") == true);
  // the program and the line are all it is given
  CHECK_THROWS_WITH(tk::read_target(with("[\"{rover-gcc}/bin/rover-emu\", \"{port}\"]"), "rover", "mk2"),
                    ContainsSubstring("{port}"));
}

TEST_CASE("a target file may say the speed of the line, and how many signals it sends") {
  CHECK(!tk::read_target(kRover, "rover", "mk2").baud);  // none: the line's own speed
  CHECK(tk::read_target("baud = 115200\n" + kRover, "rover", "mk2").baud == 115200);
  for (const auto& [line, why] :
       std::vector<std::pair<std::string, std::string>>{{"baud = 0", "baud must be a whole number above 0"},
                                                        {"baud = 123456", "baud must be a standard speed"},
                                                        {"baud = \"fast\"", "baud must be a whole number above 0"}})
    CHECK_THROWS_WITH(tk::read_target(line + "\n" + kRover, "rover", "mk2"), ContainsSubstring(why));
  CHECK(tk::read_target(mk2_with("signals = 28", "signals = 255"), "rover", "mk2").signals == 255);
  CHECK_THROWS_WITH(tk::read_target(mk2_with("signals = 28", "signals = 256"), "rover", "mk2"),
                    ContainsSubstring("signals is at most 255"));
}

TEST_CASE("a target file may say what a pin does") {
  CHECK_NOTHROW(tk::read_target("volts = 3.3\nbits = 12\namps = 0.008\n" + kRover, "rover", "mk2"));
  for (const auto& [line, why] :
       std::vector<std::pair<std::string, std::string>>{{"volts = 0", "volts must be a number above 0"},
                                                        {"bits = 10.5", "bits must be a whole number above 0"},
                                                        {"amps = \"20 mA\"", "amps must be a number above 0"}})
    CHECK_THROWS_WITH(tk::read_target(line + "\n" + kRover, "rover", "mk2"), ContainsSubstring(why));
  CHECK_NOTHROW(tk::read_target("pwm_hz = { 3 = 490.2 }\n" + kRover, "rover", "mk2"));
  for (const auto& [line, why] : std::vector<std::pair<std::string, std::string>>{
           {"pwm_hz = 490", "needs a [pwm_hz] table"},
           {"pwm_hz = { 2 = 490 }", "pwm_hz names 2, which pins.pwm does not"},
           {"pwm_hz = { 3 = 0 }", "pwm_hz.3 must be a number above 0"}})
    CHECK_THROWS_WITH(tk::read_target(line + "\n" + kRover, "rover", "mk2"), ContainsSubstring(why));
}

TEST_CASE("a target file may draw its board, with a place for every pin of its lists") {
  const std::string picture = R"(
[picture]
size = [100, 50]
light = [90, 10]
shapes = [
  { path = "M0 0H100V50H0Z", look = "board" },
  { rect = [-10, 20, 20, 10], round = 2, look = "metal" },
  { text = "Mk2", at = [50, 25], look = "name", align = "middle" },
]
pins = [
  { pin = "A0", at = [10, 45] },
  { pin = "2", at = [20, 5] },
  { pin = "3", text = "D3", at = [30, 5] },
  { pin = "GND", at = [40, 5] },
]
)";
  const auto drawn = [&](const std::string& from = "", const std::string& to = "") {
    std::string text = picture;
    if (!from.empty()) {
      const auto at = text.find(from);
      REQUIRE(at != std::string::npos);
      text.replace(at, from.size(), to);
    }
    return std::string(kRover) + text;
  };
  const json told = json::parse(R"({
    "size": [100, 50], "light": [90, 10],
    "shapes": [{"path": "M0 0H100V50H0Z", "look": "board"}, {"rect": [-10, 20, 20, 10], "round": 2, "look": "metal"},
               {"text": "Mk2", "at": [50, 25], "look": "name", "align": "middle"}],
    "pins": [{"pin": "A0", "at": [10, 45]}, {"pin": "2", "at": [20, 5]}, {"pin": "3", "text": "D3", "at": [30, 5]},
             {"pin": "GND", "at": [40, 5]}]})");
  CHECK(tk::target_json(tk::read_target(drawn(), "rover", "mk2")).at("picture") == told);
  CHECK_FALSE(tk::target_json(tk::read_target(kRover, "rover", "mk2")).contains("picture"));

  const std::vector<std::pair<std::string, std::string>> cases = {
      {drawn("{ pin = \"3\", text = \"D3\", at = [30, 5] },", ""),
       "picture.pins has no place for 3, which pins.digital names"},
      {drawn("M0 0H100V50H0Z", "M0 0 url(#x)"), "path is path commands"},
      {drawn("M0 0H100V50H0Z", "H100"), "path is path commands"},
      {drawn("look = \"board\"", "look = \"wood\""), "look of a shape"},
      {drawn("look = \"name\"", "look = \"board\""), "look of a text"},
      {drawn("align = \"middle\"", "align = \"left\""), "align is middle or end"},
      {drawn("look = \"board\"", "rect = [0, 0, 1, 1], look = \"board\""), "a path, a rect or a text"},
      {drawn("[-10, 20, 20, 10]", "[-10, 20, 0, 10]"), "rect is x, y, width and height"},
      {drawn("size = [100, 50]", "size = [100]"), "picture.size must be 2 numbers"},
      {drawn("light = [90, 10]", "light = [90, inf]"), "picture.light must be 2 numbers"},
      {drawn("light = [90, 10]", "colour = \"red\""), "unknown field \"colour\""},
      {drawn("pin = \"GND\"", "pin = \"5 V\""), "picture.pins.pin"},
      {drawn("text = \"D3\"", "text = 3"), "picture.pins.text must be a text"},
      {std::string(kRover) + "\n[picture]\nsize = [1, 1]\nshapes = []\npins = []\n", "picture.shapes"},
  };
  for (const auto& [text, why] : cases) {
    INFO(why);
    CHECK_THROWS_WITH(tk::read_target(text, "rover", "mk2"), ContainsSubstring(why));
  }
}

TEST_CASE("a target file that says something else is refused") {
  const std::vector<std::pair<std::string, std::string>> cases = {
      {mk2_with("flash = 32256", "flash = 0"), "flash"},
      {mk2_with("full = 4", "full = 0"), "full"},
      {mk2_with("bars = [\"Writing |\", \"Reading |\"]", "bars = []"), "send_progress.bars"},
      {mk2_with("mhz = 16", "mhz = 0"), "mhz must be a number above 0"},
      {mk2_with("signals = 28", "signals = 28\nwires = 3"), "unknown field \"wires\""},
      {mk2_with("\"1209:0001\"", "\"1209\""), "usb"},
      {mk2_with("unit = 0.001", "unit = -1"), "step.unit"},
      {mk2_with("max = 60.0", "max = 0.0001"), "step.max is below step.min"},
      {mk2_with("folder = \"lib\"", "folder = \"../lib\""), "library.folder"},
      {mk2_with("folder = \"lib\"", "folder = \"/usr/include\""), "library.folder"},
      {mk2_with("main = \"simplicial_main.cpp\"", "main = \"sub/main.cpp\""), "library.main"},
      {mk2_with("folder = \"lib\"", "folder = \"lib\"\npins = [\"../pins.cpp\"]"), "library.pins"},
      // a command is one of the package's tools, never a program of the computer's
      {mk2_with("\"{rover-gcc}/bin/rover-size\"", "\"/bin/sh\""), "commands.size"},
      {mk2_with("\"{rover-gcc}/bin/rover-size\"", "\"rover-size\""), "commands.size"},
      {mk2_with("\"{rover-gcc}/bin/rover-size\"", "\"{rover-gcc}/../../bin/sh\""), "commands.size"},
      {mk2_with("\"{elf}\"]", "\"{home}\"]"), "placeholder"},
      {mk2_with("\"rcs\", \"{archive}\", \"{objects}\"", "\"rcs{objects}\", \"{archive}\""), "stands alone"},
      {mk2_with("interrupt =", "serial ="), "unknown field \"serial\""},
      {mk2_with("\"-I{library}\"", "\"-I{library}\", \"{optimize}\""), "placeholder"},  // without [optimize]
      {mk2_with("[library]", "[optimize]\nsmall = \"-Os\"\n\n[library]"), "optimize.fast"},
      {mk2_with("[library]", "[optimize]\nsmall = \"-Os\"\nfast = \"-O3\"\nwide = 1\n\n[library]"), "wide"},
      {mk2_with("why = \"Wired on the board\"", ""), "pins.taken.why"},
      {mk2_with("of = \"pwm\"", "of = \"servo\""), "pins.taken.of"},
      {mk2_with("pins = [\"2\"]", "pins = []"), "pins.taken.pins"},
      {mk2_with("[library]", "[library\n"), "not valid TOML"},
  };
  for (const auto& [text, why] : cases) {
    INFO(why);
    CHECK_THROWS_WITH(tk::read_target(text, "rover", "mk2"), ContainsSubstring(why));
  }
  CHECK_THROWS_AS(tk::read_target(kRover, "rover", "mk 2"), tk::TargetError);
  CHECK(tk::is_target_id("rover/mk2"));
  CHECK_FALSE(tk::is_target_id("mk2"));
  CHECK_FALSE(tk::is_target_id("rover/../mk2"));
  CHECK_FALSE(tk::is_target_id("rover/mk2/r3"));
}

TEST_CASE("the targets listed are those of installed packages, the first folder's") {
  const Folder first("first"), second("second");
  first.write("rover/toolkit.toml", "");
  first.write("rover/targets/mk2.toml", kRover);
  first.write("rover/targets/broken.toml", "name = 1");
  first.write("rover/targets/notes.txt", "not a target");
  first.write("half/toolkit.toml", "");
  first.write("half/.installing", "");  // its install was cut off
  first.write("half/targets/mk2.toml", kRover);
  first.write("blocks-only/toolkit.toml", "");
  second.write("rover/toolkit.toml", "");  // a package an earlier folder has
  second.write("rover/targets/mini.toml", kRover);
  second.write("blocks-only/toolkit.toml", "");  // and one it has without targets
  second.write("blocks-only/targets/mk2.toml", kRover);
  second.write("other/toolkit.toml", "");
  second.write("other/targets/mega.toml", kRover);

  std::vector<std::string> broken;
  const auto targets = tk::installed_targets({first.path, second.path, second.path / "none"}, &broken);
  std::vector<std::string> ids;
  for (const auto& t : targets) ids.push_back(t.id);
  CHECK(ids == std::vector<std::string>{"other/mega", "rover/mk2"});
  CHECK(targets.back().dir == first.path / "rover");
  REQUIRE(broken.size() == 1);
  CHECK_THAT(broken.front(), ContainsSubstring("rover/targets/broken.toml: "));
}

TEST_CASE("target files are read again only when one changed, and a broken one is said once") {
  const Folder folder("cache");
  folder.write("rover/toolkit.toml", "");
  folder.write("rover/targets/mk2.toml", kRover);
  folder.write("rover/targets/broken.toml", "name = 1");
  tk::TargetCache cache;
  std::vector<std::string> said;
  const auto ids = [&] {
    std::vector<std::string> out;
    for (const auto& t : cache.read({folder.path}, &said)) out.push_back(t.id);
    return out;
  };
  CHECK(ids() == std::vector<std::string>{"rover/mk2"});
  CHECK(ids() == std::vector<std::string>{"rover/mk2"});
  CHECK(said.size() == 1);
  folder.write("rover/targets/mini.toml", kRover);  // read again, the broken one not said again
  CHECK(ids() == std::vector<std::string>{"rover/mini", "rover/mk2"});
  CHECK(said.size() == 1);
  folder.write("rover/targets/broken.toml", kRover);  // mended
  CHECK(ids().size() == 3);
  folder.write("rover/targets/broken.toml", "name = 1");  // and broken again
  CHECK(ids().size() == 2);
  CHECK(said.size() == 2);
  std::filesystem::remove_all(folder.path / "rover");
  CHECK(ids().empty());
}

TEST_CASE("a flow's run settings say which board it runs on") {
  const core::RunSettings base{.duration = 10, .real_time = false};
  CHECK(core::with_overrides(base, json::object()).on.empty());
  const auto s =
      core::with_overrides(base, json{{"on", "rover/mk2"}, {"port", "/dev/ttyACM0"}, {"late", "stop"}, {"keep", true}});
  CHECK(s.on == "rover/mk2");
  CHECK(s.port == "/dev/ttyACM0");
  CHECK(s.stop_when_late);
  CHECK(s.keep);
  CHECK_FALSE(core::with_overrides(s, json{{"late", "count"}}).stop_when_late);
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"on", "mk2"}}), ContainsSubstring("run setting on"));
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"on", 1}}), ContainsSubstring("run setting on"));
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"port", ""}}), ContainsSubstring("run setting port"));
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"late", "never"}}), ContainsSubstring("run setting late"));
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"keep", "yes"}}), ContainsSubstring("run setting keep"));
  // what is behind the pins: absent, the station; a results file and a written program carry what was asked
  const auto real = core::with_overrides(base, json{{"behind", "real"}});
  CHECK(real.behind == "real");
  CHECK(core::settings_json(real)["behind"] == "real");
  CHECK_FALSE(core::settings_json(base).contains("behind"));
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"behind", "model"}}), ContainsSubstring("run setting behind"));
  // on's emulator, and no board
  const auto emulated = core::with_overrides(base, json{{"emulated", true}});
  CHECK(emulated.emulated);
  CHECK(core::settings_json(emulated)["emulated"] == true);
  CHECK_FALSE(core::settings_json(base).contains("emulated"));
  CHECK_FALSE(core::with_overrides(emulated, json{{"emulated", false}}).emulated);
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"emulated", 1}}), ContainsSubstring("run setting emulated"));
}

TEST_CASE("a stand-in port is said to the page and crosses the plugin line") {
  tk::BlockDef def{.type = "pwm",
                   .label = "PWM output",
                   .inputs = {{.id = "u", .type = "signal"}, {.id = "sim", .type = "signal", .stand_in = true}}};
  const auto back = tk::plugin_wire::def_from_json(tk::plugin_wire::def_json(def));
  CHECK_FALSE(back.inputs.at(0).stand_in);
  CHECK(back.inputs.at(1).stand_in);

  tk::Registry registry;
  tk::Template pwm;
  pwm.name = "test/pwm";  // one of the domain's own: in its catalog
  pwm.def = def;
  registry.add(std::move(pwm));
  const tk::Catalog catalog = tk::load_descriptor("domain = \"test\"\n", registry);
  const json msg = json::parse(tk::catalog_message(catalog));
  for (const auto& block : msg["blocks"])
    if (block["type"] == "pwm") {
      CHECK_FALSE(block["inputs"][0].contains("stand_in"));
      CHECK(block["inputs"][1]["stand_in"] == true);
      return;
    }
  FAIL("the catalog has no pwm block");
}

TEST_CASE("a setting that names a pin says which list, to the page and across the plugin line") {
  tk::BlockDef def{.type = "pwm",
                   .label = "PWM output",
                   .params = {{.id = "pin", .type = "enum", .default_text = "9", .options = {"3", "9"}, .pins = "pwm"},
                              {.id = "k"}}};
  const auto back = tk::plugin_wire::def_from_json(tk::plugin_wire::def_json(def));
  CHECK(back.params.at(0).pins == "pwm");
  CHECK(back.params.at(1).pins.empty());

  tk::Registry registry;
  tk::Template pwm;
  pwm.name = "test/pwm";
  pwm.def = def;
  registry.add(std::move(pwm));
  const json msg = json::parse(tk::catalog_message(tk::load_descriptor("domain = \"test\"\n", registry)));
  for (const auto& block : msg["blocks"])
    if (block["type"] == "pwm") {
      CHECK(block["params"][0]["pins"] == "pwm");
      CHECK_FALSE(block["params"][1].contains("pins"));
      return;
    }
  FAIL("the catalog has no pwm block");
}

TEST_CASE("a session's catalog lists the targets the computer has") {
  const Folder packages("session");
  packages.write("rover/toolkit.toml", "");
  packages.write("rover/targets/mk2.toml", kRover);
  const char* had = std::getenv("PAPERBOAT_TOOLKIT_PATH");
  const std::optional<std::string> was = had ? std::optional<std::string>(had) : std::nullopt;
  ::setenv("PAPERBOAT_TOOLKIT_PATH", packages.path.c_str(), 1);

  static const core::Station station{.engine = "test", .catalog = &rig::catalog(), .run = {.real_time = false}};
  std::vector<json> sent;
  {
    core::Session session(station, [&](const std::string& text) { receive(sent, text); });
  }
  if (was) ::setenv("PAPERBOAT_TOOLKIT_PATH", was->c_str(), 1);
  else ::unsetenv("PAPERBOAT_TOOLKIT_PATH");

  REQUIRE(sent.size() > 1);
  REQUIRE(sent[1]["type"] == "catalog");
  REQUIRE(sent[1].contains("targets"));
  CHECK(sent[1]["targets"] == json::array({tk::target_json(tk::read_target(kRover, "rover", "mk2"))}));
}
