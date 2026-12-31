// The pin blocks joined by name to a station whose inputs and outputs are called like pins (core::join_pins).

#include <algorithm>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "motor_rig.hpp"
#include "paperboat/core/graph.hpp"
#include "paperboat/core/run.hpp"
#include "paperboat/core/sample.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;

namespace {

const tk::Catalog& catalog() {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    motor_rig::add(r);
    return r;
  }();
  static const tk::Catalog c = tk::load_descriptor(
      "domain = \"rigs\"\nimport = [\"base\", \"math\", \"signal\", \"board\", \"pins\"]\n", registry);
  return c;
}

json node(const std::string& id, const std::string& type, json params = json::object()) {
  return {{"id", id}, {"type", type}, {"params", std::move(params)}};
}
json out_of_run(json n) {
  n["commented"] = true;
  return n;
}
using Wires = std::vector<std::pair<std::string, std::string>>;  // {"knob.y", "see.a"}
json flow(const std::vector<json>& nodes, const Wires& wires) {
  const auto port = [](const std::string& s) { return json{s.substr(0, s.find('.')), s.substr(s.find('.') + 1)}; };
  json edges = json::array();
  for (const auto& [from, to] : wires) edges.push_back({{"from", port(from)}, {"to", port(to)}});
  return {{"flow", "signal"}, {"nodes", nodes}, {"edges", edges}};
}
json station_of(const std::vector<std::pair<std::string, std::string>>& objects) {
  json out = json::array();
  for (const auto& [id, type] : objects) out.push_back({{"id", id}, {"type", type}});
  return {{"objects", out}};
}
const json kRig = station_of({{"rig", "motor_rig"}});

struct Ran {
  std::string status;
  std::vector<std::string> errors, warnings, said;  // the log's lines, by level
  std::map<std::string, std::vector<double>> seen;  // "scope.a": each sample
};

Ran run(const json& graph, const json& station = kRig, const json& settings = nullptr) {
  const core::Station cfg{.engine = "rigs",
                          .catalog = &catalog(),
                          .run = {.dt = 0.01, .duration = 0.5, .emit_every = 1, .real_time = false}};
  Ran out;
  const core::Records records = [&](std::span<const core::Sample> samples) {
    for (const auto& s : samples)
      if (const double* v = std::get_if<double>(&s.v))
        out.seen[std::string(s.node) + "." + std::string(s.port)].push_back(*v);
  };
  out.status = core::run(
      "r", graph, station, cfg,
      [&](const json& m) {
        if (m.value("type", "") != "log") return;
        if (m.value("level", "") == "error") out.errors.push_back(m.value("text", ""));
        if (m.value("level", "") == "warn") out.warnings.push_back(m.value("text", ""));
        if (m.value("level", "") == "info") out.said.push_back(m.value("text", ""));
      },
      nullptr, {}, settings, nullptr, nullptr, nullptr, nullptr, records);
  return out;
}

const json kScope = node("scope", "scope", {{"inputs", 3}});

// A P controller of the shaft's speed, all on pins: encoder on D2, motor driver on D9, a reading on A0.
json controller() {
  return flow(
      {node("want", "constant", {{"value", 40}}), node("sum", "sum", {{"signs", "+-"}}),
       node("gain", "gain", {{"k", 0.01}}), node("pwm", "pwm_out", {{"pin", "D9"}}),
       node("shaft", "encoder", {{"a", "D2"}, {"b", "D3"}}), node("dial", "analog_in", {{"pin", "A0"}}), kScope},
      {{"want.y", "sum.a"},
       {"shaft.speed", "sum.b"},
       {"sum.y", "gain.u"},
       {"gain.y", "pwm.u"},
       {"shaft.speed", "scope.a"},
       {"dial.y", "scope.b"},
       {"shaft.angle", "scope.c"}});
}

// The same with the rig's block on the canvas and every wire drawn.
json wired_by_hand() {
  json graph = controller();
  graph["nodes"].push_back(node("rig", "motor_rig"));
  for (const auto& [from, to] : Wires{{"pwm.sim", "rig.D9"}, {"rig.D2", "shaft.sim"}, {"rig.A0", "dial.sim"}}) {
    const json one = flow({}, {{from, to}});
    graph["edges"].push_back(one.at("edges").at(0));
  }
  return graph;
}

}  // namespace

