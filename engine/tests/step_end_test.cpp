// What a Step run shows at its end (#408): every block and monitor reads what the paths left in the last clock step, not
// what was there before they moved, however the run ends and whatever is between the step and the monitor.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include "paperboat/core/run.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using Catch::Matchers::WithinAbs;
using core::json;

namespace {

int steps_taken = 0;  // by the block under test, over a run

// A block that can't say what it would give without taking a step, as a Python or a Julia one: twice its input
struct Unsaid final : tk::Block {
  tk::Values step(const tk::Context&, const tk::Values& in) override {
    ++steps_taken;
    return {{"y", 2 * tk::get_or(in, "u")}};
  }
};
// One with a state that can (Block::outputs_for): the sum of its inputs so far
struct Total final : tk::Block {
  tk::Values step(const tk::Context&, const tk::Values& in) override {
    ++steps_taken;
    return {{"y", total += tk::get_or(in, "u")}};
  }
  std::optional<tk::Values> outputs_for(const tk::Context&, const tk::Values& in) const override {
    return tk::Values{{"y", total + tk::get_or(in, "u")}};
  }
  double total = 0;
};
struct Count final : tk::Block {  // its own passes
  tk::Values step(const tk::Context&, const tk::Values&) override { return {{"y", ++n}}; }
  double n = 0;
};
// The station's own state: it ends the run at 0.5 s, when asked to
struct Ending final : tk::DomainState {
  std::optional<std::string> step(const tk::Context& ctx) override {
    return ctx.t > 0.45 ? std::optional<std::string>("it fell") : std::nullopt;
  }
};

const tk::Catalog& catalog() {
  static const tk::Registry registry = [] {
    tk::Registry r = rig::registry();
    r.add(
        tk::define_block<Unsaid>("rig", {.type = "unsaid", .label = "Unsaid", .inputs = {{"u"}}, .outputs = {{"y"}}}));
    r.add(tk::define_block<Total>("rig", {.type = "total", .label = "Total", .inputs = {{"u"}}, .outputs = {{"y"}}}));
    r.add(tk::define_block<Count>("rig", {.type = "count", .label = "Count", .outputs = {{"y"}}}));
    return r;
  }();
  static const tk::Catalog c = tk::load_descriptor(
      "domain = \"rig\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"step\", \"board\"]\n", registry);
  return c;
}

json node(const std::string& id, const std::string& type, json params = json::object()) {
  return {{"id", id}, {"type", type}, {"params", std::move(params)}};
}
json wire(const std::string& a, const std::string& ap, const std::string& b, const std::string& bp) {
  return {{"from", {a, ap}}, {"to", {b, bp}}};
}
json join(json a, const json& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

struct Shown {
  std::string status;
  std::vector<json> messages;
  // What `id` was sent: each sample's time and value, in order
  std::vector<std::pair<double, double>> samples(const std::string& id) const {
    std::vector<std::pair<double, double>> out;
    for (const auto& m : messages)
      if (m["type"] == "signal" && m["node"] == id) out.emplace_back(m["t"], m["v"]);
    return out;
  }
  double last(const std::string& id) const {
    const auto all = samples(id);
    return all.empty() ? std::nan("") : all.back().second;
  }
};

// How the run ends, always in the clock step at 0.5 s in which the path set its output
struct End {
  const char* what;
  bool stop = false;  // a Stop block
  bool waits = false;  // the path goes on: something else ends the run
  double duration = 5;  // its time limit
  int emit_every = 1;  // clock steps a frame
  bool station = false;  // the station's own state ends it
};
const std::vector<End> kEnds = {
    {.what = "a Stop block", .stop = true},
    {.what = "every path ended"},
    {.what = "its time limit", .waits = true, .duration = 0.5},
    {.what = "its time limit, between two frames", .waits = true, .duration = 0.5, .emit_every = 4},
    {.what = "every path ended, between two frames", .emit_every = 4},
    {.what = "the station", .waits = true, .station = true},
};

// Start → Wait 0.5 s → [y: 2] → the end, with `nodes` and `edges` reading set.y
Shown ended(const End& end, const json& nodes, const json& edges, const json& more = json::object()) {
  json graph = more;
  graph["nodes"] = join(
      {node("start", "start"), node("wait", "wait", {{"seconds", 0.5}}), node("set", "step_signal", {{"value", 2}})},
      nodes);
  graph["edges"] = join({wire("start", "next", "wait", "in"), wire("wait", "next", "set", "in")}, edges);
  if (end.stop || end.waits) {
    graph["nodes"].push_back(end.stop ? node("after", "stop") : node("after", "wait", {{"seconds", 9}}));
    graph["edges"].push_back(wire("set", "next", "after", "in"));
  }
  core::Station station{.engine = "rig",
                        .catalog = &catalog(),
                        .run = {.dt = 0.1, .duration = end.duration, .emit_every = end.emit_every, .real_time = false}};
  if (end.station) station.state = [] { return std::make_unique<Ending>(); };
  steps_taken = 0;
  Shown out;
  out.status = core::run("r", graph, nullptr, station, [&](const json& m) { out.messages.push_back(m); }, nullptr, {});
  return out;
}

}  // namespace

TEST_CASE("a Step run's end shows what a step set past the blocks that compute on it (#408)") {
  const json nodes = {node("three", "gain", {{"k", 3}}),
                      node("again", "gain", {{"k", 10}}),
                      node("unsaid", "unsaid"),
                      node("sine", "sine", {{"frequency", 0.2}}),
                      node("sum", "sum"),
                      node("straight", "display"),
                      node("computed", "display"),
                      node("twice_computed", "display"),
                      node("doubled", "display"),
                      node("moving", "display"),
                      node("trace", "scope")};
  const json edges = {wire("set", "y", "three", "u"),       wire("three", "y", "again", "u"),
                      wire("set", "y", "unsaid", "u"),      wire("set", "y", "sum", "a"),
                      wire("sine", "y", "sum", "b"),        wire("set", "y", "straight", "in"),
                      wire("three", "y", "computed", "in"), wire("again", "y", "twice_computed", "in"),
                      wire("unsaid", "y", "doubled", "in"), wire("sum", "y", "moving", "in"),
                      wire("three", "y", "trace", "a")};
  for (const End& end : kEnds) {
    INFO(end.what);
    const Shown out = ended(end, nodes, edges);
    CHECK(out.status == "done");
    CHECK(out.last("straight") == 2.0);
    CHECK(out.last("computed") == 6.0);
    CHECK(out.last("twice_computed") == 60.0);
    CHECK(out.last("doubled") == 4.0);
    // at the run's last moment, not a clock step past it
    CHECK_THAT(out.last("moving"), WithinAbs(2 + std::sin(0.2 * std::numbers::pi), 1e-12));
    // every monitor's last sample is of that moment, and a Display has one a frame
    for (const auto* id : {"straight", "computed", "twice_computed", "doubled", "moving", "trace"}) {
      INFO(id);
      REQUIRE_FALSE(out.samples(id).empty());
      CHECK_THAT(out.samples(id).back().first, WithinAbs(0.5, 1e-12));
    }
    const auto shown = out.samples("computed");
    CHECK(std::ranges::adjacent_find(shown, {}, [](const auto& s) { return s.first; }) == shown.end());
    // a Scope, sent at each clock step: the last one's value before the path moved, then what it left
    const auto trace = out.samples("trace");
    REQUIRE(trace.size() == 7);
    CHECK(trace[5].second == 0.0);
    CHECK(trace[6].second == 6.0);
  }
}

TEST_CASE("a Step run's end asks a block with a state what it gives, and only one that can't say for a step (#408)") {
  const json shown = node("shown", "display");
  // the sum of 0, 0, 0, 0, 0 and 2: a step more would be the same sum, but the block took none
  const Shown total = ended(kEnds[0], {node("total", "total"), shown},
                            {wire("set", "y", "total", "u"), wire("total", "y", "shown", "in")});
  CHECK(total.last("shown") == 2.0);
  CHECK(steps_taken == 6);  // the passes at 0 … 0.5 s
  ended(kEnds[0], {node("unsaid", "unsaid"), shown},
        {wire("set", "y", "unsaid", "u"), wire("unsaid", "y", "shown", "in")});
  CHECK(steps_taken == 7);  // the step the next clock step would have had it take
  // nothing new to read: no block is asked again, no monitor sampled again
  const Shown still =
      ended(kEnds[0], {node("five", "constant", {{"value", 5}}), node("unsaid", "unsaid"), node("trace", "scope")},
            {wire("five", "y", "unsaid", "u"), wire("unsaid", "y", "trace", "a")});
  CHECK(steps_taken == 6);
  CHECK(still.samples("trace").size() == 6);
}

TEST_CASE("a Step run's end shows what a step set past a bypassed block and an algebraic loop (#408)") {
  json bypassed = node("three", "gain", {{"k", 3}});
  bypassed["commented"] = true;
  bypassed["comment_mode"] = "through";
  // y = u - y / 2, so y = u / 1.5
  const json nodes = {bypassed, node("sum", "sum"), node("half", "gain", {{"k", -0.5}}), node("through", "display"),
                      node("solved", "display")};
  const json edges = {wire("set", "y", "three", "u"), wire("three", "y", "through", "in"),
                      wire("set", "y", "sum", "a"),   wire("half", "y", "sum", "b"),
                      wire("sum", "y", "half", "u"),  wire("sum", "y", "solved", "in")};
  for (const End& end : kEnds) {
    INFO(end.what);
    const Shown out = ended(end, nodes, edges);
    CHECK(out.status == "done");
    CHECK(out.last("through") == 2.0);
    CHECK_THAT(out.last("solved"), WithinAbs(2 / 1.5, 1e-9));
  }
}

TEST_CASE("a Step run's end shows what its last story gave, and a story still running what a step set (#408)") {
  const core::Station station{
      .engine = "rig", .catalog = &catalog(), .run = {.dt = 0.1, .duration = 5, .emit_every = 1, .real_time = false}};
  // Start → [count, once], then the run is over: read past a Gain outside the story
  const json last = {{"nodes",
                      {node("start", "start"), node("count", "count"), node("ten", "gain", {{"k", 10}}),
                       node("straight", "display"), node("computed", "display")}},
                     {"edges",
                      {wire("start", "next", "story", "in"), wire("count", "y", "ten", "u"),
                       wire("count", "y", "straight", "in"), wire("ten", "y", "computed", "in")}},
                     {"groups", {{{"id", "story"}, {"kind", "story"}, {"nodes", {"count"}}}}}};
  Shown out;
  out.status = core::run("r", last, nullptr, station, [&](const json& m) { out.messages.push_back(m); }, nullptr, {});
  CHECK(out.status == "done");
  CHECK(out.last("straight") == 1.0);
  CHECK(out.last("computed") == 10.0);

  // a story for 9 s, on a path of its own, reads what the other path sets as it ends the run
  const Shown inside = ended(
      kEnds[0],
      {node("begin", "start"), node("ten", "gain", {{"k", 10}}), node("shown", "display"), node("trace", "scope")},
      {wire("begin", "next", "story", "in"), wire("set", "y", "ten", "u"), wire("ten", "y", "shown", "in"),
       wire("ten", "y", "trace", "a")},
      {{"groups",
        {{{"id", "story"}, {"kind", "story"}, {"nodes", {"ten", "shown", "trace"}}, {"params", {{"seconds", 9}}}}}}});
  CHECK(inside.status == "done");
  CHECK(inside.last("shown") == 20.0);
  CHECK(inside.last("trace") == 20.0);
  CHECK(inside.samples("shown").size() == 6);
}

TEST_CASE(
    "a Step run that ends between two clock steps: a block of the clock's reads what a step set, not the time (#408)") {
  const core::Station station{
      .engine = "rig", .catalog = &catalog(), .run = {.dt = 0.1, .duration = 5, .emit_every = 1, .real_time = false}};
  // Start → [a story, 0.55 s] → [y: 2], and every path has ended, at 0.55 s
  const json graph = {
      {"nodes",
       {node("start", "start"), node("ten", "gain", {{"k", 10}}), node("set", "step_signal", {{"value", 2}}),
        node("sine", "sine", {{"frequency", 0.2}}), node("held", "total"), node("total", "total"),
        node("unsaid", "unsaid"), node("sampled", "display"), node("shown", "display"), node("doubled", "display"),
        node("now", "display")}},
      {"edges",
       {wire("start", "next", "story", "in"), wire("story", "next", "set", "in"), wire("sine", "y", "held", "u"),
        wire("set", "y", "total", "u"), wire("set", "y", "unsaid", "u"), wire("held", "y", "sampled", "in"),
        wire("total", "y", "shown", "in"), wire("unsaid", "y", "doubled", "in"), wire("sine", "y", "now", "in")}},
      {"groups", {{{"id", "story"}, {"kind", "story"}, {"nodes", {"ten"}}, {"params", {{"seconds", 0.55}}}}}}};
  Shown out;
  out.status = core::run("r", graph, nullptr, station, [&](const json& m) { out.messages.push_back(m); }, nullptr, {});
  CHECK(out.status == "done");
  const auto sine = [](double t) { return std::sin(0.4 * std::numbers::pi * t); };
  REQUIRE_FALSE(out.samples("now").empty());
  CHECK_THAT(out.samples("now").back().first, WithinAbs(0.55, 1e-12));
  CHECK_THAT(out.last("now"), WithinAbs(sine(0.55), 1e-12));
  // the sum of the clock steps' values, 0 … 0.5 s: it holds until the next one, which never comes
  double sum = 0;
  for (int k = 0; k <= 5; ++k) sum += sine(0.1 * k);
  CHECK_THAT(out.last("sampled"), WithinAbs(sum, 1e-12));
  CHECK(out.last("shown") == 2.0);
  CHECK(out.last("doubled") == 4.0);
}
