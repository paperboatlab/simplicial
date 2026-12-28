// The blocks of Blocks for Arduino in Simplicial: in a catalog beside Simplicial's own, in a flow on their stand-ins,
// and the WebAssembly plugin (wasm/build.sh, BLOCKS_PLUGIN names it) against the toolkit compiled in.

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../board/simplicial_protocol.h"
#include "paperboat/core/run.hpp"
#include "paperboat/toolkit/target.hpp"
#include "paperboat/toolkit/wasm_plugin.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;
using rig::catalog_of;
using rig::compiled_in;

namespace {

// The toolkit's blocks as the page is told of them.
json told(const tk::Registry& registry) {
  json ours = json::array();
  const json message = json::parse(tk::catalog_message(catalog_of(registry)));
  for (const auto& block : message.at("blocks"))
    if (block.value("group", "") == "blocks-for-arduino") ours.push_back(block);
  return ours;
}

json block(const json& blocks, const std::string& type) {
  for (const auto& b : blocks)
    if (b.at("type") == type) return b;
  FAIL("no block " << type);
  return {};
}

struct Node {
  std::string id, type;
  json params = json::object();
};
using Wires = std::vector<std::pair<std::string, std::string>>;  // {"knob.y", "see.a"}

struct Result {
  std::string status, errors;
  std::map<std::string, std::vector<double>> seen;  // each scope's value at each step
};

Result run_flow(const std::vector<Node>& nodes, const Wires& wires, double dt, double duration) {
  const auto catalog = catalog_of(compiled_in());
  const core::Station station{
      .engine = "test", .catalog = &catalog, .run = {.dt = dt, .duration = duration, .emit_every = 1, .real_time = false}};
  json all = json::array(), edges = json::array();
  for (const auto& n : nodes) all.push_back({{"id", n.id}, {"type", n.type}, {"params", n.params}});
  const auto port = [](const std::string& s) { return json{s.substr(0, s.find('.')), s.substr(s.find('.') + 1)}; };
  for (const auto& [from, to] : wires) edges.push_back({{"from", port(from)}, {"to", port(to)}});
  Result r;
  r.status = core::run(
      "r", {{"flow", "signal"}, {"nodes", all}, {"edges", edges}}, nullptr, station,
      [&](const json& m) {
        if (m.at("type") == "signal") r.seen[m.at("node").get<std::string>()].push_back(m.at("v").get<double>());
        if (m.at("type") == "log" && m.value("level", "") == "error") r.errors += m.value("text", "") + "\n";
      },
      nullptr, {});
  return r;
}

Node scope(const std::string& id) { return {id, "scope", {{"inputs", 1}}}; }

}  // namespace