TEST_CASE("pin blocks find the station's ports of their names, as if they were wired to them by hand") {
  const Ran joined = run(controller()), wired = run(wired_by_hand());
  INFO((joined.errors.empty() ? std::string() : joined.errors.front()));
  REQUIRE(joined.status == "done");
  REQUIRE(wired.status == "done");
  CHECK(joined.warnings.empty());
  CHECK(joined.seen.at("scope.a").back() > 10);  // the loop closes through the rig: the shaft turns
  CHECK(wired.warnings.empty());  // a wire that comes from the station itself stays, and nothing is said of it
  for (const char* port : {"scope.a", "scope.b", "scope.c"}) CHECK(joined.seen.at(port) == wired.seen.at(port));
}

TEST_CASE("the station takes the place of what a flow wired to a stand-in, and one line says which pins") {
  // the flow as it runs alone: a motor of its own behind D9 and D2, and a constant behind A0
  json alone = controller();
  alone["nodes"].push_back(node("motor", "gain", {{"k", 3}}));
  alone["nodes"].push_back(node("reading", "constant", {{"value", 0.7}}));
  for (const auto& [from, to] : Wires{{"want.y", "motor.u"}, {"motor.y", "shaft.sim"}, {"reading.y", "dial.sim"}})
    alone["edges"].push_back(flow({}, {{from, to}})["edges"][0]);
  const Ran own = run(alone, station_of({}));
  REQUIRE(own.status == "done");
  CHECK(own.seen.at("scope.b").back() == 0.7);

  const Ran joined = run(alone), plain = run(controller());
  REQUIRE(joined.status == "done");
  CHECK(joined.warnings ==
        std::vector<std::string>{"D2, A0 come from the station, not from the inputs of shaft, dial"});
  for (const char* port : {"scope.a", "scope.b", "scope.c"}) CHECK(joined.seen.at(port) == plain.seen.at(port));

  // one pin, one block
  json one = controller();
  one["nodes"].push_back(node("reading", "constant", {{"value", 0.7}}));
  one["edges"].push_back(flow({}, {{"reading.y", "dial.sim"}})["edges"][0]);
  CHECK(run(one).warnings == std::vector<std::string>{"A0 comes from the station, not from dial's input"});

  // a pin the station lacks keeps what the flow wired to it, with nothing said
  const json other = flow({node("dial", "analog_in", {{"pin", "A5"}}), node("reading", "constant", {{"value", 0.7}}),
                           node("pwm", "pwm_out", {{"pin", "D9"}}), kScope},
                          {{"reading.y", "dial.sim"}, {"reading.y", "pwm.u"}, {"dial.y", "scope.a"}});
  const Ran kept = run(other);
  REQUIRE(kept.status == "done");
  CHECK(kept.warnings.empty());
  CHECK(kept.seen.at("scope.a").back() == 0.7);
}

TEST_CASE("a wire into a stand-in that brings the station's own signal stays, through the flow's blocks too") {
  json graph = controller();
  graph["nodes"].push_back(node("rig", "motor_rig"));
  graph["nodes"].push_back(node("twice", "gain", {{"k", 2}}));
  for (const auto& [from, to] : Wires{{"rig.A0", "twice.u"}, {"twice.y", "dial.sim"}})
    graph["edges"].push_back(flow({}, {{from, to}})["edges"][0]);
  const Ran ran = run(graph), plain = run(controller());
  REQUIRE(ran.status == "done");
  CHECK(ran.warnings.empty());
  CHECK(ran.seen.at("scope.b").back() == 2 * plain.seen.at("scope.b").back());

  // but what a pin block gives is its pin's: a motor of the flow's own behind the drive makes way, although the drive
  // is given the station's signal
  const json behind = flow({node("rig", "motor_rig"), node("pwm", "pwm_out", {{"pin", "D9"}}),
                            node("motor", "gain", {{"k", 3}}), node("shaft", "encoder", {{"a", "D2"}, {"b", "D3"}})},
                           {{"rig.pushed", "pwm.u"}, {"pwm.sim", "motor.u"}, {"motor.y", "shaft.sim"}});
  CHECK(run(behind).warnings == std::vector<std::string>{"D2 comes from the station, not from shaft's input"});
}

