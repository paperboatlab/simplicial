// Per-node events (#17, #7): metric, monitor.state, and node.state queued / cached.

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "paperboat/core/run.hpp"
#include "paperboat/core/cache.hpp"
#include "paperboat/core/executor.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;
using Catch::Matchers::ContainsSubstring;

namespace {

// A solver in miniature: y = u, with a residual that halves each of its three iterations, and
// one point of its own x. A NaN point is dropped.
class Solver final : public tk::Block {
 public:
  tk::Values step(const tk::Context& ctx, const tk::Values& in) override {
    double residual = 1;
    for (int i = 0; i < 3; ++i, residual /= 2) ctx.metric("residual", residual);
    ctx.metric("residual", std::nan(""));
    ctx.metric("cost", 10, tk::get_or(in, "u"), "J");
    return {{"y", tk::get_or(in, "u")}};
  }
  bool stateless() const override { return true; }
};

// A Lamp-like monitor with an output: warn over 0.5, trip over 1. Says so every step.
class Alarm final : public tk::Block {
 public:
  tk::Values step(const tk::Context& ctx, const tk::Values& in) override {
    const double u = tk::get_or(in, "in");
    const auto state = u > 1 ? tk::MonitorState::Trip : u > 0.5 ? tk::MonitorState::Warn : tk::MonitorState::Ok;
    ctx.monitor_state(state, u);
    return {{"y", state == tk::MonitorState::Ok ? 0.0 : 1.0}};
  }
};

const tk::Catalog& catalog() {
  static const tk::Registry registry = [] {
    tk::Registry r = rig::registry();
    r.add(
        tk::define_block<Solver>("rig", {.type = "solver", .label = "Solver", .inputs = {{"u"}}, .outputs = {{"y"}}}));
    r.add(tk::define_block<Alarm>(
        "rig", {.type = "alarm", .label = "Alarm", .kind = tk::Kind::Monitor, .inputs = {{"in"}}, .outputs = {{"y"}}}));
    return r;
  }();
  static const tk::Catalog c = tk::load_descriptor(R"(domain = "rig"
import = ["base", "math", "signal", "board"]
)",
                                                   registry);
  return c;
}

json node(const std::string& id, const std::string& type, json params = json::object()) {
  return {{"id", id}, {"type", type}, {"params", std::move(params)}};
}
json wire(const std::string& from, const std::string& out, const std::string& to, const std::string& in) {
  return {{"from", {from, out}}, {"to", {to, in}}};
}

std::vector<json> run(const json& graph, core::RunSettings settings, core::RunCache* cache = nullptr) {
  settings.real_time = false;
  const core::Station station{.engine = "test", .catalog = &catalog(), .run = settings};
  std::vector<json> out;
  const auto status = core::run(
      "r", graph, nullptr, station, [&](const json& m) { out.push_back(m); }, nullptr, {}, nullptr, nullptr, nullptr,
      nullptr, cache);
  REQUIRE(status == "done");
  return out;
}

std::vector<json> of_type(const std::vector<json>& messages, const std::string& type) {
  std::vector<json> out;
  std::ranges::copy_if(messages, std::back_inserter(out), [&](const json& m) { return m["type"] == type; });
  return out;
}

// Where the first message `match` says yes to is in `messages`.
template <class Match>
std::ptrdiff_t index_of(const std::vector<json>& messages, Match match) {
  return std::ranges::find_if(messages, match) - messages.begin();
}

const core::RunSettings once{.mode = core::RunSettings::Mode::Once};

}  // namespace

TEST_CASE("metric: a series against its own x, sent while the block runs, and again when it is reused") {
  const json graph = {{"nodes", {node("a", "constant", {{"value", 4}}), node("s", "solver")}},
                      {"edges", {wire("a", "y", "s", "u")}}};
  core::RunCache cache;
  const auto first = run(graph, once, &cache);
  const auto metrics = of_type(first, "metric");
  REQUIRE(metrics.size() == 4);  // three residuals (the NaN dropped) and a cost
  for (std::size_t i = 0; i < 3; ++i)
    CHECK(metrics[i] == json{{"type", "metric"},
                             {"node", "s"},
                             {"series", "residual"},
                             {"x", i},
                             {"y", std::pow(0.5, static_cast<double>(i))}});
  CHECK(metrics[3] ==
        json{{"type", "metric"}, {"node", "s"}, {"series", "cost"}, {"x", 10.0}, {"y", 4.0}, {"unit", "J"}});
  // Between the block's running and its done.
  const auto running = index_of(
      first, [](const json& m) { return m["type"] == "node.state" && m["node"] == "s" && m["state"] == "running"; });
  const auto done = index_of(
      first, [](const json& m) { return m["type"] == "node.state" && m["node"] == "s" && m["state"] == "done"; });
  const auto metric = index_of(first, [](const json& m) { return m["type"] == "metric"; });
  CHECK(running < metric);
  CHECK(metric < done);

  // Reused: cached, never running, and the same points sent again.
  const auto second = run(graph, once, &cache);
  CHECK(of_type(second, "metric") == metrics);
  std::vector<std::string> states;
  for (const auto& m : of_type(second, "node.state"))
    if (m["node"] == "s") states.push_back(m["state"]);
  CHECK(states == std::vector<std::string>{"queued", "cached"});
}

TEST_CASE("monitor.state: sent when it changes, with the run time and the value that changed it") {
  // clock → alarm, 0 to 1.5 s: warn past 0.5, trip past 1.
  const json graph = {{"nodes", {node("c", "clock"), node("lamp", "alarm")}},
                      {"edges", {wire("c", "t", "lamp", "in")}}};
  const auto out = run(graph, {.dt = 0.1, .duration = 1.5});
  const auto states = of_type(out, "monitor.state");
  REQUIRE(states.size() == 2);  // never ok first: every monitor starts there
  CHECK(states[0]["node"] == "lamp");
  CHECK(states[0]["state"] == "warn");
  CHECK(states[0]["t"] == 0.6);
  CHECK(std::abs(states[0]["v"].get<double>() - 0.6) < 1e-9);
  CHECK(states[1]["state"] == "trip");
  CHECK(states[1]["t"] == 1.1);
  CHECK(!states[0].contains("port"));
  CHECK(index_of(out, [](const json& m) { return m["type"] == "monitor.state"; }) <
        index_of(out, [](const json& m) { return m["type"] == "run.finished"; }));
}

TEST_CASE("node.state: a run-once queues every block before the first runs; a clock run queues none") {
  const json graph = {{"nodes", {node("a", "constant", {{"value", 1}}), node("s", "solver"), node("show", "display")}},
                      {"edges", {wire("a", "y", "s", "u"), wire("s", "y", "show", "in")}}};
  std::vector<std::string> states;
  for (const auto& m : of_type(run(graph, once), "node.state"))
    states.push_back(m["node"].get<std::string>() + ":" + m["state"].get<std::string>());
  CHECK(states == std::vector<std::string>{"a:queued", "s:queued", "show:queued", "a:running", "a:done", "s:running",
                                           "s:done", "show:running", "show:done"});
  CHECK(of_type(run(graph, {.dt = 0.1, .duration = 0.2}), "node.state").empty());
}
