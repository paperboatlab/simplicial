// What a continuous block gives in a run when it steps itself, on a solver of its own or in discrete form: its outputs
// at each step's time, as on the run's solver and as the exact solution, not those of a step later.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "paperboat/core/run.hpp"
#include "paperboat/toolkit/registry.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;

namespace {

const tk::Catalog& catalog() {
  static const tk::Registry registry = tk::builtins();
  static const tk::Catalog c = [] {
    std::string packages;
    for (const auto& name : registry.packages()) packages += (packages.empty() ? "\"" : ", \"") + name + "\"";
    return tk::load_descriptor("domain = \"rig\"\nimport = [" + packages + "]\n", registry);
  }();
  return c;
}

// y at each step (0.01 s) of a run of 1 s of the block `type`, with 1 into its first input from the start.
std::vector<double> response(const std::string& type, const json& params, const std::string& output) {
  const tk::BlockDef& def =
      std::ranges::find_if(catalog().entries, [&](const auto& e) { return e.def.type == type; })->def;
  json nodes = {{{"id", "one"}, {"type", "constant"}, {"params", {{"value", 1}}}},
                {{"id", "b"}, {"type", type}, {"params", params}},
                {{"id", "y"}, {"type", "scope"}, {"params", {{"inputs", 1}}}}};
  json edges = json::array();
  const auto wire = [&](const char* a, const std::string& out, const char* b, const std::string& in) {
    edges.push_back({{"from", {a, out}}, {"to", {b, in}}});
  };
  if (def.outputs[0].type == "numbers") {  // State space: a number for its one input, a list back
    nodes.push_back({{"id", "out"}, {"type", "demux"}, {"params", {{"names", "a"}}}});
    wire("one", "y", "b", "u"), wire("b", output, "out", "u"), wire("out", "a", "y", "a");
  } else {
    wire("one", "y", "b", def.inputs[0].id), wire("b", output, "y", "a");
  }
  const core::Station station{.engine = "test",
                              .catalog = &catalog(),
                              .run = {.dt = 0.01, .duration = 1, .emit_every = 1, .real_time = false, .solver = "rk4"}};
  std::vector<double> out;
  std::string errors;
  const auto emit = [&](const json& m) {
    if (m.at("type") == "signal" && m.at("node") == "y") out.push_back(m.at("v").get<double>());
    if (m.at("type") == "log" && m.value("level", "") == "error") errors += m.value("text", "") + "\n";
  };
  const auto status = core::run("r", {{"nodes", nodes}, {"edges", edges}}, json{{"objects", json::array()}}, station,
                                emit, nullptr, {});
  INFO(type << " " << params.dump() << ": " << errors);
  REQUIRE(status == "done");
  return out;
}

struct Case {
  std::string type;
  json params;     // on the run's solver
  json by_itself;  // over them: it steps itself
  double (*exact)(double t);
  std::string output = "y";
};

}  // namespace

TEST_CASE("a continuous block that steps itself gives its outputs in time, as on the run's solver") {
  const json own = {{"solver", "rk4"}};
  const std::vector<Case> cases = {
      // x' = -x + u, y = x + 0.5 u, three ways, and without the direct term
      {"state_space",
       {{"A", "-1"}, {"B", "1"}, {"C", "1"}, {"D", "0.5"}},
       own,
       [](double t) { return 1.5 - std::exp(-t); }},
      {"state_space",
       {{"A", "-1"}, {"B", "1"}, {"C", "1"}, {"D", "0.5"}},
       own,
       [](double t) { return 1 - std::exp(-t); },
       "x"},
      {"state_space",
       {{"A", "-1"}, {"B", "1"}, {"C", "1"}, {"D", "0"}},
       own,
       [](double t) { return 1 - std::exp(-t); }},
      {"transfer_fn", {{"num", "0.5 1.5"}, {"den", "1 1"}}, own, [](double t) { return 1.5 - std::exp(-t); }},
      {"transfer_fn", {{"num", "1"}, {"den", "1 1"}}, own, [](double t) { return 1 - std::exp(-t); }},
      {"zpk", {{"zeros", "-3"}, {"poles", "-1"}, {"gain", 0.5}}, own, [](double t) { return 1.5 - std::exp(-t); }},
      {"derivative", {{"tau", 0.5}, {"realize", "solver"}}, own, [](double t) { return 2 * std::exp(-2 * t); }},
      {"integrator", json::object(), own, [](double t) { return t; }},
      // an unfiltered derivative, 0 here, has no continuous form: that PID steps itself
      {"pid", {{"kp", 2}, {"ki", 3}}, {{"kd", 1}}, [](double t) { return 2 + 3 * t; }, "u"},
      {"pid",
       {{"kp", 2}, {"ki", 3}, {"u_min", -4}, {"u_max", 4}},
       {{"kd", 1}},
       [](double t) { return std::min(4.0, 2 + 3 * t); },
       "u"},
  };
  std::set<std::string> covered;
  for (const auto& c : cases) {
    covered.insert(c.type);
    INFO(c.type << " " << c.params.dump() << ", its " << c.output);
    json itself = c.params;
    itself.update(c.by_itself);
    const auto by_run = response(c.type, c.params, c.output), by_itself = response(c.type, itself, c.output);
    REQUIRE(by_run.size() == 101);
    REQUIRE(by_itself.size() == 101);
    double run_off = 0, itself_off = 0;  // the largest error of each
    for (std::size_t k = 0; k < by_run.size(); ++k) {
      const double y = c.exact(static_cast<double>(k) * 0.01);
      run_off = std::max(run_off, std::abs(by_run[k] - y));
      itself_off = std::max(itself_off, std::abs(by_itself[k] - y));
    }
    CHECK(run_off < 1e-8);
    CHECK(itself_off < 1e-8);
  }
  // every built-in block the run may integrate, or that has a solver to choose
  for (const auto& entry : catalog().entries) {
    const bool solver = std::ranges::any_of(entry.def.params, [](const auto& p) { return p.id == "solver"; });
    if (!solver && (!entry.from->make || entry.make()->states() == 0)) continue;
    INFO("add a case for " << entry.def.type);
    CHECK(covered.contains(entry.def.type));
  }
}

