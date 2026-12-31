// The pins a station's block carries (toolkit::PortDef::pin): wired straight to the flow, joined by pin blocks that
// the flow doesn't show (core::with_pin_blocks).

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
json station_of(const std::string& type) { return {{"objects", {{{"id", "rig"}, {"type", type}}}}}; }
const json kRig = station_of("motor_rig");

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

// A P controller of the shaft's speed, wired straight to the rig's pins.
json controller(double want = 0.4) {
  return flow({node("want", "constant", {{"value", want}}), node("sum", "sum", {{"signs", "+-"}}),
               node("gain", "gain", {{"k", 1}}), node("rig", "motor_rig"), kScope},
              {{"want.y", "sum.a"},
               {"rig.A0", "sum.b"},
               {"sum.y", "gain.u"},
               {"gain.y", "rig.D9"},
               {"rig.A0", "scope.a"},
               {"rig.D2", "scope.b"},
               {"rig.drive", "scope.c"}});
}

}  // namespace

TEST_CASE("a station's pins are wired straight to the flow, and each does what its kind of pin block does") {
  const Ran ran = run(controller());
  INFO((ran.errors.empty() ? std::string() : ran.errors.front()));
  REQUIRE(ran.status == "done");
  CHECK(ran.warnings.empty());
  CHECK(ran.seen.at("scope.a").back() > 0.1);  // the loop closes through the rig: the shaft turns
  CHECK(ran.seen.at("scope.b").back() == 1);  // D2 is on above a half, whatever the speed
  CHECK(ran.seen.at("scope.c").back() > 0.1);
  // a PWM pin gives 0 to 1, whatever is asked
  CHECK(run(controller(5)).seen.at("scope.c").back() == 1);
  CHECK(run(controller(-5)).seen.at("scope.c").back() == 0);
}

TEST_CASE("a pin block that the flow doesn't show stands at each pin of the station's block") {
  auto objects = core::make_station(kRig, catalog());
  const auto joined = core::with_pin_blocks(controller(), catalog(), objects);
  REQUIRE(joined);
  std::map<std::string, std::string> added;  // id: type
  for (const json& n : joined->at("nodes"))
    if (n.at("id").get<std::string>().starts_with('~')) {
      CHECK(n.at("of") == "rig");
      added[n.at("id")] = n.at("type");
    }
  CHECK(added == std::map<std::string, std::string>{
                     {"~D9 rig", "~pwm_out"}, {"~D2 rig", "~digital_in"}, {"~A0 rig", "~analog_in"}});
  CHECK_FALSE(core::with_pin_blocks(*joined, catalog(), objects));  // once
  CHECK(core::prepare_graph(controller(), catalog(), objects).nodes.at("~D9 rig").of == "rig");
  // a run says nothing of them
  for (const auto& line : run(controller()).said) CHECK(line.find('~') == std::string::npos);
}

TEST_CASE("an input of the station's that is a pin and that nothing drives is low") {
  const Ran ran = run(flow({node("rig", "motor_rig"), kScope}, {{"rig.drive", "scope.a"}, {"rig.pushed", "scope.b"}}));
  REQUIRE(ran.status == "done");
  CHECK(ran.seen.at("scope.a").back() == 0);
  CHECK(ran.seen.at("scope.b").back() == 0);  // "load" is no pin
}

TEST_CASE("a pin with a pull-up reads 1 where it is low, as a pin block's does on a board") {
  const Ran ran = run(flow({node("rig", "button_rig"), kScope}, {{"rig.D4", "scope.a"}}), station_of("button_rig"));
  INFO((ran.errors.empty() ? std::string() : ran.errors.front()));
  REQUIRE(ran.status == "done");
  CHECK(ran.seen.at("scope.a").front() == 0);  // released: the pull-up holds the pin high
  CHECK(ran.seen.at("scope.a").back() == 1);  // pressed: low
  // the block that turns the level round is none of the flow's: a run doesn't name it
  for (const auto& line : ran.said) CHECK(line.find("Map Range") == std::string::npos);
}

