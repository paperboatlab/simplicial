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

const std::string kUno = R"(
name = "Arduino Uno R3"
short = "Uno R3"
usb = ["2341:0043", "2A03:0043"]
flash = 32256
mhz = 16
ram = 2048
signals = 28
tools = ["avr-gcc", "avrdude"]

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

[commands]
compile = ["{avr-gcc}/bin/avr-g++", "-I{library}", "-c", "{source}", "-o", "{object}"]
archive = ["{avr-gcc}/bin/avr-gcc-ar", "rcs", "{archive}", "{objects}"]
link = ["{avr-gcc}/bin/avr-g++", "{objects}", "{archive}", "-o", "{elf}"]
image = ["{avr-gcc}/bin/avr-objcopy", "-O", "ihex", "{elf}", "{image}"]
size = ["{avr-gcc}/bin/avr-size", "{elf}"]
send = ["{avrdude}/bin/avrdude", "-P", "{port}", "-U", "flash:w:{image}:i"]
)";

// kUno with its first `from` said as `to`.
std::string uno_with(const std::string& from, const std::string& to) {
  std::string text = kUno;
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
  const tk::Target uno = tk::read_target(kUno, "arduino", "uno", "/packages/arduino");
  CHECK(uno.id == "arduino/uno");
  CHECK(uno.usb == std::vector<std::string>{"2341:0043", "2a03:0043"});  // in small letters
  CHECK(uno.signals == 28);
  CHECK(uno.tools == std::vector<std::string>{"avr-gcc", "avrdude"});
  CHECK(uno.library.folder == "lib");
  CHECK(uno.commands.send.front() == "{avrdude}/bin/avrdude");
  CHECK(uno.dir == "/packages/arduino");

  const json told = json::parse(R"({
    "id": "arduino/uno", "name": "Arduino Uno R3", "short": "Uno R3", "usb": ["2341:0043", "2a03:0043"],
    "flash": 32256, "ram": 2048, "mhz": 16, "signals": 28,
    "step": {"min": 0.001, "max": 60.0, "unit": 0.001, "run_max": 0.5},
    "pins": {"analog": ["A0"], "digital": ["2", "3"], "pwm": ["3"], "interrupt": ["2", "3"],
             "taken": [{"pins": ["3"], "why": "A Servo takes their timer", "of": "pwm", "by": "servo"},
                       {"pins": ["2"], "why": "Wired on the board"}]}})");
  CHECK(tk::target_json(uno) == told);

  // without them: no run limit of its own, no clock rate to say, and no pins
  std::string less = uno_with("run_max = 0.5", "");
  less.erase(less.find("mhz = 16\n"), 9);
  const auto pins = less.find("[pins]");
  less.erase(pins, less.find("[library]") - pins);
  const tk::Target bare = tk::read_target(less, "arduino", "uno");
  CHECK(bare.step.run_max == 60.0);
  CHECK_FALSE(tk::target_json(bare).contains("mhz"));
  CHECK(bare.pins.analog.empty());
}

TEST_CASE("a target file may give the line a written program says in its head") {
  const std::string said = uno_with("mhz = 16", "mhz = 16\nnotice = \"For noncommercial use only.\"");
  CHECK(tk::read_target(said, "arduino", "uno").notice == "For noncommercial use only.");
  CHECK(tk::read_target(kUno, "arduino", "uno").notice.empty());
  CHECK_THROWS_WITH(tk::read_target(uno_with("mhz = 16", "mhz = 16\nnotice = 3"), "arduino", "uno"),
                    ContainsSubstring("notice must be a text"));
}

TEST_CASE("a target file may name a small and a fast way to build") {
  std::string both = uno_with("[library]", "[optimize]\nsmall = \"-Os\"\nfast = \"-O3\"\n\n[library]");
  const std::string flag = "\"-I{library}\"";
  both.replace(both.find(flag), flag.size(), flag + ", \"{optimize}\"");
  const tk::Target uno = tk::read_target(both, "arduino", "uno");
  CHECK(uno.optimize.small == "-Os");
  CHECK(uno.optimize.fast == "-O3");
  CHECK(tk::read_target(kUno, "arduino", "uno").optimize.small.empty());

  std::string within = both;
  within.replace(within.find("\"{optimize}\""), 12, "\"-f{optimize}\"");
  CHECK_THROWS_WITH(tk::read_target(within, "arduino", "uno"), ContainsSubstring("{optimize} stands alone"));
}

