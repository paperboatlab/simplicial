#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "paperboat/core/run.hpp"
#include "paperboat/core/station.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/registry.hpp"

using namespace paperboat::toolkit;
namespace core = paperboat::core;
using core::json;

TEST_CASE("key follows keys_down for its configured key") {
  const Template* t = builtins().find("base/key");
  REQUIRE(t != nullptr);
  CHECK(t->def.type == "key");
  REQUIRE(t->def.params.size() == 1);
  CHECK(t->def.params[0].type == "key");  // set in the UI
  CHECK(t->def.params[0].default_text == "Space");

  auto space = t->make({}, {{"key", "Space"}});
  auto enter = t->make({}, {{"key", "Enter"}});
  KeySet keys{"Space"};
  Context ctx{0.0, 0.01, &keys};

  CHECK(get_or(space->step(ctx, {}), "pressed") == 1.0);
  CHECK(get_or(enter->step(ctx, {}), "pressed") == 0.0);

  keys.erase("Space");
  CHECK(get_or(space->step(ctx, {}), "pressed") == 0.0);

  CHECK(get_or(space->step(Context{0.0, 0.01, nullptr}, {}), "pressed") == 0.0);  // no input source
}

TEST_CASE("a key is the same however a person writes it, for Key, Key Hold and a Switch") {
  const std::vector<std::pair<std::string, std::vector<std::string>>> keys = {
      {"Space", {"Space", "space", " ", "space bar", "SPACEBAR"}},
      {"KeyA", {"A", "a", "KeyA", "key a", " a "}},
      {"Digit1", {"1", "Digit1", "digit 1"}},
      {"Numpad1", {"Numpad1", "numpad 1", "num 1"}},
      {"F5", {"F5", "f5"}},
      {"ArrowUp", {"ArrowUp", "arrow up", "Arrow-Up", "up", "Up arrow", "↑"}},
      {"PageDown", {"PageDown", "page down", "pgdn"}},
      {"Enter", {"Enter", "return"}},
      {"Escape", {"Escape", "esc"}},
      {"ShiftLeft", {"ShiftLeft", "shift", "left shift"}},
      {"AltRight", {"AltRight", "right alt", "AltGr"}},
      {"Minus", {"Minus", "-"}},
      {"Slash", {"Slash", "/"}},
      {"MediaPlayPause", {"MediaPlayPause"}},
  };
  // what the block gives with `down` held, `key` written in its setting
  const auto pressed = [](const char* block, const std::string& key, const std::string& down) {
    const Template* t = builtins().find(block);
    REQUIRE(t != nullptr);
    const auto b = t->make({{"initial", 0.0}}, {{"key", key}, {"mode", "momentary"}});
    const KeySet held{down};
    const Context ctx{.t = 0.0, .dt = 0.01, .keys_down = &held, .node = "b"};
    b->step(ctx, {});  // a Switch only latches on its first pass
    const Values out = b->step(ctx, {});
    return get_or(out, t->def.outputs[0].id) == 1.0;
  };
  for (const char* block : {"base/key", "base/key_hold", "board/switch"})
    for (const auto& [code, names] : keys)
      for (const auto& name : names) {
        INFO(block << ": \"" << name << "\" for " << code);
        CHECK(pressed(block, name, code));
        CHECK_FALSE(pressed(block, name, "KeyZ"));
      }
  CHECK_FALSE(pressed("board/switch", "", "Space"));  // no key set
}

TEST_CASE("a Key, Key Hold or Switch whose key the window keeps, or no key has, stops the run and says so") {
  static const Catalog catalog = load_descriptor("domain = \"rig\"\nimport = [\"base\", \"board\"]\n", builtins());
  const core::Station station{
      .engine = "test", .catalog = &catalog, .run = {.dt = 0.01, .duration = 0.05, .real_time = false, .speed = 1}};
  // what a run with the block says: its error, "" when it went
  const auto said = [&](const char* type, const std::string& key) {
    json error;
    const auto emit = [&](const json& m) {
      if (m.at("type") == "log" && m.value("level", "") == "error") error = m;
    };
    const json graph = {{"nodes", {{{"id", "drive"}, {"type", type}, {"params", {{"key", key}}}}}},
                        {"edges", json::array()}};
    const auto status = core::run("r", graph, json{{"objects", json::array()}}, station, emit, nullptr, {});
    CHECK((status == "failed") == !error.is_null());
    if (error.is_null()) return std::string();
    CHECK(error.value("node", "") == "drive");
    const auto text = error.at("text").get<std::string>();
    return text.substr(text.rfind("drive: "));
  };
  for (const char* type : {"key", "key_hold", "switch"}) {
    for (const char* key : {"ctrl", "Control", "ControlLeft", "right ctrl", "cmd", "Command", "MetaRight", "Windows"}) {
      INFO(type << ": " << key);
      CHECK(said(type, key) == "drive: invalid graph: key: \"" + std::string(key) +
                                   "\": Ctrl and Cmd are for the window's shortcuts, use another key");
    }
    CHECK(said(type, "btn") == "drive: invalid graph: key: \"btn\" is not a key like W, Space, Up or F5");
    CHECK(said(type, "shift").empty());
  }
  CHECK(said("switch", "").empty());  // a Switch works without a key
  CHECK(said("key", "") == "drive: invalid graph: key: \"\" is not a key like W, Space, Up or F5");
}