TEST_CASE("the station's pins count where its block is on the sheet") {
  // without the block, a pin block runs on the model the flow wires to it, on the station's pin or not
  const json alone =
      flow({node("half", "constant", {{"value", 0.5}}), node("pwm", "pwm_out", {{"pin", "D9"}}),
            node("motor", "gain", {{"k", 3}}), node("dial", "analog_in", {{"pin", "A5"}}), kScope},
           {{"half.y", "pwm.u"}, {"pwm.sim", "motor.u"}, {"motor.y", "dial.sim"}, {"dial.y", "scope.a"}});
  const Ran own = run(alone);
  REQUIRE(own.status == "done");
  CHECK(own.warnings.empty());
  CHECK(own.seen.at("scope.a").back() == 1);  // 3 of 0.5, clipped by the analog input

  auto objects = core::make_station(kRig, catalog());
  CHECK_FALSE(core::with_pin_blocks(alone, catalog(), objects));
  CHECK_FALSE(core::with_pin_blocks(flow({out_of_run(node("rig", "motor_rig"))}, {}), catalog(), objects));

  // beside the station's block, a pin block for a pin it doesn't use runs as ever
  json beside = controller();
  beside["nodes"].push_back(node("half", "constant", {{"value", 1}}));
  beside["nodes"].push_back(node("lamp", "digital_out", {{"pin", "D13"}}));
  beside["edges"].push_back(flow({}, {{"half.y", "lamp.u"}})["edges"][0]);
  const Ran both = run(beside);
  REQUIRE(both.status == "done");
  CHECK(both.warnings.empty());
  CHECK(both.seen.at("scope.a") == run(controller()).seen.at("scope.a"));
}

TEST_CASE("a pin that two blocks use is refused at the pin block, by the other's name") {
  const auto refused = [](const std::vector<json>& nodes, const std::string& said) {
    const Ran ran = run(flow(nodes, {}));
    CHECK(ran.status == "failed");
    CHECK(ran.errors == std::vector<std::string>{said});
  };
  const json rig = node("rig", "motor_rig");
  const json pwm = node("pwm", "pwm_out", {{"pin", "D9"}}), lamp = node("lamp", "digital_out", {{"pin", "D5"}});
  refused({rig, pwm}, "pwm: invalid graph: D9 is already used by motor_rig");
  refused({pwm, rig}, "pwm: invalid graph: D9 is already used by motor_rig");  // whichever was placed first
  refused({rig, node("shaft", "encoder", {{"a", "D2"}, {"b", "D3"}})},
          "shaft: invalid graph: D2 is already used by motor_rig");
  refused({lamp, node("trigger", "pwm_out", {{"pin", "D5"}})},
          "trigger: invalid graph: D5 is already used by Digital output");

  // a block that is commented out holds nothing, and a station's block that isn't on the sheet none of its pins
  for (const json& fine :
       {flow({rig, out_of_run(pwm)}, {}), flow({out_of_run(rig), pwm}, {}), flow({pwm}, {}), flow({rig, lamp}, {})})
    CHECK(run(fine).status == "done");
}

TEST_CASE("a station that was exported before its block said its pins is refused where a pin block would reach it") {
  const json station = station_of("unsaid_rig");
  const auto refused = [&](const json& pin_block, const std::string& pin) {
    const Ran ran = run(flow({pin_block}, {}), station);
    CHECK(ran.status == "failed");
    CHECK(ran.errors == std::vector<std::string>{
                            pin_block["id"].get<std::string>() + ": invalid graph: this station does not say that " +
                            pin + " is a pin: export it again, update its package, or give the port its \"pin\""});
  };
  refused(node("pwm", "pwm_out", {{"pin", "D9"}}), "D9");
  refused(node("shaft", "encoder", {{"a", "D2"}, {"b", "D3"}}), "D2");

  for (const json& fine : {flow({out_of_run(node("pwm", "pwm_out", {{"pin", "D9"}}))}, {}),
                           flow({node("lamp", "digital_out", {{"pin", "D13"}})}, {}),
                           // a block that reads D9: the station's D9 is an input
                           flow({node("dial", "digital_in", {{"pin", "D9"}})}, {}),
                           flow({node("rig", "unsaid_rig"), kScope}, {{"rig.A0", "scope.a"}})})
    CHECK(run(fine, station).status == "done");
}

