// A limited Integrator reaches its limit, stays exactly there while its input pushes against it, and leaves it at the
// moment the input turns.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

#include "flow_run.hpp"
#include "paperboat/toolkit/solve.hpp"

using flow_run::json;
using flow_run::node;
using flow_run::wire;

namespace {

// The largest error of what the Integrator shows of `source` against `expected`; the run must not chatter.
double off(const json& source, const json& params, const json& settings, double (*expected)(double t)) {
  const auto run = flow_run::run({source, node("i", "integrator", params), node("y", "graph")},
                                 {wire("s.y", "i.u"), wire("i.y", "y.in")}, "signal", nullptr, settings);
  INFO(run.said("error"));
  REQUIRE(run.status == "done");
  CHECK(run.said("warn").empty());
  double most = 0;
  std::size_t n = 0;
  for (const auto& m : run.messages) {
    if (m["type"] != "signal") continue;
    ++n;
    most = std::max(most, std::abs(m["v"].get<double>() - expected(m["t"])));
  }
  CHECK(n > 10);
  CHECK(n < 250);  // a step for each clock step and one for each limit reached or left, not ever smaller ones
  return most;
}

// ∫ sin 2πt between -0.05 and 0.2: up to 0.2, held to 0.5 s, down to -0.05, held to 1 s, and up again
double wave(double t) {
  const double turn = 2 * std::numbers::pi;
  if (t <= 0.5) return std::min(0.2, (1 - std::cos(turn * t)) / turn);
  if (t <= 1) return std::max(-0.05, 0.2 - (1 + std::cos(turn * t)) / turn);
  return std::min(0.2, -0.05 + (1 - std::cos(turn * t)) / turn);
}

}  // namespace

TEST_CASE("a limited Integrator reaches its limit and stays there, on every solver") {
  const json half = node("s", "constant", {{"value", 0.5}});
  for (const auto& solver : paperboat::toolkit::solve::names()) {
    if (solver == "discrete") continue;
    INFO(solver);
    const json settings = {{"duration", 0.6}, {"solver", solver}};
    // reached at 0.3 s, a clock step, and at 0.305 s, between two
    CHECK(off(half, {{"limit", 1}, {"lower", -1}, {"upper", 0.15}}, settings,
              [](double t) { return std::min(0.5 * t, 0.15); }) < 1e-7);
    CHECK(off(half, {{"limit", 1}, {"lower", -1}, {"upper", 0.1525}}, settings,
              [](double t) { return std::min(0.5 * t, 0.1525); }) < 1e-7);
    // on a solver of its own
    CHECK(off(half, {{"limit", 1}, {"lower", -1}, {"upper", 0.1525}, {"solver", solver}}, {{"duration", 0.6}},
              [](double t) { return std::min(0.5 * t, 0.1525); }) < 1e-7);
  }
}

TEST_CASE("a limited Integrator leaves its limit when its input turns") {
  const json sine = node("s", "sine", {{"amplitude", 1}, {"frequency", 1}});
  const json limits = {{"limit", 1}, {"lower", -0.05}, {"upper", 0.2}};
  CHECK(off(sine, limits, {{"duration", 1.5}, {"solver", "rk4"}}, wave) < 1e-8);
  CHECK(off(sine, limits,
            {{"duration", 1.5}, {"solver", "rk45"}, {"solver_options", {{"rtol", 1e-9}, {"atol", 1e-12}}}},
            wave) < 1e-7);
}