TEST_CASE("board switch supports toggle and momentary modes") {
  const Template* t = builtins().find("board/switch");
  REQUIRE(t != nullptr);
  CHECK(t->def.type == "switch");
  CHECK(t->def.kind == Kind::Monitor);

  // Toggle mode, initial = 1.0, key = "KeyB"
  auto toggle_sw = t->make({{"initial", 1.0}}, {{"mode", "toggle"}, {"key", "KeyB"}});
  KeySet keys;
  Context ctx{.t = 0.0, .dt = 0.01, .keys_down = &keys, .node = "sw1"};

  // Initially on
  CHECK(get_or(toggle_sw->step(ctx, {}), "y") == 1.0);

  // Press key down -> toggles to off (0.0)
  keys.insert("KeyB");
  CHECK(get_or(toggle_sw->step(ctx, {}), "y") == 0.0);

  // Release key -> remains off (0.0)
  keys.erase("KeyB");
  CHECK(get_or(toggle_sw->step(ctx, {}), "y") == 0.0);

  // Press key down again -> toggles back to on (1.0)
  keys.insert("KeyB");
  CHECK(get_or(toggle_sw->step(ctx, {}), "y") == 1.0);

  // Momentary mode, default node name as key fallback
  auto mom_sw = t->make({{"initial", 0.0}}, {{"mode", "momentary"}});
  Context ctx_mom{.t = 0.0, .dt = 0.01, .keys_down = &keys, .node = "mom_node"};

  // "mom_node" is not in keys -> 0.0
  CHECK(get_or(mom_sw->step(ctx_mom, {}), "y") == 0.0);

  // Insert "mom_node" -> 1.0
  keys.insert("mom_node");
  CHECK(get_or(mom_sw->step(ctx_mom, {}), "y") == 1.0);

  // Erase "mom_node" -> 0.0
  keys.erase("mom_node");
  CHECK(get_or(mom_sw->step(ctx_mom, {}), "y") == 0.0);
}

TEST_CASE("a momentary board switch that nobody holds is off from the first step, whatever its initial") {
  const Template* t = builtins().find("board/switch");
  REQUIRE(t != nullptr);
  auto sw = t->make({{"initial", 1.0}}, {{"mode", "momentary"}});
  KeySet keys;
  Context ctx{.t = 0.0, .dt = 0.01, .keys_down = &keys, .node = "sw1"};
  CHECK(get_or(sw->step(ctx, {}), "y") == 0.0);
  keys.insert("sw1");
  CHECK(get_or(sw->step(ctx, {}), "y") == 1.0);
}

TEST_CASE("board switch also answers its node id when a key is set") {
  const Template* t = builtins().find("board/switch");
  REQUIRE(t != nullptr);
  auto sw = t->make({{"initial", 0.0}}, {{"mode", "momentary"}, {"key", "KeyB"}});
  KeySet keys{"sw1"};  // what the board control sends
  Context ctx{.t = 0.0, .dt = 0.01, .keys_down = &keys, .node = "sw1"};
  CHECK(get_or(sw->step(ctx, {}), "y") == 0.0);  // first pass only latches
  CHECK(get_or(sw->step(ctx, {}), "y") == 1.0);
}

namespace {

// A Lamp made as a descriptor would make it: the op by name in config, numbers in params.
std::unique_ptr<Block> lamp(const std::string& op, double threshold, bool latch = false) {
  const Template* t = builtins().find("board/lamp");
  REQUIRE(t != nullptr);
  return t->make({{"threshold", threshold}, {"latch", latch ? 1.0 : 0.0}}, {{"op", op}});
}

double lit(Block& b, double v) { return get_or(b.step(Context{}, {{"in", v}}), "y", -1.0); }

}  // namespace