TEST_CASE("The pin blocks have the ports and the settings of the design, and no more") {
  const json blocks = told(compiled_in());
  const std::vector<std::string> analog = {"A0", "A1", "A2", "A3", "A4", "A5"},
                                 digital = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13"},
                                 pwm = {"3", "5", "6", "9", "10", "11"}, interrupt = {"2", "3"};
  struct Setting {
    std::string id;
    json at;
    std::vector<std::string> options;
  };
  struct Want {
    std::string type, label;
    std::vector<std::string> inputs, outputs;
    std::vector<Setting> settings;
  };
  const std::vector<Want> wanted = {
      {"analog_in", "Analog input", {"sim"}, {"y"}, {{"pin", "A0", analog}}},
      {"pwm_out", "PWM output", {"u"}, {"sim"}, {{"pin", "9", pwm}}},
      {"encoder", "Encoder", {"sim"}, {"angle", "speed"},
       {{"a", "2", interrupt}, {"b", "3", digital}, {"pulses", 360, {}}}},
      {"digital_in", "Digital input", {"sim"}, {"y"}, {{"pin", "2", digital}, {"pull_up", true, {}}}},
      {"digital_out", "Digital output", {"u"}, {"sim"}, {{"pin", "2", digital}}},
      {"servo", "Servo", {"u"}, {"sim"}, {{"pin", "2", digital}}},
      {"distance", "Distance sensor", {"sim"}, {"y"}, {{"trigger", "2", digital}, {"echo", "3", digital}}},
  };
  CHECK(blocks.size() == wanted.size() + 1);  // and the board's picture
  const auto ids = [](const json& list) {
    std::vector<std::string> out;
    for (const auto& x : list) out.push_back(x.at("id").get<std::string>());
    return out;
  };
  for (const auto& w : wanted) {
    INFO(w.type);
    const json b = block(blocks, w.type);
    CHECK(b.at("label") == w.label);
    CHECK(b.at("kind") == "function");
    CHECK(b.at("flows") == json{"signal"});
    CHECK(b.at("view").at("compact") == true);
    CHECK_FALSE(b.at("view").at("icon").at("g").empty());
    CHECK(ids(b.at("inputs")) == w.inputs);
    CHECK(ids(b.at("outputs")) == w.outputs);
    REQUIRE(b.at("params").size() == w.settings.size());
    for (std::size_t i = 0; i < w.settings.size(); ++i) {
      const json& param = b.at("params")[i];
      CHECK(param.at("id") == w.settings[i].id);
      CHECK(param.at("default") == w.settings[i].at);
      CHECK(param.value("options", std::vector<std::string>{}) == w.settings[i].options);
    }
  }
}

TEST_CASE("In a simulation each pin block works on its stand-in, its values from 0 to 1") {
  struct Case {
    std::string type;
    double in, out;
  };
  const std::vector<Case> cases = {
      {"analog_in", 0.25, 0.25}, {"analog_in", 1.5, 1},   {"analog_in", -1, 0},
      {"pwm_out", 0.3, 0.3},     {"pwm_out", 2, 1},       {"pwm_out", -1, 0},
      {"digital_in", 0.6, 1},    {"digital_in", 0.5, 0},
      {"digital_out", 0.51, 1},  {"digital_out", -3, 0},
      {"servo", 90, 90},         {"servo", 200, 180},     {"servo", -5, 0},
      {"distance", 2.5, 2.5},
  };
  std::vector<Node> nodes;
  Wires wires;
  for (std::size_t i = 0; i < cases.size(); ++i) {
    const std::string n = std::to_string(i);
    const bool output = cases[i].type == "pwm_out" || cases[i].type == "digital_out" || cases[i].type == "servo";
    nodes.push_back({"in" + n, "constant", {{"value", cases[i].in}}});
    nodes.push_back({"pin" + n, cases[i].type});
    nodes.push_back(scope("see" + n));
    wires.push_back({"in" + n + ".y", "pin" + n + (output ? ".u" : ".sim")});
    wires.push_back({"pin" + n + (output ? ".sim" : ".y"), "see" + n + ".a"});
  }
  const auto r = run_flow(nodes, wires, 0.01, 0.05);
  INFO(r.errors);
  REQUIRE(r.status == "done");
  for (std::size_t i = 0; i < cases.size(); ++i) {
    INFO(cases[i].type << " given " << cases[i].in);
    const auto& seen = r.seen.at("see" + std::to_string(i));
    REQUIRE_FALSE(seen.empty());
    for (const double v : seen) CHECK(v == cases[i].out);
  }
}

TEST_CASE("The encoder's stand-in is the shaft's speed, and its angle how far the shaft has turned") {
  const auto r = run_flow({{"wanted", "ramp", {{"start", 0}, {"slope", 4}}},
                           {"shaft", "encoder"},
                           scope("angle"),
                           scope("speed")},
                          {{"wanted.y", "shaft.sim"}, {"shaft.angle", "angle.a"}, {"shaft.speed", "speed.a"}}, 0.01, 1);
  INFO(r.errors);
  REQUIRE(r.status == "done");
  const auto& angle = r.seen.at("angle");
  const auto& speed = r.seen.at("speed");
  REQUIRE(angle.size() == speed.size());
  REQUIRE(angle.size() > 90);
  for (std::size_t k = 0; k < angle.size(); ++k) {
    const double t = 0.01 * static_cast<double>(k);
    CHECK(speed[k] == Catch::Approx(4 * t).margin(1e-9));
    CHECK(angle[k] == Catch::Approx(2 * t * t).margin(1e-9));  // the area under a straight speed, exactly
  }
}