TEST_CASE("solver discrete, which doesn't integrate, is refused by what integrates, with the solvers it takes") {
  struct Refused {
    std::string type;
    json params;
  };
  const std::vector<Refused> cases = {
      {"integrator", json::object()},
      {"transfer_fn", {{"num", "1"}, {"den", "1 1"}}},
      {"zpk", {{"zeros", ""}, {"poles", "-1"}, {"gain", 1}}},
      {"derivative", {{"tau", 0.5}, {"realize", "solver"}}},
      {"state_space", {{"A", "-1"}, {"B", "1"}, {"C", "1"}, {"D", "0"}}},
  };
  // the run's status and its error, of a clock run of the block with nothing wired
  const auto ran = [](const std::string& type, const json& params, const std::string& solver) {
    const core::Station station{
        .engine = "test",
        .catalog = &catalog(),
        .run = {.dt = 0.01, .duration = 0.1, .emit_every = 1, .real_time = false, .solver = solver}};
    std::string error;
    const auto status =
        core::run("r", {{"nodes", {{{"id", "b"}, {"type", type}, {"params", params}}}}, {"edges", json::array()}},
                  json{{"objects", json::array()}}, station,
                  [&](const json& m) {
                    if (m.at("type") == "log" && m.value("level", "") == "error") error += m.value("text", "");
                  },
                  nullptr, {});
    return std::pair(status, error);
  };
  for (const auto& c : cases) {
    INFO(c.type);
    json own = c.params;
    own["solver"] = "discrete";
    const auto [by_itself, its_error] = ran(c.type, own, "rk4");
    CHECK(by_itself == "failed");
    CHECK(its_error.find("b: solver is \"discrete\", not one of: auto, rk4, rk45, rk2, euler") != std::string::npos);
    const auto [by_run, run_error] = ran(c.type, c.params, "discrete");
    CHECK(by_run == "failed");
    CHECK(run_error.starts_with("b: the run's solver \"discrete\" doesn't integrate it: choose rk4, rk45, rk2, euler"));
    own["solver"] = "rk4";
    CHECK(ran(c.type, own, "discrete").first == "done");  // a solver of its own integrates it
    CHECK(ran(c.type, own, "discrete").second.empty());
    // and it isn't offered
    const tk::BlockDef& def =
        std::ranges::find_if(catalog().entries, [&](const auto& e) { return e.def.type == c.type; })->def;
    const auto& options = std::ranges::find(def.params, "solver", &tk::ParamDef::id)->options;
    CHECK(std::ranges::find(options, "discrete") == options.end());
    CHECK(std::ranges::find(options, "auto") != options.end());
  }
  CHECK(ran("pid", {{"ki", 1}}, "discrete").second.ends_with("in the run settings"));  // it has no solver to choose
  // a difference equation, and what works in samples, take it
  CHECK(ran("state_space", {{"A", "0.5"}, {"B", "1"}, {"C", "1"}, {"D", "0"}, {"domain", "z"}}, "discrete").first ==
        "done");
  CHECK(ran("discrete_integrator", json::object(), "discrete").first == "done");
}
