// A vector into a continuous block (an Integrator, a Transfer function…): the run's solver integrates it, one state for
// each element, as it integrates that many blocks fed one number each.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>
#include <vector>

#include "flow_run.hpp"

using flow_run::json;
using flow_run::node;
using flow_run::wire;

namespace {

struct Case {
  std::string type;
  json params;
  std::string in = "u", out = "y";
  std::string pulsed = {};  // an input that a Pulse feeds, the same for each element
};

// (time, value) of `monitor`
std::vector<std::pair<double, double>> shown(const flow_run::Result& run, const std::string& monitor) {
  std::vector<std::pair<double, double>> out;
  for (const auto& m : run.messages)
    if (m["type"] == "signal" && m["node"] == monitor) out.emplace_back(m["t"], m["v"]);
  return out;
}

}  // namespace

TEST_CASE("a vector into a continuous block is integrated by the run's solver, as one block for each element") {
  const std::vector<Case> cases = {
      {"integrator", {{"initial", 0.5}}},
      {"integrator", {{"limit", 1}, {"lower", -0.1}, {"upper", 0.2}}},
      {"integrator", {{"initial", 0.5}}, "u", "y", "reset"},
      {"transfer_fn", {{"num", "1"}, {"den", "1 2 5"}}},
      {"zpk", {{"zeros", "-3"}, {"poles", "-1 -2"}, {"gain", 2}}},
      {"derivative", {{"tau", 0.1}, {"realize", "solver"}}},
      {"pid", {{"kp", 2}, {"ki", 3}, {"kd", 0.1}, {"n", 20}}, "e", "u"},
      {"pid", {{"kp", 1}, {"ki", 5}, {"u_min", -0.5}, {"u_max", 0.5}}, "e", "u"},
      {"pid", {{"kp", 1}, {"ki", 5}, {"external_gains", 1}}, "e", "u", "ki"},
  };
  for (const auto& c : cases)
    for (const std::string solver : {"rk4", "rk45"}) {
      INFO(c.type << " " << c.params.dump() << " on " << solver
                  << (c.pulsed.empty() ? "" : ", a pulse into " + c.pulsed));
      json nodes = {node("p", "sine", {{"amplitude", 1}, {"frequency", 1}}),
                    node("q", "sine", {{"amplitude", 0.4}, {"frequency", 2.5}}),
                    node("m", "mux", {{"names", "p q"}}),
                    node("both", c.type, c.params),
                    node("d", "demux", {{"names", "p q"}}),
                    node("one", c.type, c.params),
                    node("two", c.type, c.params)};
      json edges = {wire("p.y", "m.p"),           wire("q.y", "m.q"),         wire("m.y", "both." + c.in),
                    wire("both." + c.out, "d.u"), wire("p.y", "one." + c.in), wire("q.y", "two." + c.in)};
      if (!c.pulsed.empty()) {
        nodes.push_back(node("back", "pulse", {{"period", 0.3}, {"width", 10}, {"delay", 0.25}}));
        for (const std::string at : {"both", "one", "two"}) edges.push_back(wire("back.y", at + "." + c.pulsed));
      }
      for (const auto& [monitor, from] : std::vector<std::pair<std::string, std::string>>{
               {"vp", "d.p"}, {"vq", "d.q"}, {"sp", "one." + c.out}, {"sq", "two." + c.out}}) {
        nodes.push_back(node(monitor, "graph"));
        edges.push_back(wire(from, monitor + ".in"));
      }
      const auto run = flow_run::run(nodes, edges, "signal", nullptr, {{"duration", 1}, {"solver", solver}});
      INFO(run.said("error"));
      REQUIRE(run.status == "done");
      for (const std::string at : {"p", "q"}) {
        const auto vector = shown(run, "v" + at), number = shown(run, "s" + at);
        REQUIRE(vector.size() == number.size());
        REQUIRE(vector.size() > 50);
        double off = 0, most = 0;
        for (std::size_t k = 0; k < vector.size(); ++k) {
          REQUIRE(vector[k].first == number[k].first);
          off = std::max(off, std::abs(vector[k].second - number[k].second));
          most = std::max(most, std::abs(number[k].second));
        }
        CHECK(off < 1e-9);
        CHECK(most > 0.005);
      }
    }
}

TEST_CASE("a feedback loop on vectors runs on the run's solver: x' = -x for each element") {
  const auto run =
      flow_run::run({node("i", "integrator", {{"initial", 1}}), node("rate", "gain", {{"k", -1}}),
                     node("zero", "constant", {{"value", 0}}), node("m", "mux", {{"names", "p q"}}), node("sum", "sum"),
                     node("d", "demux", {{"names", "p q"}}), node("y", "graph")},
                    {wire("zero.y", "m.p"), wire("zero.y", "m.q"), wire("m.y", "sum.a"), wire("i.y", "rate.u"),
                     wire("rate.y", "sum.b"), wire("sum.y", "i.u"), wire("i.y", "d.u"), wire("d.q", "y.in")},
                    "signal", nullptr, {{"duration", 1}, {"solver", "rk4"}});
  INFO(run.said("error"));
  REQUIRE(run.status == "done");
  const auto y = shown(run, "y");
  REQUIRE(y.size() == 101);
  for (const auto& [t, v] : y) CHECK(std::abs(v - std::exp(-t)) < 1e-9);
}
