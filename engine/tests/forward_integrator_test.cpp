// The Discrete integrator in a feedback loop: with method forward its output is the sum before this sample's input, so
// a loop through that input runs without a Unit delay. Its reset still acts at once.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "flow_run.hpp"

using flow_run::json;
using flow_run::node;
using flow_run::wire;

namespace {

// `y` shown at each sample k·period of `run`, by k.
std::vector<double> at_samples(const flow_run::Result& run, double period, const std::string& monitor = "y") {
  std::vector<double> out;
  for (const auto& m : run.messages) {
    if (m["type"] != "signal" || m["node"] != monitor) continue;
    const double k = m["t"].get<double>() / period;
    if (std::abs(k - std::round(k)) < 1e-6 && std::llround(k) == static_cast<long long>(out.size()))
      out.push_back(m["v"]);
  }
  return out;
}

// y' = 1 - y, sampled: the integrator `i` on 1 - y
const json kLoop = {wire("one.y", "less.a"), wire("i.y", "back.u"), wire("back.y", "less.b"), wire("less.y", "i.u"),
                    wire("i.y", "y.in")};
json loop_nodes(json params) {
  return {node("one", "constant", {{"value", 1}}), node("less", "sum"), node("back", "gain", {{"k", -1}}),
          node("i", "discrete_integrator", std::move(params)), node("y", "graph")};
}

void same(const std::vector<double>& shown, std::size_t n, const std::function<double(std::size_t)>& expected) {
  REQUIRE(shown.size() >= n);
  for (std::size_t k = 0; k < n; ++k) {
    INFO("sample " << k);
    CHECK(std::abs(shown[k] - expected(k)) < 1e-9);
  }
}

}  // namespace

TEST_CASE("a feedback loop through a Discrete integrator runs, at the clock and at a sample time of its own") {
  for (const double period : {0.01, 0.1}) {
    INFO("every " << period << " s");
    const json params = {{"sample_time", period == 0.01 ? 0.0 : period}, {"initial", 0.25}};
    const auto run = [&](const char* method) {
      json with = params;
      with["method"] = method;
      auto out = flow_run::run(loop_nodes(with), kLoop, "signal", nullptr, {{"duration", 10 * period}});
      INFO(method << ": " << out.said("error"));
      REQUIRE(out.status == "done");
      return at_samples(out, period);
    };
    // forward: y[k+1] = y[k] + T (1 - y[k])
    same(run("forward"), 11, [&](std::size_t k) { return 1 - 0.75 * std::pow(1 - period, static_cast<double>(k)); });
    // backward: y[k] = y[k-1] + T (1 - y[k]), from the first sample on
    same(run("backward"), 11,
         [&](std::size_t k) { return 1 - 0.75 / std::pow(1 + period, static_cast<double>(k + 1)); });
  }
}

TEST_CASE("a Relay on a Discrete integrator turns it round at both limits") {
  // y goes up at 1 per second until the relay sees 0.025, then down until it sees -0.015
  const auto run = flow_run::run(
      {node("i", "discrete_integrator"),
       node("relay", "relay", {{"on_at", 0.025}, {"off_at", -0.015}, {"on_value", -1}, {"off_value", 1}}),
       node("y", "graph")},
      {wire("i.y", "relay.u"), wire("relay.y", "i.u"), wire("i.y", "y.in")}, "signal", nullptr, {{"duration", 0.3}});
  INFO(run.said("error"));
  REQUIRE(run.status == "done");
  double y = 0, slope = 1;
  same(at_samples(run, 0.01), 31, [&](std::size_t k) {
    if (k > 0) y += 0.01 * slope;
    if (y > 0.025) slope = -1;
    if (y < -0.015) slope = 1;
    return y;
  });
}

TEST_CASE("a Discrete integrator's reset acts at once, in a loop too") {
  // reset from 0.05 s on: 0.25 from that very sample
  json nodes = loop_nodes({{"initial", 0.25}}), edges = kLoop;
  nodes.push_back(node("when", "step", {{"at", 0.05}}));
  edges.push_back(wire("when.y", "i.reset"));
  const auto run = flow_run::run(nodes, edges, "signal", nullptr, {{"duration", 0.1}});
  INFO(run.said("error"));
  REQUIRE(run.status == "done");
  same(at_samples(run, 0.01), 11,
       [](std::size_t k) { return k >= 5 ? 0.25 : 1 - 0.75 * std::pow(0.99, static_cast<double>(k)); });
}

TEST_CASE("a Discrete integrator in a loop takes a vector, one sum per element") {
  const auto run =
      flow_run::run({node("p", "constant", {{"value", 1}}), node("q", "constant", {{"value", 2}}),
                     node("m", "mux", {{"names", "p q"}}), node("less", "sum"), node("back", "gain", {{"k", -1}}),
                     node("i", "discrete_integrator"), node("d", "demux", {{"names", "p q"}}), node("y", "graph")},
                    {wire("p.y", "m.p"), wire("q.y", "m.q"), wire("m.y", "less.a"), wire("i.y", "back.u"),
                     wire("back.y", "less.b"), wire("less.y", "i.u"), wire("i.y", "d.u"), wire("d.q", "y.in")},
                    "signal", nullptr, {{"duration", 0.1}});
  INFO(run.said("error"));
  REQUIRE(run.status == "done");
  same(at_samples(run, 0.01), 11, [](std::size_t k) { return 2 - 2 * std::pow(0.99, static_cast<double>(k)); });
}

TEST_CASE("in a Step flow a Discrete integrator in a loop holds between its samples") {
  json nodes = loop_nodes({{"sample_time", 0.05}, {"initial", 0.25}}), edges = kLoop;
  nodes.push_back(node("start", "start"));
  nodes.push_back(node("wait", "wait", {{"seconds", 0.2}}));
  edges.push_back(wire("start.next", "wait.in"));
  const auto run = flow_run::run(nodes, edges, "step", nullptr, {{"duration", 1}});
  INFO(run.said("error"));
  REQUIRE(run.status == "done");
  same(at_samples(run, 0.01), 20,
       [](std::size_t k) { return 1 - 0.75 * std::pow(0.95, std::floor(static_cast<double>(k) / 5)); });
}