// A board reads and writes its pins once a step: so does a pin block, and what follows it sees the value held.
TEST_CASE("A pin block takes its stand-in once a step and holds it") {
  const auto r = run_flow({{"rise", "ramp", {{"start", 0}, {"slope", 1}}},
                           {"out", "pwm_out"},
                           {"sum", "integrator"},
                           scope("see")},
                          {{"rise.y", "out.u"}, {"out.sim", "sum.u"}, {"sum.y", "see.a"}}, 0.1, 0.5);
  INFO(r.errors);
  REQUIRE(r.status == "done");
  const auto& seen = r.seen.at("see");
  REQUIRE(seen.size() >= 5);
  const double held[] = {0, 0, 0.01, 0.03, 0.06};  // followed all the way it would be 0, 0.005, 0.02, 0.045, 0.08
  for (std::size_t k = 0; k < 5; ++k) CHECK(seen[k] == Catch::Approx(held[k]).margin(1e-12));
}

TEST_CASE("An encoder refuses pulses that are no whole number from 1 to 65535") {
  for (const double pulses : {0.0, 2.5, 70000.0}) {
    INFO(pulses);
    const auto r = run_flow({{"shaft", "encoder", {{"pulses", pulses}}}}, {}, 0.01, 0.05);
    CHECK(r.status != "done");
    CHECK(r.errors.find("pulses: expected a whole number") != std::string::npos);
  }
}

TEST_CASE("Arduino board is a picture: a monitor with no ports and no settings") {
  const json board = block(told(compiled_in()), "arduino_board");
  CHECK(board.at("label") == "Arduino board");
  CHECK(board.at("kind") == "monitor");
  CHECK(board.at("inputs").empty());
  CHECK(board.at("outputs").empty());
  CHECK(board.at("params").empty());
  CHECK(board.at("instrument") == "arduino_board");
  CHECK(board.at("flows") == json{"signal"});
}

TEST_CASE("A flow with the board's picture on it runs") {
  const auto catalog = catalog_of(compiled_in());
  const core::Station station{
      .engine = "test", .catalog = &catalog, .run = {.dt = 0.01, .duration = 0.05, .real_time = false}};
  const json graph = {{"flow", "signal"},
                      {"nodes",
                       {{{"id", "wanted"}, {"type", "constant"}, {"params", {{"value", 2}}}},
                        {{"id", "see"}, {"type", "scope"}, {"params", {{"inputs", 1}}}},
                        {{"id", "board"}, {"type", "arduino_board"}, {"params", json::object()}}}},
                      {"edges", {{{"from", {"wanted", "y"}}, {"to", {"see", "a"}}}}}};
  std::string errors;
  double seen = 0;
  const auto status = core::run(
      "r", graph, nullptr, station,
      [&](const json& m) {
        if (m.at("type") == "signal" && m.at("node") == "see") seen = m.at("v").get<double>();
        if (m.at("type") == "log" && m.value("level", "") == "error") errors += m.value("text", "");
      },
      nullptr, {});
  INFO(errors);
  CHECK(status == "done");
  CHECK(seen == 2);
}

