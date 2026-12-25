// PID with external_gains: kp, ki and kd by wire, for a gain schedule. The switch adds the inputs (PortDef::if_param),
// and a gain that changes during a run doesn't make the output jump through the integral.

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "flow_run.hpp"
#include "paperboat/toolkit/plugin_wire.hpp"

using flow_run::json;
using flow_run::node;
using flow_run::wire;
namespace tk = paperboat::toolkit;
using Catch::Matchers::ContainsSubstring;

namespace {

json with(json params, const json& more) {
  params.update(more);
  return params;
}

flow_run::Result run(const json& flow, double duration = 6.0) {
  return flow_run::run(flow["nodes"], flow["edges"], "signal", nullptr,
                       {{"duration", duration}, {"dt", 0.01}, {"solver", "rk4"}});
}

// A Pulse chased by the PID on 1 / (s² + s + 1), its gains the settings or, `external`, the same numbers by wire.
json loop(const json& gains, const json& others, bool external) {
  json f = {{"nodes",
             {node("r", "pulse", {{"amplitude", 2.0}, {"period", 4.0}}), node("e", "sum", {{"signs", "+-"}}),
              node("plant", "transfer_fn", {{"num", "1"}, {"den", "1 1 1"}}), node("y", "graph")}},
            {"edges",
             {wire("r.y", "e.a"), wire("plant.y", "e.b"), wire("e.y", "pid.e"), wire("pid.u", "plant.u"),
              wire("plant.y", "y.in")}}};
  f["nodes"].push_back(node("pid", "pid", with(others, external ? json{{"external_gains", true}} : gains)));
  if (external)
    for (const auto& [id, value] : gains.items()) {
      f["nodes"].push_back(node("by-" + id, "constant", {{"value", value}}));
      f["edges"].push_back(wire("by-" + id + ".y", "pid." + id));
    }
  return f;
}

// What the PID gives for an error of 1 that stays, one gain going from 1 to 3 at 1 s and the others at 0; as a vector
// error of two (run by itself, one PID per element) or a number (integrated by the run).
std::vector<double> gain_step(const std::string& gain, bool vector) {
  json f = {{"nodes",
             {node("one", "constant", {{"value", 1.0}}), node("fall", "pulse", {{"amplitude", -2.0}, {"period", 2.0}}),
              node("three", "constant", {{"value", 3.0}}), node("gain", "sum"),
              node("pid", "pid", {{"kp", 0.0}, {"n", 20.0}, {"external_gains", true}}), node("u", "graph")}},
            {"edges", {wire("fall.y", "gain.a"), wire("three.y", "gain.b"), wire("gain.y", "pid." + gain)}}};
  if (vector) {
    f["nodes"].push_back(node("both", "mux", {{"names", "p q"}}));
    f["nodes"].push_back(node("each", "demux", {{"names", "p q"}}));
    for (const auto& w : {wire("one.y", "both.p"), wire("one.y", "both.q"), wire("both.y", "pid.e"),
                          wire("pid.u", "each.u"), wire("each.p", "u.in")})
      f["edges"].push_back(w);
  } else {
    f["edges"].push_back(wire("one.y", "pid.e"));
    f["edges"].push_back(wire("pid.u", "u.in"));
  }
  const auto r = run(f, 1.9);
  INFO(r.said("error"));
  REQUIRE(r.status == "done");
  std::vector<double> u;
  for (const auto& v : r.all("u")) u.push_back(v.get<double>());
  REQUIRE(u.size() > 50);
  return u;
}

double largest_change(const std::vector<double>& u) {
  double most = 0;
  for (std::size_t i = 1; i < u.size(); ++i) most = std::max(most, std::abs(u[i] - u[i - 1]));
  return most;
}

}  // namespace

TEST_CASE("the switch external_gains adds the PID's inputs kp, ki and kd") {
  const tk::BlockDef& def = tk::builtins().find("continuous/pid")->def;
  const auto inputs = [&](const tk::Values& params) {
    std::string ids;
    for (const auto& p : tk::with_dynamic_ports(def, params, {}).inputs) ids += p.id + " ";
    return ids;
  };
  CHECK(inputs({}) == "e ");
  CHECK(inputs({{"external_gains", 0.0}}) == "e ");
  CHECK(inputs({{"external_gains", 1.0}}) == "e kp ki kd ");

  // off, a wire to one is refused, as to any input a block doesn't have
  json f = loop({{"kp", 2.0}}, json::object(), true);
  f["nodes"].back() = node("by-kp", "constant");
  for (auto& n : f["nodes"])
    if (n["id"] == "pid") n["params"].erase("external_gains");
  const auto refused = run(f);
  CHECK(refused.status == "failed");
  CHECK_THAT(refused.said("error"), ContainsSubstring("kp"));
}