TEST_CASE("a flow with the station's block on the canvas is joined the same, and a wire of the flow's into it wins") {
  // the block is there and nothing is wired to it
  json placed = controller();
  placed["nodes"].push_back(node("rig", "motor_rig"));
  const Ran there = run(placed);
  CHECK(there.seen.at("scope.a").back() > 10);
  CHECK(there.seen.at("scope.a") == run(controller()).seen.at("scope.a"));

  // D9 is wired by hand: the two blocks on D9 don't claim it, and the rig reads the flow's own wire
  const json by_hand = flow({node("half", "constant", {{"value", 0.5}}), node("rig", "motor_rig"),
                             node("one", "pwm_out", {{"pin", "D9"}}), node("two", "pwm_out", {{"pin", "D9"}}), kScope},
                            {{"half.y", "rig.D9"}, {"half.y", "one.u"}, {"half.y", "two.u"}, {"rig.drive", "scope.a"}});
  const Ran ran = run(by_hand);
  REQUIRE(ran.status == "done");
  CHECK(ran.seen.at("scope.a").back() == 0.5);
}

TEST_CASE("a flow without a pin block is never joined, whatever the station's ports are called") {
  // D1 is what people call a disturbance, A0 an amplitude: with no pin in the flow they are that
  const json station = station_of({{"rig", "disturbed_rig"}});
  const json graph = flow({node("rig", "disturbed_rig"), out_of_run(node("off", "pwm_out", {{"pin", "D9"}})), kScope},
                          {{"rig.drive", "scope.a"}, {"rig.pushed", "scope.b"}});
  const Ran ran = run(graph, station);
  REQUIRE(ran.status == "done");
  CHECK(ran.warnings.empty());
  CHECK(ran.seen.at("scope.a").back() == 0);  // D9 isn't open either
  CHECK(ran.seen.at("scope.b").back() == 0);  // D1 reads what it always read
  auto objects = core::make_station(station, catalog());
  CHECK_FALSE(core::join_pins(graph, catalog(), objects).has_value());

  // one pin block and every D and A is a pin: a disturbance beside a real rig needs another name
  json with = graph;
  with["nodes"].push_back(node("dial", "analog_in", {{"pin", "A0"}}));
  const Ran pinned = run(with, station);
  REQUIRE(pinned.status == "done");
  CHECK(pinned.seen.at("scope.b").back() == -1);
}

TEST_CASE("an input of the station that is a pin and that no block drives is open: -1") {
  const json dial = node("dial", "analog_in", {{"pin", "A0"}});  // a pin block, on another pin than D9
  const json alone =
      flow({dial, node("rig", "motor_rig"), kScope}, {{"rig.drive", "scope.a"}, {"rig.pushed", "scope.b"}});
  const Ran open = run(alone);
  REQUIRE(open.status == "done");
  CHECK(open.seen.at("scope.a").back() == -1);
  CHECK(open.seen.at("scope.b").back() == 0);  // "load" is no pin: unwired, it reads 0 as ever

  // a commented out pin block drives nothing: its pin is open, and another block can have it
  const json off = flow({node("half", "constant", {{"value", 0.5}}),
                         out_of_run(node("off", "pwm_out", {{"pin", "D9"}})), dial, node("rig", "motor_rig"), kScope},
                        {{"half.y", "off.u"}, {"rig.drive", "scope.a"}});
  CHECK(run(off).seen.at("scope.a").back() == -1);
  json both = off;
  both["nodes"].push_back(node("on", "pwm_out", {{"pin", "D9"}}));
  both["edges"].push_back(flow({}, {{"half.y", "on.u"}})["edges"][0]);
  CHECK(run(both).seen.at("scope.a").back() == 0.5);
}