TEST_CASE("board lamp: definition") {
  const Template* t = builtins().find("board/lamp");
  REQUIRE(t != nullptr);
  CHECK(t->def.type == "lamp");
  CHECK(t->def.kind == Kind::Monitor);
  CHECK(t->def.instrument == "lamp");
  REQUIRE(t->def.inputs.size() == 1);
  CHECK(t->def.inputs[0].id == "in");
  CHECK(t->def.inputs[0].type == "signal");
  REQUIRE(t->def.outputs.size() == 1);  // a Monitor with an output runs as a block, shown from `y`
  CHECK(t->def.outputs[0].id == "y");
  std::vector<std::string> ids;
  for (const auto& p : t->def.params) ids.push_back(p.id);
  CHECK(ids == std::vector<std::string>{"threshold", "op", "latch", "label", "color"});
  CHECK(t->def.params[0].default_value == 0.5);
  CHECK(t->def.params[1].default_text == ">");
  CHECK(t->def.params[1].options == std::vector<std::string>{">", ">=", "<", "<=", "==", "!="});
  CHECK(t->def.params[2].type == "boolean");
  CHECK(t->def.params[3].type == "text");
  CHECK(t->def.params[4].options == std::vector<std::string>{"signal", "danger"});
  CHECK(t->def.view.compact == true);
  CHECK(t->def.view.value == "{op} {threshold}");
  CHECK(t->def.view.icon.is_object());
}

TEST_CASE("board lamp: each comparison against its threshold") {
  SECTION("> lights strictly above") {
    auto b = lamp(">", 10);
    CHECK(lit(*b, 9.99) == 0.0);
    CHECK(lit(*b, 10) == 0.0);
    CHECK(lit(*b, 10.01) == 1.0);
    CHECK(lit(*b, 3) == 0.0);  // not latched: off again
  }
  SECTION(">= lights at and above") {
    auto b = lamp(">=", 10);
    CHECK(lit(*b, 9.99) == 0.0);
    CHECK(lit(*b, 10) == 1.0);
  }
  SECTION("< and <= below") {
    auto below = lamp("<", -1);
    CHECK(lit(*below, -1) == 0.0);
    CHECK(lit(*below, -1.5) == 1.0);
    auto at_most = lamp("<=", -1);
    CHECK(lit(*at_most, -1) == 1.0);
    CHECK(lit(*at_most, 0) == 0.0);
  }
  SECTION("== and !=") {
    auto eq = lamp("==", 3);
    CHECK(lit(*eq, 3) == 1.0);
    CHECK(lit(*eq, 3.0001) == 0.0);
    auto ne = lamp("!=", 0);  // on when true: a boolean that isn't 0
    CHECK(lit(*ne, 0) == 0.0);
    CHECK(lit(*ne, 1) == 1.0);
  }
  SECTION("the defaults (> 0.5) light on a boolean") {
    const Template* t = builtins().find("board/lamp");
    auto b = t->make({}, {});
    CHECK(lit(*b, 0) == 0.0);
    CHECK(lit(*b, 1) == 1.0);
  }
  SECTION("the op by its index when no name is given (as an expression sees an enum)") {
    const Template* t = builtins().find("board/lamp");
    auto b = t->make({{"op", 2.0}, {"threshold", 0.0}}, {});  // "<"
    CHECK(lit(*b, -1) == 1.0);
    CHECK(lit(*b, 1) == 0.0);
  }
  SECTION("no reading lights nothing: unwired, NaN") {
    auto b = lamp("!=", 0);
    CHECK(get_or(b->step(Context{}, {}), "y", -1.0) == 0.0);
    CHECK(lit(*b, std::nan("")) == 0.0);
    auto below = lamp("<", 0);
    CHECK(lit(*below, std::nan("")) == 0.0);
  }
}

TEST_CASE("board lamp: a latch holds the trip for the rest of the run") {
  auto b = lamp(">", 10, true);
  CHECK(lit(*b, 5) == 0.0);
  CHECK(lit(*b, 11) == 1.0);
  CHECK(lit(*b, 5) == 1.0);  // stays tripped
  CHECK(get_or(b->step(Context{}, {}), "y") == 1.0);
  auto fresh = lamp(">", 10, true);  // a new run makes a new lamp
  CHECK(lit(*fresh, 5) == 0.0);
}

TEST_CASE("board lamp: a tuned threshold applies at once") {
  auto b = lamp(">", 10);
  CHECK(lit(*b, 8) == 0.0);
  CHECK(b->set_param("threshold", 5));
  CHECK(lit(*b, 8) == 1.0);
  CHECK_FALSE(b->set_param("latch", 1));
}
