// The pin blocks (toolkit/src/pins): as the page is told of them, and in a flow on their stand-ins.

#include <map>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "boards/rig.hpp"
#include "paperboat/core/run.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;
using rig::catalog_of;
using rig::compiled_in;

namespace {

// The pin blocks as the page is told of them.
json told(const tk::Registry& registry) {
  json ours = json::array();
  const json message = json::parse(tk::catalog_message(catalog_of(registry)));
  for (const auto& block : message.at("blocks"))
    if (block.value("group", "") == "pins") ours.push_back(block);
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
  const core::Station station{.engine = "test",
                              .catalog = &catalog,
                              .run = {.dt = dt, .duration = duration, .emit_every = 1, .real_time = false}};
  json all = json::array(), edges = json::array();
  for (const auto& n : nodes) all.push_back({{"id", n.id}, {"type", n.type}, {"params", n.params}});
  const auto port = [](const std::string& s) { return json{s.substr(0, s.find('.')), s.substr(s.find('.') + 1)}; };
  for (const auto& [from, to] : wires) edges.push_back({{"from", port(from)}, {"to", port(to)}});
  Result r;
  r.status = core::run("r", {{"flow", "signal"}, {"nodes", all}, {"edges", edges}}, nullptr, station,
                       [&](const json& m) {
                         if (m.at("type") == "signal")
                           r.seen[m.at("node").get<std::string>()].push_back(m.at("v").get<double>());
                         if (m.at("type") == "log" && m.value("level", "") == "error")
                           r.errors += m.value("text", "") + "\n";
                       },
                       nullptr, {});
  return r;
}

Node scope(const std::string& id) { return {id, "scope", {{"inputs", 1}}}; }

}  // namespace

TEST_CASE("The pin blocks have the ports and the settings of the design, and no more") {
  const json blocks = told(compiled_in());
  struct Setting {
    std::string id;
    json at;
    std::string pins;  // the board's list whose pins it names; "": no pin
  };
  struct Want {
    std::string type, label;
    std::vector<std::string> inputs, outputs;
    std::vector<Setting> settings;
  };
  const std::vector<Want> wanted = {
      {"analog_in", "Analog input", {"sim"}, {"y"}, {{"pin", "", "analog"}}},
      {"pwm_out", "PWM output", {"u"}, {"sim"}, {{"pin", "", "pwm"}}},
      {"encoder",
       "Encoder",
       {"sim"},
       {"angle", "speed"},
       {{"a", "", "interrupt"}, {"b", "", "digital"}, {"pulses", 360, ""}}},
      {"digital_in", "Digital input", {"sim"}, {"y"}, {{"pin", "", "digital"}, {"pull_up", true, ""}}},
      {"digital_out", "Digital output", {"u"}, {"sim"}, {{"pin", "", "digital"}}},
      {"servo", "Servo", {"u"}, {"sim"}, {{"pin", "", "digital"}}},
      {"distance_sensor", "Distance sensor", {"sim"}, {"y"}, {{"trigger", "", "digital"}, {"echo", "", "digital"}}},
  };
  // and the picture of the board, a monitor with no ports
  CHECK(blocks.size() == wanted.size() + 1);
  const json picture = block(blocks, "board");
  CHECK(picture.at("label") == "Board picture");
  CHECK(picture.at("kind") == "monitor");
  CHECK(picture.at("instrument") == "board_picture");
  CHECK(picture.at("inputs").empty());
  CHECK(picture.at("outputs").empty());
  CHECK(picture.at("params").empty());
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
      CHECK(param.value("pins", "") == w.settings[i].pins);
      CHECK_FALSE(param.contains("options"));  // the board's pins, not the block's
    }
  }
}

TEST_CASE("In a simulation each pin block works on its stand-in, its values from 0 to 1") {
  struct Case {
    std::string type;
    double in, out;
  };
  const std::vector<Case> cases = {
      {"analog_in", 0.25, 0.25}, {"analog_in", 1.5, 1},
      {"analog_in", -1, 0},      {"pwm_out", 0.3, 0.3},
      {"pwm_out", 2, 1},         {"pwm_out", -1, 0},
      {"digital_in", 0.6, 1},    {"digital_in", 0.5, 0},
      {"digital_out", 0.51, 1},  {"digital_out", -3, 0},
      {"servo", 90, 90},         {"servo", 200, 180},
      {"servo", -5, 0},          {"distance_sensor", 2.5, 2.5},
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
  const auto r =
      run_flow({{"wanted", "ramp", {{"start", 0}, {"slope", 4}}}, {"shaft", "encoder"}, scope("angle"), scope("speed")},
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
  const auto r = run_flow(
      {{"rise", "ramp", {{"start", 0}, {"slope", 1}}}, {"out", "pwm_out"}, {"sum", "integrator"}, scope("see")},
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

TEST_CASE("The stand-in ports are marked") {
  for (const auto& b : told(compiled_in())) {
    INFO(b.at("type"));
    int stand_ins = 0;
    for (const char* side : {"inputs", "outputs"})
      for (const auto& port : b.at(side)) {
        CHECK(port.value("stand_in", false) == (port.at("id") == "sim"));
        stand_ins += port.value("stand_in", false);
      }
    CHECK(stand_ins == (b.at("type") == "board" ? 0 : 1));  // the picture of the board is no pin
  }
}