TEST_CASE("a target file that says something else is refused") {
  const std::vector<std::pair<std::string, std::string>> cases = {
      {uno_with("flash = 32256", "flash = 0"), "flash"},
      {uno_with("mhz = 16", "mhz = 0"), "mhz must be a number above 0"},
      {uno_with("signals = 28", "signals = 28\nwires = 3"), "unknown field \"wires\""},
      {uno_with("\"2341:0043\"", "\"2341\""), "usb"},
      {uno_with("unit = 0.001", "unit = -1"), "step.unit"},
      {uno_with("max = 60.0", "max = 0.0001"), "step.max is below step.min"},
      {uno_with("folder = \"lib\"", "folder = \"../lib\""), "library.folder"},
      {uno_with("folder = \"lib\"", "folder = \"/usr/include\""), "library.folder"},
      {uno_with("main = \"simplicial_main.cpp\"", "main = \"sub/main.cpp\""), "library.main"},
      // a command is one of the package's tools, never a program of the computer's
      {uno_with("\"{avr-gcc}/bin/avr-size\"", "\"/bin/sh\""), "commands.size"},
      {uno_with("\"{avr-gcc}/bin/avr-size\"", "\"avr-size\""), "commands.size"},
      {uno_with("\"{avr-gcc}/bin/avr-size\"", "\"{avr-gcc}/../../bin/sh\""), "commands.size"},
      {uno_with("\"{elf}\"]", "\"{home}\"]"), "placeholder"},
      {uno_with("\"rcs\", \"{archive}\", \"{objects}\"", "\"rcs{objects}\", \"{archive}\""), "stands alone"},
      {uno_with("interrupt =", "serial ="), "unknown field \"serial\""},
      {uno_with("\"-I{library}\"", "\"-I{library}\", \"{optimize}\""), "placeholder"},  // without [optimize]
      {uno_with("[library]", "[optimize]\nsmall = \"-Os\"\n\n[library]"), "optimize.fast"},
      {uno_with("[library]", "[optimize]\nsmall = \"-Os\"\nfast = \"-O3\"\nwide = 1\n\n[library]"), "wide"},
      {uno_with("why = \"Wired on the board\"", ""), "pins.taken.why"},
      {uno_with("of = \"pwm\"", "of = \"servo\""), "pins.taken.of"},
      {uno_with("pins = [\"2\"]", "pins = []"), "pins.taken.pins"},
      {uno_with("[library]", "[library\n"), "not valid TOML"},
  };
  for (const auto& [text, why] : cases) {
    INFO(why);
    CHECK_THROWS_WITH(tk::read_target(text, "arduino", "uno"), ContainsSubstring(why));
  }
  CHECK_THROWS_AS(tk::read_target(kUno, "arduino", "uno r3"), tk::TargetError);
  CHECK(tk::is_target_id("arduino/uno"));
  CHECK_FALSE(tk::is_target_id("uno"));
  CHECK_FALSE(tk::is_target_id("arduino/../uno"));
  CHECK_FALSE(tk::is_target_id("arduino/uno/r3"));
}

TEST_CASE("the targets listed are those of installed packages, the first folder's") {
  const Folder first("first"), second("second");
  first.write("arduino/toolkit.toml", "");
  first.write("arduino/targets/uno.toml", kUno);
  first.write("arduino/targets/broken.toml", "name = 1");
  first.write("arduino/targets/notes.txt", "not a target");
  first.write("half/toolkit.toml", "");
  first.write("half/.installing", "");  // its install was cut off
  first.write("half/targets/uno.toml", kUno);
  first.write("blocks-only/toolkit.toml", "");
  second.write("arduino/toolkit.toml", "");  // a package an earlier folder has
  second.write("arduino/targets/nano.toml", kUno);
  second.write("blocks-only/toolkit.toml", "");  // and one it has without targets
  second.write("blocks-only/targets/uno.toml", kUno);
  second.write("other/toolkit.toml", "");
  second.write("other/targets/mega.toml", kUno);

  std::vector<std::string> broken;
  const auto targets = tk::installed_targets({first.path, second.path, second.path / "none"}, &broken);
  std::vector<std::string> ids;
  for (const auto& t : targets) ids.push_back(t.id);
  CHECK(ids == std::vector<std::string>{"arduino/uno", "other/mega"});
  CHECK(targets.front().dir == first.path / "arduino");
  REQUIRE(broken.size() == 1);
  CHECK_THAT(broken.front(), ContainsSubstring("arduino/targets/broken.toml: "));
}

TEST_CASE("target files are read again only when one changed, and a broken one is said once") {
  const Folder folder("cache");
  folder.write("arduino/toolkit.toml", "");
  folder.write("arduino/targets/uno.toml", kUno);
  folder.write("arduino/targets/broken.toml", "name = 1");
  tk::TargetCache cache;
  std::vector<std::string> said;
  const auto ids = [&] {
    std::vector<std::string> out;
    for (const auto& t : cache.read({folder.path}, &said)) out.push_back(t.id);
    return out;
  };
  CHECK(ids() == std::vector<std::string>{"arduino/uno"});
  CHECK(ids() == std::vector<std::string>{"arduino/uno"});
  CHECK(said.size() == 1);
  folder.write("arduino/targets/nano.toml", kUno);  // read again, the broken one not said again
  CHECK(ids() == std::vector<std::string>{"arduino/nano", "arduino/uno"});
  CHECK(said.size() == 1);
  folder.write("arduino/targets/broken.toml", kUno);  // mended
  CHECK(ids().size() == 3);
  folder.write("arduino/targets/broken.toml", "name = 1");  // and broken again
  CHECK(ids().size() == 2);
  CHECK(said.size() == 2);
  std::filesystem::remove_all(folder.path / "arduino");
  CHECK(ids().empty());
}

TEST_CASE("a flow's run settings say which board it runs on") {
  const core::RunSettings base{.duration = 10, .real_time = false};
  CHECK(core::with_overrides(base, json::object()).on.empty());
  const auto s = core::with_overrides(
      base, json{{"on", "arduino/uno"}, {"port", "/dev/ttyACM0"}, {"late", "stop"}, {"keep", true}});
  CHECK(s.on == "arduino/uno");
  CHECK(s.port == "/dev/ttyACM0");
  CHECK(s.stop_when_late);
  CHECK(s.keep);
  CHECK_FALSE(core::with_overrides(s, json{{"late", "count"}}).stop_when_late);
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"on", "uno"}}), ContainsSubstring("run setting on"));
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"on", 1}}), ContainsSubstring("run setting on"));
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"port", ""}}), ContainsSubstring("run setting port"));
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"late", "never"}}), ContainsSubstring("run setting late"));
  CHECK_THROWS_WITH(core::with_overrides(base, json{{"keep", "yes"}}), ContainsSubstring("run setting keep"));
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
  packages.write("arduino/toolkit.toml", "");
  packages.write("arduino/targets/uno.toml", kUno);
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
  CHECK(sent[1]["targets"] == json::array({tk::target_json(tk::read_target(kUno, "arduino", "uno"))}));
}