TEST_CASE("a port's switch is a boolean setting, told to the page and to a plugin's host") {
  std::string packages;
  for (const auto& name : tk::builtins().packages()) packages += (packages.empty() ? "\"" : ", \"") + name + "\"";
  const auto catalog = tk::load_descriptor("domain = \"f\"\nimport = [" + packages + "]\n", tk::builtins());
  std::size_t switched = 0;
  for (const auto& entry : catalog.entries)
    for (const auto* ports : {&entry.def.inputs, &entry.def.outputs})
      for (const auto& port : *ports) {
        if (port.if_param.empty()) continue;
        INFO(entry.def.type << " " << port.id);
        const auto param = std::ranges::find(entry.def.params, port.if_param, &tk::ParamDef::id);
        REQUIRE(param != entry.def.params.end());
        CHECK(param->type == "boolean");
        ++switched;
      }
  CHECK(switched >= 3);

  for (const auto& b : json::parse(tk::catalog_message(catalog))["blocks"]) {
    if (b["type"] != "pid") continue;
    CHECK_FALSE(b["inputs"][0].contains("if"));
    CHECK(b["inputs"][1]["if"] == "external_gains");
  }
  json sent = tk::plugin_wire::def_json(tk::builtins().find("continuous/pid")->def);
  CHECK(tk::plugin_wire::def_from_json(sent).inputs.at(1).if_param == "external_gains");
  sent["inputs"][1].erase("if");  // a plugin built before
  CHECK(tk::plugin_wire::def_from_json(sent).inputs.at(1).if_param.empty());
}

TEST_CASE("gains by wire give the numbers the same gains give as settings") {
  const json gains = {{"kp", 3.0}, {"ki", 1.0}, {"kd", 0.4}};
  const json limits = {{"n", 20.0}, {"u_min", -1.5}, {"u_max", 1.5}};
  for (const json& others : {json{{"n", 20.0}}, limits, with(limits, {{"anti_windup", "back_calc"}, {"kt", 2.0}})}) {
    INFO(others.dump());
    const auto set = run(loop(gains, others, false)), wired = run(loop(gains, others, true));
    INFO(wired.said("error"));
    REQUIRE(set.status == "done");
    REQUIRE(wired.status == "done");
    CHECK_THAT(wired.said("info"), !ContainsSubstring("discrete"));  // it keeps its continuous form
    CHECK(set.all("y") == wired.all("y"));
  }
  // a gain with no wire keeps its setting
  const json some = {{"kp", 3.0}}, rest = {{"ki", 1.0}, {"kd", 0.4}, {"n", 20.0}};
  CHECK(run(loop(some, rest, true)).all("y") == run(loop(gains, rest, false)).all("y"));
}

TEST_CASE("a gain that changes at a constant error doesn't make the output jump through the integral") {
  for (const bool vector : {false, true}) {
    INFO((vector ? "a vector error" : "a number"));
    // ki from 1 to 3 at 1 s: u = t, then 1 + 3 (t − 1). Were the state the sum of e alone, u would go from 1 to 3 there.
    const auto i = gain_step("ki", vector);
    CHECK(largest_change(i) < 0.2);
    CHECK(std::abs(i.back() - (1 + 3 * 0.9)) < 0.05);
    // kp from 1 to 3: the proportional part follows at once, as it must, and there is no integral to move
    const auto p = gain_step("kp", vector);
    CHECK(p.front() == 1.0);
    CHECK(p.back() == 3.0);
    // kd: an error that stays has no derivative, whatever the gain
    CHECK(largest_change(gain_step("kd", vector)) < 1e-12);
  }
}

TEST_CASE("kd by wire needs a derivative filter, and says so") {
  const auto r = run(loop({{"kp", 3.0}, {"kd", 0.4}}, json::object(), true));
  CHECK(r.status == "failed");
  CHECK_THAT(r.said("error"), ContainsSubstring("set n above 0"));
  CHECK(run(loop({{"kp", 3.0}, {"ki", 1.0}}, json::object(), true)).status == "done");  // without kd, none is needed

  const auto pid = tk::builtins().find("continuous/pid")->make({{"kp", 1.0}, {"external_gains", 1.0}}, {});
  CHECK_THROWS_WITH(pid->linearize({}), ContainsSubstring("external_gains"));
}