TEST_CASE("there is a choice of what is behind the pins where the station says pins and the flow has one of them") {
  auto rig = core::make_station(kRig, catalog());
  auto plain = core::make_station(station_of("plain_rig"), catalog());
  const json pin = flow({node("dial", "analog_in", {{"pin", "A5"}})}, {});
  const json block = flow({node("rig", "motor_rig")}, {});
  CHECK(core::has_station_pins(pin, catalog(), rig));
  CHECK(core::has_station_pins(block, catalog(), rig));
  CHECK_FALSE(core::has_station_pins(flow({node("half", "constant")}, {}), catalog(), rig));
  CHECK_FALSE(core::has_station_pins(pin, catalog(), plain));
}

TEST_CASE("this computer has no real pins: a run of them is refused where the station's pins count") {
  const json real = {{"behind", "real"}};
  const Ran refused = run(controller(), kRig, real);
  CHECK(refused.status == "failed");
  CHECK(refused.errors ==
        std::vector<std::string>{"this computer has no real pins: run the flow on a board, or choose Model"});
  // a station without pins has nothing to choose between: the setting changes nothing
  const json plain = flow({node("half", "constant", {{"value", 0.5}}), node("pwm", "pwm_out", {{"pin", "D9"}})},
                          {{"half.y", "pwm.u"}});
  CHECK(run(plain, station_of("plain_rig"), real).status == "done");
}

TEST_CASE("Tune follows a loop through the station's pins, and reads a measured plant of such a flow") {
  const core::Station cfg{.engine = "rigs", .catalog = &catalog(), .run = {.dt = 0.01}};
  const auto loop = [](const std::string& reads, const std::string& writes, std::vector<json> also) {
    std::vector<json> nodes = {node("want", "constant", {{"value", 1}}), node("sum", "sum", {{"signs", "+-"}}),
                               node("pid", "pid")};
    nodes.insert(nodes.end(), also.begin(), also.end());
    return flow(nodes, {{"want.y", "sum.a"}, {reads, "sum.b"}, {"sum.y", "pid.e"}, {"pid.u", writes}});
  };
  const auto asked = [&](const json& graph, const std::string& type, const json& plant = nullptr) {
    json request = {{"type", "tune.request"}, {"id", "t"}, {"pid", "pid"}, {"graph", graph}};
    if (!plant.is_null()) request["plant"] = plant;
    return core::analyse(request, cfg, station_of(type), json::array());
  };
  const json through = asked(loop("rig.A0", "rig.D9", {node("rig", "motor_rig")}), "motor_rig");
  INFO(through.dump());
  // the loop is followed to the motor, which has no linear model: its plant can be measured
  CHECK(through.value("block", "") == "rig");
  CHECK(through.value("measurable", false));
  CHECK(through.dump().find("doesn't come back") == std::string::npos);

  // the motor's D9 is low; the button's D4 is read turned round
  const json plant = {{"num", {2}}, {"den", {1, 1}}};
  const json lamp = node("lamp", "pwm_out", {{"pin", "D13"}});
  const json open = asked(loop("rig.A0", "lamp.u", {lamp, node("rig", "motor_rig")}), "motor_rig", plant);
  const json held = asked(loop("rig.D4", "lamp.u", {lamp, node("rig", "button_rig")}), "button_rig", plant);
  for (const json& answer : {open, held}) {
    INFO(answer.dump());
    CHECK_FALSE(answer.contains("error"));
  }
}
