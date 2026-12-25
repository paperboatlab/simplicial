// Flows with a PID as people have them: each gives the numbers it gave before (data/pid_flows.json, recorded with the
// engine of 25 December 2026). PID_FLOWS_WRITE=<file> writes what this engine gives instead.

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "flow_run.hpp"
#include "paperboat/toolkit/number.hpp"

using flow_run::json;
using flow_run::node;
using flow_run::wire;

namespace {

// r → Sum → PID → Transfer function → back to the Sum; r is a Pulse, so there is no sine of the C library in it.
json loop(const json& pid, const std::string& den = "1 1") {
  return {{"nodes",
           {node("r", "pulse", {{"amplitude", 2.0}, {"period", 4.0}}), node("e", "sum", {{"signs", "+-"}}),
            node("pid", "pid", pid), node("plant", "transfer_fn", {{"num", "1"}, {"den", den}}), node("u", "graph"),
            node("y", "graph")}},
          {"edges",
           {wire("r.y", "e.a"), wire("plant.y", "e.b"), wire("e.y", "pid.e"), wire("pid.u", "plant.u"),
            wire("pid.u", "u.in"), wire("plant.y", "y.in")}}};
}

json made_flows() {
  json all = json::object();
  all["PI"] = loop({{"kp", 2.0}, {"ki", 1.5}});
  all["PID with a filter"] = loop({{"kp", 3.0}, {"ki", 1.0}, {"kd", 0.4}, {"n", 20.0}}, "1 1 1");
  all["PID without a filter"] = loop({{"kp", 3.0}, {"ki", 1.0}, {"kd", 0.4}}, "1 1 1");
  all["limits, clamp"] = loop({{"kp", 4.0}, {"ki", 3.0}, {"u_min", -1.5}, {"u_max", 1.5}});
  all["limits, back_calc"] =
      loop({{"kp", 4.0}, {"ki", 3.0}, {"u_min", -1.5}, {"u_max", 1.5}, {"anti_windup", "back_calc"}, {"kt", 2.0}});
  // an algebraic loop through the PID, solved at the hits: u = PID(r − 0.5 u)
  all["an algebraic loop"] = {
      {"nodes",
       {node("r", "pulse", {{"period", 4.0}}), node("e", "sum", {{"signs", "+-"}}),
        node("pid", "pid", {{"kp", 2.0}, {"ki", 1.0}}), node("g", "gain", {{"k", 0.5}}), node("u", "graph")}},
      {"edges",
       {wire("r.y", "e.a"), wire("g.y", "e.b"), wire("e.y", "pid.e"), wire("pid.u", "g.u"), wire("pid.u", "u.in")}}};
  // one PID per element of a vector: the run integrates each as it does a PID on a number
  all["a vector error"] = {
      {"nodes",
       {node("r", "pulse", {{"period", 4.0}}), node("one", "constant", {{"value", 0.25}}),
        node("m", "mux", {{"names", "p q"}}),
        node("pid", "pid", {{"kp", 2.0}, {"ki", 1.0}, {"kd", 0.1}, {"n", 10.0}, {"u_min", -3.0}, {"u_max", 3.0}}),
        node("u", "display")}},
      {"edges", {wire("r.y", "m.p"), wire("one.y", "m.q"), wire("m.y", "pid.e"), wire("pid.u", "u.in")}}};
  return all;
}

const json& flows() {
  static const json all = made_flows();
  return all;
}

// What the monitors showed at 0.5 s, 1 s, 2.5 s, 4 s and 6 s.
json numbers(const json& flow) {
  const auto run = flow_run::run(flow["nodes"], flow["edges"], "signal", nullptr,
                                 {{"duration", 6.0}, {"dt", 0.01}, {"solver", "rk4"}});
  REQUIRE(run.status == "done");
  json out = json::object();
  for (const auto& m : run.messages) {
    if (m["type"] != "signal") continue;
    for (const double at : {0.5, 1.0, 2.5, 4.0, 6.0})
      if (std::abs(m["t"].get<double>() - at) < 1e-6)
        out[m["node"].get<std::string>()][paperboat::toolkit::number_text(at)] = m["v"];
  }
  return out;
}

void same(const json& got, const json& want) {
  REQUIRE(got.type() == want.type());
  if (want.is_structured()) {
    REQUIRE(got.size() == want.size());
    for (const auto& [key, value] : want.items()) {
      INFO(key);
      same(want.is_object() ? got.at(key) : got.at(std::stoul(key)), value);
    }
  } else {
    CHECK_THAT(got.get<double>(), Catch::Matchers::WithinAbs(want.get<double>(), 1e-9));
  }
}

}  // namespace

TEST_CASE("flows with a PID give the numbers they gave before") {
  if (const char* file = std::getenv("PID_FLOWS_WRITE")) {
    json now = json::object();
    for (const auto& [name, flow] : flows().items()) now[name] = numbers(flow);
    std::ofstream(file) << now.dump(1) << "\n";
    return;
  }
  std::ifstream in(std::string(PAPERBOAT_TEST_DATA) + "/pid_flows.json");
  REQUIRE(in);
  const json want = json::parse(in);
  REQUIRE(want.size() == flows().size());
  for (const auto& [name, flow] : flows().items()) {
    INFO(name);
    same(numbers(flow), want.at(name));
  }
}