TEST_CASE("a button to ground reads behind the pins as on a board, with the pull-up and without it") {
  const auto with = [](json params) {
    params["pin"] = "D4";
    return run(flow({node("button", "digital_in", params), node("rig", "button_rig"), kScope},
                    {{"button.y", "scope.a"}, {"rig.told", "scope.b"}}),
               station_of({{"rig", "button_rig"}}));
  };
  for (const json& params : {json::object(), json{{"pull_up", true}}}) {  // on by default
    const Ran up = with(params);
    INFO(params.dump() << (up.errors.empty() ? std::string() : up.errors.front()));
    REQUIRE(up.status == "done");
    CHECK(up.seen.at("scope.b").back() == -2);
    CHECK(up.seen.at("scope.a").front() == 0);  // released
    CHECK(up.seen.at("scope.a").back() == 1);  // pressed: the pin is low, and the block gives 1
    // the block that turns the reading round is none of the flow's: a run doesn't name it
    REQUIRE_FALSE(up.said.empty());
    for (const auto& line : up.said) CHECK(line.find("Map Range") == std::string::npos);
  }
  // without it nothing holds the pin up: a switch to ground never makes it high
  const Ran off = with({{"pull_up", false}});
  REQUIRE(off.status == "done");
  CHECK(off.seen.at("scope.b").back() == -1);
  for (const double y : off.seen.at("scope.a")) CHECK(y == 0);
}

TEST_CASE("a station's block that is commented out is left alone by the pins") {
  json graph = controller();
  graph["nodes"].push_back(out_of_run(node("rig", "motor_rig")));
  const Ran ran = run(graph);
  REQUIRE(ran.status == "done");
  CHECK(ran.seen.at("scope.a").back() == 0);
  CHECK(ran.warnings.empty());
}

TEST_CASE("two pin blocks on one pin of the station are refused by both names") {
  const json graph =
      flow({node("left", "pwm_out", {{"pin", "D9"}}), node("right", "servo", {{"pin", "D9"}}), kScope}, {});
  const Ran ran = run(graph);
  CHECK(ran.status == "failed");
  REQUIRE(ran.errors.size() == 1);
  CHECK(ran.errors[0].find("left and right are both on D9") != std::string::npos);
}

TEST_CASE("a pin the station lacks gives one line that says which pins it has, and the run goes on") {
  // the encoder's first pin is what joins it: with A on D3 and B on D2, the station's D2 is not its port
  const json graph =
      flow({node("shaft", "encoder", {{"a", "D3"}, {"b", "D2"}}), node("lamp", "digital_out", {{"pin", "D13"}}),
            node("half", "constant", {{"value", 0.5}}), node("pwm", "pwm_out", {{"pin", "D9"}}), kScope},
           {{"half.y", "lamp.u"}, {"half.y", "pwm.u"}, {"shaft.speed", "scope.a"}});
  const Ran ran = run(graph);
  REQUIRE(ran.status == "done");
  CHECK(ran.seen.at("scope.a").back() == 0);
  CHECK(ran.warnings == std::vector<std::string>{"shaft: the station has no output D3 (it has D9, D2, A0)",
                                                 "lamp: the station has no input D13 (it has D9, D2, A0)"});
}

TEST_CASE("a pin joined to a port of another width is refused as a wire would be") {
  const json graph = flow({node("pwm", "pwm_out", {{"pin", "D9"}}), kScope}, {});
  const Ran ran = run(graph, station_of({{"rig", "wide_rig"}}));
  CHECK(ran.status == "failed");
  REQUIRE(ran.errors.size() == 1);
  CHECK(ran.errors[0].find("pwm.sim -> rig.D9") != std::string::npos);
}

TEST_CASE("two station objects with one output's name can't both give it to a block") {
  const json graph = flow({node("dial", "analog_in", {{"pin", "A0"}}), kScope}, {{"dial.y", "scope.a"}});
  const Ran ran = run(graph, station_of({{"rig", "motor_rig"}, {"other", "motor_rig"}}));
  CHECK(ran.status == "failed");
  REQUIRE(ran.errors.size() == 1);
  CHECK(ran.errors[0].find("rig and other both have an output A0") != std::string::npos);
}

TEST_CASE("a station with no port called like a pin, and a board's program, leave the flow as it is") {
  auto plain = core::make_station(station_of({{"rig", "plain_rig"}}), catalog());
  CHECK_FALSE(core::join_pins(controller(), catalog(), plain).has_value());
  auto rig = core::make_station(kRig, catalog());
  CHECK(core::join_pins(controller(), catalog(), rig).has_value());
  CHECK(core::prepare_graph(controller(), catalog(), rig).nodes.contains("rig"));
  // a program has the real pins behind them (Run::on_real_pins): nothing on this computer is joined
  CHECK_FALSE(core::prepare_graph(controller(), catalog(), rig, false).nodes.contains("rig"));
}