TEST_CASE("The WebAssembly plugin tells the page of the same blocks, and they give the same answers") {
  const char* wasm = std::getenv("BLOCKS_PLUGIN");
  if (!wasm || !*wasm) SKIP("BLOCKS_PLUGIN names no plugin");
  REQUIRE(tk::wasm_plugins_available());
  tk::Registry plugin = tk::builtins();
  REQUIRE_FALSE(tk::load_wasm_plugin(plugin, wasm).empty());
  const auto by_type = [](const json& blocks) {  // a plugin's blocks come in the order of their names
    std::map<std::string, json> out;
    for (const auto& b : blocks) out[b.at("type").get<std::string>()] = b;
    return out;
  };
  CHECK(by_type(told(plugin)) == by_type(told(compiled_in())));

  // every block, 100 steps of a wave that leaves 0 to 1 on both sides
  const auto answers = [](const tk::Template& t) {
    tk::Values numbers;
    tk::Config text;
    for (const auto& p : t.def.params) {
      if (p.is_number()) numbers[p.id] = p.default_value;
      else text[p.id] = p.default_text;
    }
    const auto made = t.make(numbers, text);
    std::vector<tk::Values> out;
    for (int k = 0; k < 100; ++k) {
      tk::Values in;
      for (const auto& p : t.def.inputs) in[p.id] = 0.5 + 1.2 * std::sin(0.13 * k);
      out.push_back(made->step(tk::Context{.t = 0.01 * k, .dt = 0.01}, in));
    }
    return out;
  };
  for (const tk::Template* t : compiled_in().package("blocks-for-arduino")) {
    INFO(t->name);
    const tk::Template* other = plugin.find(t->name);
    REQUIRE(other != nullptr);
    CHECK(answers(*t) == answers(*other));
  }
}

TEST_CASE("The stand-in ports are marked, and the pin settings say which of a board's lists holds their pins") {
  const json blocks = told(compiled_in());
  for (const auto& b : blocks) {
    INFO(b.at("type"));
    int stand_ins = 0;
    for (const char* side : {"inputs", "outputs"})
      for (const auto& port : b.at(side)) {
        CHECK(port.value("stand_in", false) == (port.at("id") == "sim"));
        stand_ins += port.value("stand_in", false);
      }
    CHECK(stand_ins == (b.at("type") == "arduino_board" ? 0 : 1));
    for (const auto& setting : b.at("params")) {
      const std::string id = setting.at("id"), kind = setting.value("pins", "");
      const std::string want = id == "pulses" || id == "pull_up" ? ""
                               : b.at("type") == "analog_in"     ? "analog"
                               : b.at("type") == "pwm_out"       ? "pwm"
                               : id == "a"                       ? "interrupt"
                                                                 : "digital";
      CHECK(kind == want);
    }
  }
}

TEST_CASE("The Uno R3's target reads, and has every pin that a block offers") {
  const std::filesystem::path package = std::filesystem::path(BLOCKS_BOARD_DIR).parent_path();
  std::ifstream file(package / "targets" / "uno-r3.toml");
  const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  const tk::Target uno = tk::read_target(text, "blocks-for-arduino", "uno-r3", package);
  CHECK(uno.signals == sbp::MAX_SIGNALS);                  // what the library sends
  CHECK(uno.step.run_max == sbp::LOST_MS / 1000.0);       // a run's watchdog
  CHECK(std::filesystem::is_regular_file(package / uno.library.folder / uno.library.main));

  const std::map<std::string, const std::vector<std::string>*> lists = {{"analog", &uno.pins.analog},
                                                                       {"digital", &uno.pins.digital},
                                                                       {"pwm", &uno.pins.pwm},
                                                                       {"interrupt", &uno.pins.interrupt}};
  std::vector<std::string> types;
  for (const auto& b : told(compiled_in())) {
    types.push_back(b.at("type"));
    for (const auto& setting : b.at("params")) {
      if (!setting.contains("pins")) continue;
      INFO(b.at("type") << "." << setting.at("id"));
      const auto& list = *lists.at(setting.at("pins"));
      for (const auto& pin : setting.at("options")) CHECK(std::ranges::find(list, pin.get<std::string>()) != list.end());
    }
  }
  for (const auto& taken : uno.pins.taken) {
    INFO(taken.why);
    if (!taken.by.empty()) CHECK(std::ranges::find(types, taken.by) != types.end());
  }
}
