// A block with a sample time of its own and an offset takes its first sample at the offset, also when that is later
// than one sample time, and gives its initial value until then.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "flow_run.hpp"

using flow_run::json;
using flow_run::node;
using flow_run::wire;

namespace {

constexpr double kPeriod = 0.1, kInitial = 3;

struct Case {
  std::string type;
  json params;
  // what it gives once it took `n` samples of u = t, the first at `offset`
  double (*gives)(int n, double offset);
};

double sample(int k, double offset) { return offset + (k - 1) * kPeriod; }  // the k-th: 1, 2, …
double sum(int n, double offset) {
  double all = 0;
  for (int k = 1; k <= n; ++k) all += sample(k, offset);
  return all;
}
double held(int n, double offset) { return n == 0 ? kInitial : sample(n, offset); }
double delayed(int n, double offset) { return n <= 1 ? kInitial : sample(n - 1, offset); }

const std::vector<Case>& cases() {
  static const std::vector<Case> all = {
      {"unit_delay", {{"initial", kInitial}}, delayed},
      {"rate_transition", {{"initial", kInitial}, {"mode", "hold"}}, held},
      {"rate_transition", {{"initial", kInitial}, {"mode", "delay"}}, delayed},
      {"discrete_integrator",
       {{"initial", kInitial}, {"method", "forward"}},
       [](int n, double o) { return kInitial + kPeriod * sum(std::max(0, n - 1), o); }},
      {"discrete_integrator",
       {{"initial", kInitial}, {"method", "backward"}},
       [](int n, double o) { return kInitial + kPeriod * sum(n, o); }},
      {"discrete_integrator",
       {{"initial", kInitial}, {"method", "trapezoid"}},
       [](int n, double o) { return kInitial + kPeriod * (sum(n, o) + sum(std::max(0, n - 1), o)) / 2; }},
      {"zoh", json::object(), [](int n, double o) { return n == 0 ? 0 : sample(n, o); }},  // it has no initial value
  };
  return all;
}

}  // namespace

TEST_CASE("a sampled block takes its first sample at its offset and gives its initial value until then") {
  for (const auto& c : cases()) {
    for (const double offset : {0.0, 0.05, 0.1, 0.25}) {
      json params = c.params;
      params["sample_time"] = kPeriod;
      params["sample_offset"] = offset;
      INFO(c.type << " " << params.dump());
      // a Gain after it takes its rate, and shows the same
      const auto run =
          flow_run::run({node("ramp", "ramp", {{"slope", 1}}), node("b", c.type, params), node("y", "graph"),
                         node("gain", "gain", {{"k", 1}}), node("after", "graph")},
                        {wire("ramp.y", "b.u"), wire("b.y", "y.in"), wire("b.y", "gain.u"), wire("gain.y", "after.in")},
                        "signal", nullptr, {{"duration", 0.6}});
      REQUIRE(run.status == "done");
      std::size_t shown = 0;
      for (const auto& m : run.messages) {
        if (m["type"] == "run.sample_times") CHECK(m["nodes"]["b"].value("offset", 0.0) == offset);
        if (m["type"] != "signal") continue;
        const double t = m["t"];
        INFO(m["node"] << " at " << t << " s");
        const int taken = t < offset - 1e-9 ? 0 : static_cast<int>(std::floor((t - offset) / kPeriod + 1e-6)) + 1;
        CHECK(std::abs(m["v"].get<double>() - c.gives(taken, offset)) < 1e-9);
        ++shown;
      }
      CHECK(shown >= 14);  // each hit at least, in both
    }
  }
}

TEST_CASE("before its first sample a sampled block gives its initial value for each element of a vector") {
  const auto run = flow_run::run(
      {node("a", "constant", {{"value", 7}}), node("m", "mux", {{"names", "p q"}}),
       node("b", "rate_transition", {{"initial", 3}, {"sample_time", 0.1}, {"sample_offset", 0.03}}),
       node("d", "demux", {{"names", "p q"}}), node("y", "graph")},
      {wire("a.y", "m.p"), wire("a.y", "m.q"), wire("m.y", "b.u"), wire("b.y", "d.u"), wire("d.q", "y.in")}, "signal",
      nullptr, {{"duration", 0.05}});
  INFO(run.said("error"));
  REQUIRE(run.status == "done");
  const auto shown = run.all("y");
  REQUIRE(shown.size() >= 2);
  CHECK(shown.front() == json(3.0));
  CHECK(shown.back() == json(7.0));
}

TEST_CASE("a sample offset below 0 is refused") {
  const auto run =
      flow_run::run(json::array({node("b", "zoh", {{"sample_time", 0.1}, {"sample_offset", -0.05}})}), json::array());
  CHECK(run.status == "failed");
  CHECK(run.said("error").find("b: sample_offset: expected 0 or more") != std::string::npos);
}