TEST_CASE("a flow without a pin block has no choice of what is behind the pins") {
  const json station = station_of({{"rig", "disturbed_rig"}});  // an input D1, an output A0
  const json graph = flow({node("rig", "disturbed_rig"), kScope}, {{"rig.pushed", "scope.a"}});
  auto objects = core::make_station(station, catalog());
  CHECK_FALSE(core::has_pin_ports(graph, catalog(), objects));
  const Ran ran = run(graph, station, {{"behind", "real"}});
  CHECK(ran.status == "done");
  CHECK(ran.errors.empty());

  json with = graph;
  with["nodes"].push_back(node("dial", "analog_in", {{"pin", "A0"}}));
  CHECK(core::has_pin_ports(with, catalog(), objects));
}

TEST_CASE("this computer has no real pins: a run of them is refused where the station has ports called like pins") {
  const json real = {{"behind", "real"}};
  const Ran refused = run(controller(), kRig, real);
  CHECK(refused.status == "failed");
  CHECK(refused.errors ==
        std::vector<std::string>{"this computer has no real pins: run the flow on a board, or choose Model"});
  // a station without such ports has nothing to choose between: the setting changes nothing
  const json plain = flow({node("half", "constant", {{"value", 0.5}}), node("pwm", "pwm_out", {{"pin", "D9"}})},
                          {{"half.y", "pwm.u"}});
  CHECK(run(plain, station_of({{"rig", "plain_rig"}}), real).status == "done");
}

TEST_CASE("Tune follows a loop through the pins as it follows one that is wired by hand") {
  const json parts =
      flow({node("want", "constant", {{"value", 40}}), node("sum", "sum", {{"signs", "+-"}}), node("pid", "pid"),
            node("pwm", "pwm_out", {{"pin", "D9"}}), node("shaft", "encoder", {{"a", "D2"}, {"b", "D3"}})},
           {{"want.y", "sum.a"}, {"shaft.speed", "sum.b"}, {"sum.y", "pid.e"}, {"pid.u", "pwm.u"}});
  json by_hand = parts;
  by_hand["nodes"].push_back(node("rig", "motor_rig"));
  for (const auto& [from, to] : Wires{{"pwm.sim", "rig.D9"}, {"rig.D2", "shaft.sim"}})
    by_hand["edges"].push_back(flow({}, {{from, to}})["edges"][0]);
  const core::Station cfg{.engine = "rigs", .catalog = &catalog(), .run = {.dt = 0.01}};
  const auto tuned = [&](const json& graph) {
    return core::analyse({{"type", "tune.request"}, {"id", "t"}, {"pid", "pid"}, {"graph", graph}}, cfg, kRig,
                         json::array());
  };
  const json through_pins = tuned(parts), through_wires = tuned(by_hand);
  CHECK(through_pins == through_wires);
  CHECK(through_pins.dump().find("doesn't come back") == std::string::npos);
}

TEST_CASE("Tune reads a measured plant of a joined flow, with pins that are open or held") {
  const core::Station cfg{.engine = "rigs", .catalog = &catalog(), .run = {.dt = 0.01}};
  const auto asked = [&](const json& reads, const std::string& port, const std::string& rig) {
    const json graph = flow({node("want", "constant", {{"value", 1}}), node("sum", "sum", {{"signs", "+-"}}),
                             node("pid", "pid"), reads, node("lamp", "pwm_out", {{"pin", "D13"}})},
                            {{"want.y", "sum.a"}, {port, "sum.b"}, {"sum.y", "pid.e"}, {"pid.u", "lamp.u"}});
    return core::analyse({{"type", "tune.request"},
                          {"id", "t"},
                          {"pid", "pid"},
                          {"graph", graph},
                          {"plant", {{"num", {2}}, {"den", {1, 1}}}}},
                         cfg, station_of({{"rig", rig}}), json::array());
  };
  // the motor's D9 is open; the button's D4 is held, and its reading turned round
  const json open = asked(node("shaft", "encoder", {{"a", "D2"}, {"b", "D3"}}), "shaft.speed", "motor_rig");
  const json held = asked(node("button", "digital_in", {{"pin", "D4"}}), "button.y", "button_rig");
  for (const json& answer : {open, held}) {
    INFO(answer.dump());
    CHECK_FALSE(answer.contains("error"));
  }
}
