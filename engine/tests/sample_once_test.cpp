// A step that a zero crossing ended, and the one after it, may both be at a sample, within the times' rounding: the
// sample is taken once, by whichever step comes to it first. And what steps itself over the clock step doesn't go
// further than the run when a crossing ends the step sooner.
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "flow_run.hpp"
#include "paperboat/core/executor.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;
using flow_run::node;
using flow_run::wire;

namespace {

constexpr double kSlope = 0.5, kNever = 1e6;

const tk::Catalog& catalog() {
  static const tk::Catalog c = tk::load_descriptor(
      "domain = \"rig\"\nimport = [\"base\", \"board\", \"continuous\", \"discrete\", \"math\", \"signal\", \"step\"]\n",
      rig::registry());
  return c;
}

// What each monitor's inputs showed last at each time, to the microsecond: "monitor.input" → time → value.
using Shown = std::map<std::string, std::map<long long, double>>;

// 1 s of the flow at 0.01 s, in one go or, `stepped`, a step at a time, as a station's host takes it.
Shown shown(const json& graph, const std::string& solver, bool stepped = false,
            const json& station = {{"objects", json::array()}}) {
  const core::Station spec{
      .engine = "test", .catalog = &catalog(), .run = {.dt = 0.01, .duration = 1, .emit_every = 1, .real_time = false}};
  Shown out;
  std::string errors;
  const auto emit = [&](const json& m) {
    if (m["type"] == "signal" && m["v"].is_number())
      out[m["node"].get<std::string>() + "." + m.value("port", "")][std::llround(m["t"].get<double>() * 1e6)] = m["v"];
    if (m["type"] == "log" && m["level"] == "error") errors += m["text"].get<std::string>() + "\n";
  };
  std::string status;
  if (stepped) {
    core::SteppedRun run("r", graph, station, spec, emit, {{"solver", solver}});
    while (run.step()) {
    }
    status = run.status();
  } else {
    status = core::run("r", graph, station, spec, emit, nullptr, {}, {{"solver", solver}});
  }
  INFO(errors);
  REQUIRE(status == "done");
  return out;
}

// Both showed the same at every time on the clock (a crossing's own time is one more in one of them).
void same_on_the_clock(const Shown& now, const Shown& expected) {
  REQUIRE(now.size() == expected.size());
  for (const auto& [monitor, values] : expected) {
    INFO(monitor);
    std::size_t clock = 0;
    for (const auto& [us, v] : values) {
      if (us % 10'000 != 0) continue;
      ++clock;
      INFO("at " << static_cast<double>(us) * 1e-6 << " s");
      const auto it = now.at(monitor).find(us);
      REQUIRE(it != now.at(monitor).end());
      CHECK(std::abs(it->second - v) < 1e-9);
    }
    CHECK(clock == 101);
  }
}

// A block that ends a step where a ramp comes to `level`.
struct Source {
  std::string name;
  json (*nodes)(double level);
  json edges;
};
const std::vector<Source>& sources() {
  static const std::vector<Source> all = {
      {"saturation",
       [](double level) { return json::array({node("cross", "saturation", {{"min", -1}, {"max", level}})}); },
       json::array({wire("ramp.y", "cross.u")})},
      {"relay", [](double level) { return json::array({node("cross", "relay", {{"on_at", level}, {"off_at", -1}})}); },
       json::array({wire("ramp.y", "cross.u")})},
      {"signal_switch",
       [](double level) { return json::array({node("cross", "signal_switch", {{"threshold", level}})}); },
       json::array({wire("ramp.y", "cross.u2")})},
      {"absolute",
       [](double level) {
         return json{node("cross", "absolute"), node("less", "sum"), node("level", "constant", {{"value", -level}})};
       },
       json{wire("ramp.y", "less.a"), wire("level.y", "less.b"), wire("less.y", "cross.u")}},
      {"an Integrator's reset",
       [](double level) {
         return json{node("cross", "integrator"), node("less", "sum"), node("level", "constant", {{"value", -level}})};
       },
       json{wire("ramp.y", "less.a"), wire("level.y", "less.b"), wire("less.y", "cross.reset")}}};
  return all;
}

void add(json& to, const json& more) { to.insert(to.end(), more.begin(), more.end()); }

// `nodes` and `edges` beside a ramp that comes to a level at `at` s.
json beside(const Source& source, double at, json nodes, json edges, json groups = json::array()) {
  nodes.push_back(node("ramp", "ramp", {{"slope", kSlope}}));
  add(nodes, source.nodes(at == kNever ? kNever : kSlope * at));
  add(edges, source.edges);
  return {{"nodes", std::move(nodes)}, {"edges", std::move(edges)}, {"groups", std::move(groups)}};
}

// A counter: +1 at each of its samples, shown by the Scope `id`_shown.
void add_counter(json& nodes, json& edges, const std::string& id, const json& rate) {
  add(nodes, {node(id, "unit_delay", rate), node(id + "_sum", "sum"), node(id + "_shown", "scope", {{"inputs", 1}})});
  add(edges, {wire("one.y", id + "_sum.a"), wire(id + ".y", id + "_sum.b"), wire(id + "_sum.y", id + ".u"),
              wire(id + "_sum.y", id + "_shown.a")});
}

}  // namespace

TEST_CASE("a sample is taken once when another block's signal comes to a level at that moment") {
  json nodes = json::array({node("one", "constant", {{"value", 1}})}), edges = json::array();
  add_counter(nodes, edges, "tenth", {{"sample_time", 0.1}});
  add_counter(nodes, edges, "late", {{"sample_time", 0.1}, {"sample_offset", 0.03}});
  add_counter(nodes, edges, "slow", {{"sample_time", 0.25}});
  add_counter(nodes, edges, "clock", json::object());
  // a digital filter that adds its input up, at a rate and on the clock, and an Interval's pulses
  for (const auto& [id, rate] : {std::pair{"filter", 0.1}, std::pair{"clock_filter", 0.0}}) {
    const std::string name = id;
    add(nodes, {node(name, "transfer_fn", {{"num", "1 0"}, {"den", "1 -1"}, {"domain", "z"}, {"sample_time", rate}}),
                node(name + "_shown", "scope", {{"inputs", 1}})});
    add(edges, {wire("one.y", name + ".u"), wire(name + ".y", name + "_shown.a")});
  }
  add(nodes, {node("pulse", "interval", {{"interval", 50}}), node("pulse_shown", "scope", {{"inputs", 1}})});
  edges.push_back(wire("pulse.y", "pulse_shown.a"));

  const auto& source = GENERATE(from_range(sources()));
  const std::string solver = GENERATE("rk4", "rk45");
  INFO(source.name << ", " << solver);
  const Shown expected = shown(beside(source, kNever, nodes, edges), solver);
  for (const auto& [us, count] : expected.at("tenth_shown.a"))
    REQUIRE(count == std::floor(static_cast<double>(us) / 100'000) + 1);
  CHECK(expected.at("clock_shown.a").at(1'000'000) == 101);
  CHECK(expected.at("pulse_shown.a").at(300'000) == 1);
  for (int k = 0; k <= 100; ++k) {
    INFO("the level is reached at " << k * 0.01 << " s");
    const json graph = beside(source, k * 0.01, nodes, edges);
    const Shown now = shown(graph, solver);
    same_on_the_clock(now, expected);
    if (k % 10 == 0) CHECK(shown(graph, solver, /*stepped=*/true) == now);  // a station's host
  }
  INFO("the level is reached just after the first instant");
  same_on_the_clock(shown(beside(source, 1e-11, nodes, edges), solver), expected);
}

TEST_CASE("a run without the clock's hits takes the samples of its rates once") {
  json nodes = json::array({node("one", "constant", {{"value", 1}})}), edges = json::array();
  add_counter(nodes, edges, "tenth", {{"sample_time", 0.1}});
  add_counter(nodes, edges, "late", {{"sample_time", 0.2}, {"sample_offset", 0.1}});
  const std::string solver = GENERATE("rk4", "rk45", "cvode");
  INFO(solver);
  for (int k = 0; k <= 10; ++k) {
    INFO("the level is reached at " << k * 0.1 << " s");
    const Shown now = shown(beside(sources()[0], k * 0.1, nodes, edges), solver);
    CHECK(now.at("tenth_shown.a").rbegin()->second == 11);
    CHECK(now.at("late_shown.a").rbegin()->second == 5);
  }
}

TEST_CASE("in a Step flow a block on the clock takes each sample once, and a story's own from its start") {
  // Start → [first, until the ramp comes to its level] → [second: a counter, to the end]
  json nodes = {node("start", "start"), node("one", "constant", {{"value", 1}}), node("over", "signal_switch"),
                node("zero", "constant", {{"value", 0}})};
  json edges = {wire("start.next", "first.in"), wire("first.next", "second.in"), wire("one.y", "over.u1"),
                wire("zero.y", "over.u3"), wire("ramp.y", "over.u2")};
  json counter = json::array();
  add_counter(nodes, edges, "outside", json::object());
  add_counter(counter, edges, "inside", json::object());
  add(nodes, counter);
  const auto groups = [&](double seconds) {
    return json{{{"id", "first"}, {"kind", "story"}, {"nodes", {"idle"}}, {"params", {{"seconds", seconds}}}},
                {{"id", "second"},
                 {"kind", "story"},
                 {"nodes", {"inside", "inside_sum", "inside_shown"}},
                 {"params", {{"seconds", 5}}}}};
  };
  nodes.push_back(node("idle", "constant"));
  for (int k = 1; k <= 99; ++k) {
    INFO("the first story ends at " << k * 0.01 << " s");
    json until_nodes = nodes, until_edges = edges;
    for (auto& n : until_nodes)
      if (n["id"] == "over") n["params"]["threshold"] = kSlope * k * 0.01;
    until_edges.push_back(wire("over.y", "first.until"));
    const Shown now = shown(beside(sources()[0], k * 0.01, until_nodes, until_edges, groups(5)), "rk4");
    CHECK(now.at("outside_shown.a").rbegin()->second == 101);
    CHECK(now.at("inside_shown.a").rbegin()->second == 101 - k);
  }
}

TEST_CASE("a station object that steps itself goes no further than the run when a crossing ends a step") {
  // a mass pushed by a force that a sampled block gives, and a spring
  const json station = {{"objects",
                         {{{"id", "mass"}, {"type", "slider"}, {"props", {{"mass", 2}, {"max_force", 9}}}},
                          {{"id", "spring"}, {"type", "spring"}, {"props", {{"k", 4}}}}}}};
  // and an Integrator over the mass's place, which reads it at the solver's steps
  const json nodes = {node("push", "constant", {{"value", 3}}),
                      node("mass", "slider"),
                      node("spring", "spring"),
                      node("sum", "integrator"),
                      node("mass_shown", "scope", {{"inputs", 1}}),
                      node("spring_shown", "scope", {{"inputs", 1}}),
                      node("sum_shown", "scope", {{"inputs", 1}})};
  const json edges = {wire("push.y", "mass.force"), wire("mass.x", "mass_shown.a"), wire("spring.x", "spring_shown.a"),
                      wire("mass.x", "sum.u"), wire("sum.y", "sum_shown.a")};
  const auto& source = GENERATE(from_range(sources()));
  const std::string solver = GENERATE("rk4", "rk45");
  INFO(source.name << ", " << solver);
  const Shown expected = shown(beside(source, kNever, nodes, edges), solver, false, station);
  for (const double at : {0.004, 0.0137, 0.3, 0.305, 0.5, 0.7777, 0.995}) {
    INFO("the level is reached at " << at << " s");
    same_on_the_clock(shown(beside(source, at, nodes, edges), solver, false, station), expected);
  }
}
