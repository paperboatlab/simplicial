// Late in a run, two times 1e-9 of it apart are not the same one (#1175): a fast signal gives all its edges, a sampled
// block is hit at its own times only, and the clock stays on its grid.
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <string>
#include <vector>

#include "flow_run.hpp"

using flow_run::json;
using flow_run::node;
using flow_run::wire;

TEST_CASE("a 20 kHz Pulse gives all its edges at t = 1e5 s") {
  for (const double delay : {1e3, 1e5}) {
    INFO("from " << delay << " s");
    const auto run = flow_run::run({node("p", "pulse", {{"period", 5e-5}, {"delay", delay}}), node("y", "graph")},
                                   {wire("p.y", "y.in")}, "signal", nullptr,
                                   {{"dt", delay / 10 + 0.001}, {"duration", delay + 0.01}}, 1);
    REQUIRE(run.status == "done");
    int changes = 0;
    double was = 0;
    for (const auto& v : run.all("y")) {
      changes += v.get<double>() != was;
      was = v.get<double>();
    }
    CHECK(changes >= 400);  // 200 periods, and the rise at the end's own time or not
    CHECK(changes <= 401);
  }
}

// `b` is hit 0.5 ms before each of `a`'s own times, which 1e-9 of the time takes for them from t = 5e5 s on
TEST_CASE("a sampled block late in a run takes its samples at its own times only") {
  const auto run = flow_run::run(
      {node("ramp", "ramp", {{"slope", 1}}), node("a", "zoh", {{"sample_time", 100}}),
       node("b", "zoh", {{"sample_time", 100}, {"sample_offset", 99.9995}}), node("ya", "graph"), node("yb", "graph")},
      {wire("ramp.y", "a.u"), wire("ramp.y", "b.u"), wire("a.y", "ya.in"), wire("b.y", "yb.in")}, "signal", nullptr,
      {{"dt", 100}, {"duration", 1e6}}, 1);
  REQUIRE(run.status == "done");
  const auto a = run.all("ya"), b = run.all("yb");
  REQUIRE(a.size() > 10000);
  for (const auto& v : a) REQUIRE(std::abs(std::remainder(v.get<double>(), 100.0)) < 1e-6);
  for (const auto& v : b)
    if (v.get<double>() != 0) REQUIRE(std::abs(std::remainder(v.get<double>() - 99.9995, 100.0)) < 1e-6);
  CHECK(a.back().get<double>() > 1e6 - 150);
}

// Once an event has ended a step between the clock's hits (the Step's edge), the run's time is added up step by step.
TEST_CASE("the clock keeps its grid late in a run") {
  constexpr double kDt = 10000.1;
  const auto run = flow_run::run({node("s", "step", {{"at", 1.5}}), node("y", "graph")}, {wire("s.y", "y.in")},
                                 "signal", nullptr, {{"dt", kDt}, {"duration", 3000 * kDt}}, 1);
  REQUIRE(run.status == "done");
  std::vector<double> at;
  for (const auto& m : run.messages)
    if (m["type"] == "signal" && m["node"] == "y") at.push_back(m["t"]);
  CHECK(at.size() == 3002);  // every hit and the edge: no step of a rounding between
  for (const double t : at)
    if (t != 1.5) REQUIRE(std::abs(std::remainder(t, kDt)) < 1e-8);  // the rounding of k·dt, 4 ns at 3e7 s
}
