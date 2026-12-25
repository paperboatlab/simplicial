// The continuous blocks in a run: the run's solver integrates them all, and their outputs at each step's time are the
// exact solution, not those of a step later. A flow saved with the solver setting they had of their own (up to 0.15)
// opens and runs as one without it.
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "paperboat/core/page.hpp"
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

const tk::BlockDef& def_of(const std::string& type) {
  return std::ranges::find_if(catalog().entries, [&](const auto& e) { return e.def.type == type; })->def;
}

json node(const std::string& id, const std::string& type, const json& params = json::object()) {
  return {{"id", id}, {"type", type}, {"params", params}};
}

json edge(const std::string& a, const std::string& out, const std::string& b, const std::string& in) {
  return {{"from", {a, out}}, {"to", {b, in}}};
}

struct Ran {
  std::string status;
  std::map<std::string, std::vector<double>> seen;  // by scope, its value at each step
  std::string errors, warnings;
};

// A run of `graph` over `duration` at 0.01 s steps, on the clock.
Ran ran(const json& graph, const std::string& solver = "rk4", double duration = 1) {
  const core::Station station{
      .engine = "test",
      .catalog = &catalog(),
      .run = {.dt = 0.01, .duration = duration, .emit_every = 1, .real_time = false, .solver = solver}};
  Ran out;
  const auto emit = [&](const json& m) {
    if (m.at("type") == "signal") out.seen[m.at("node").get<std::string>()].push_back(m.at("v").get<double>());
    if (m.at("type") != "log") return;
    if (m.value("level", "") == "error") out.errors += m.value("text", "") + "\n";
    if (m.value("level", "") == "warn") out.warnings += m.value("text", "") + "\n";
  };
  out.status = core::run("r", graph, json{{"objects", json::array()}}, station, emit, nullptr, {});
  return out;
}

double largest_gap(const std::vector<double>& a, const std::vector<double>& b) {
  REQUIRE(a.size() == b.size());
  double gap = 0;
  for (std::size_t k = 0; k < a.size(); ++k) gap = std::max(gap, std::abs(a[k] - b[k]));
  return gap;
}

// y at each step (0.01 s) of a run of 1 s of the block `type`, with 1 into its first input from the start.
std::vector<double> response(const std::string& type, const json& params, const std::string& output) {
  const tk::BlockDef& def = def_of(type);
  json nodes = {node("one", "constant", {{"value", 1}}), node("b", type, params), node("y", "scope", {{"inputs", 1}})};
  json edges = json::array();
  if (def.outputs[0].type == "numbers") {  // State space: a number for its one input, a list back
    nodes.push_back(node("out", "demux", {{"names", "a"}}));
    edges = {edge("one", "y", "b", "u"), edge("b", output, "out", "u"), edge("out", "a", "y", "a")};
  } else {
    edges = {edge("one", "y", "b", def.inputs[0].id), edge("b", output, "y", "a")};
  }
  const Ran r = ran({{"nodes", nodes}, {"edges", edges}});
  INFO(type << " " << params.dump() << ": " << r.errors);
  REQUIRE(r.status == "done");
  return r.seen.at("y");
}

struct Case {
  std::string type;
  json params;
  double (*exact)(double t);
  std::string output = "y";
};

// r - y - dy/dt into an integrator, then a lag, a zero over a pole and a state-space model to y: the five blocks, in
// one feedback loop. `params` are added to each of the five.
json loop(const json& params = json::object()) {
  const auto with = [&](json own) {
    own.update(params);
    return own;
  };
  return {
      {"nodes",
       {node("r", "constant", {{"value", 1}}), node("sum", "sum", {{"signs", "+--"}}),
        node("i", "integrator", with(json::object())), node("lag", "transfer_fn", with({{"num", "2"}, {"den", "1 2"}})),
        node("zero", "zpk", with({{"zeros", "-3"}, {"poles", "-4"}, {"gain", 1}})),
        node("model", "state_space", with({{"A", "-1"}, {"B", "1"}, {"C", "1"}, {"D", "0.5"}})),
        node("out", "demux", {{"names", "a"}}), node("rate", "derivative", with({{"tau", 0.5}, {"realize", "solver"}})),
        node("y", "scope", {{"inputs", 1}})}},
      {"edges",
       {edge("r", "y", "sum", "a"), edge("out", "a", "sum", "b"), edge("rate", "y", "sum", "c"),
        edge("sum", "y", "i", def_of("integrator").inputs[0].id),
        edge("i", "y", "lag", def_of("transfer_fn").inputs[0].id), edge("lag", "y", "zero", def_of("zpk").inputs[0].id),
        edge("zero", "y", "model", "u"), edge("model", "y", "out", "u"),
        edge("out", "a", "rate", def_of("derivative").inputs[0].id), edge("out", "a", "y", "a")}}};
}

// The same loop as one model, its states those of the five blocks in turn.
json whole() {
  return {{"nodes",
           {node("r", "constant", {{"value", 1}}),
            node("model", "state_space",
                 {{"A", "0 -3 1.5 4 -3; 1 -2 0 0 0; 0 2 -4 0 0; 0 1 -0.5 -2 1; 0 2 -1 0 -1"},
                  {"B", "1; 0; 0; 0; 0"},
                  {"C", "0 1 -0.5 0 1"},
                  {"D", "0"}}),
            node("out", "demux", {{"names", "a"}}), node("y", "scope", {{"inputs", 1}})}},
          {"edges", {edge("r", "y", "model", "u"), edge("model", "y", "out", "u"), edge("out", "a", "y", "a")}}};
}

}  // namespace

TEST_CASE("a continuous block gives its outputs in time, integrated by the run or stepping itself") {
  const std::vector<Case> cases = {
      // x' = -x + u, y = x + 0.5 u, three ways, and without the direct term
      {"state_space", {{"A", "-1"}, {"B", "1"}, {"C", "1"}, {"D", "0.5"}}, [](double t) { return 1.5 - std::exp(-t); }},
      {"state_space",
       {{"A", "-1"}, {"B", "1"}, {"C", "1"}, {"D", "0.5"}},
       [](double t) { return 1 - std::exp(-t); },
       "x"},
      {"state_space", {{"A", "-1"}, {"B", "1"}, {"C", "1"}, {"D", "0"}}, [](double t) { return 1 - std::exp(-t); }},
      {"transfer_fn", {{"num", "0.5 1.5"}, {"den", "1 1"}}, [](double t) { return 1.5 - std::exp(-t); }},
      {"transfer_fn", {{"num", "1"}, {"den", "1 1"}}, [](double t) { return 1 - std::exp(-t); }},
      {"zpk", {{"zeros", "-3"}, {"poles", "-1"}, {"gain", 0.5}}, [](double t) { return 1.5 - std::exp(-t); }},
      {"derivative", {{"tau", 0.5}, {"realize", "solver"}}, [](double t) { return 2 * std::exp(-2 * t); }},
      {"integrator", json::object(), [](double t) { return t; }},
      {"pid", {{"kp", 2}, {"ki", 3}}, [](double t) { return 2 + 3 * t; }, "u"},
      // an unfiltered derivative, 0 here, has no continuous form: that PID steps itself
      {"pid", {{"kp", 2}, {"ki", 3}, {"kd", 1}}, [](double t) { return 2 + 3 * t; }, "u"},
      {"pid",
       {{"kp", 2}, {"ki", 3}, {"kd", 1}, {"u_min", -4}, {"u_max", 4}},
       [](double t) { return std::min(4.0, 2 + 3 * t); },
       "u"},
  };
  std::set<std::string> covered;
  for (const auto& c : cases) {
    covered.insert(c.type);
    INFO(c.type << " " << c.params.dump() << ", its " << c.output);
    const auto y = response(c.type, c.params, c.output);
    REQUIRE(y.size() == 101);
    double off = 0;  // the largest error
    for (std::size_t k = 0; k < y.size(); ++k)
      off = std::max(off, std::abs(y[k] - c.exact(static_cast<double>(k) * 0.01)));
    CHECK(off < 1e-8);
  }
  // every built-in block the run may integrate, and none has a solver to choose
  for (const auto& entry : catalog().entries) {
    INFO(entry.def.type);
    CHECK(std::ranges::none_of(entry.def.params, [](const auto& p) { return p.id == "solver"; }));
    if (entry.from->make && entry.make()->states() > 0) CHECK(covered.contains(entry.def.type));
  }
}

TEST_CASE("the five blocks in a feedback loop are one system, integrated together by the run's solver") {
  for (const char* solver : {"rk4", "euler"}) {
    INFO(solver);
    const Ran blocks = ran(loop(), solver, 3), model = ran(whole(), solver, 3);
    INFO(blocks.errors << model.errors);
    REQUIRE(blocks.status == "done");
    REQUIRE(model.status == "done");
    CHECK(largest_gap(blocks.seen.at("y"), model.seen.at("y")) < 1e-10);
  }
  // and the solver is the one picked
  CHECK(largest_gap(ran(loop(), "rk4", 3).seen.at("y"), ran(loop(), "euler", 3).seen.at("y")) > 1e-4);
}

TEST_CASE("a list whose length only the run knows goes through a block on the run's solver, each value on its own") {
  struct Listed {
    std::string type;
    json params;
    double (*exact)(double t);  // of 1 into it
  };
  const std::vector<Listed> cases = {
      {"transfer_fn", {{"num", "1"}, {"den", "1 1"}}, [](double t) { return 1 - std::exp(-t); }},
      {"zpk", {{"zeros", "-3"}, {"poles", "-1"}, {"gain", 0.5}}, [](double t) { return 1.5 - std::exp(-t); }},
      {"derivative", {{"tau", 0.5}, {"realize", "solver"}}, [](double t) { return 2 * std::exp(-2 * t); }},
  };
  for (const auto& c : cases) {
    INFO(c.type);
    const json graph = {{"nodes",
                         {node("list", "range", {{"start", 1}, {"stop", 2}, {"count", 2}}), node("b", c.type, c.params),
                          node("out", "demux", {{"names", "a b"}}), node("y1", "scope", {{"inputs", 1}}),
                          node("y2", "scope", {{"inputs", 1}})}},
                        {"edges",
                         {edge("list", "y", "b", def_of(c.type).inputs[0].id), edge("b", "y", "out", "u"),
                          edge("out", "a", "y1", "a"), edge("out", "b", "y2", "a")}}};
    const Ran fine = ran(graph, "rk4"), coarse = ran(graph, "euler");
    INFO(fine.errors << coarse.errors);
    REQUIRE(fine.status == "done");
    REQUIRE(coarse.status == "done");
    CHECK(fine.warnings.empty());  // the solver picked is followed
    double off = 0;
    for (std::size_t k = 0; k < fine.seen.at("y1").size(); ++k) {
      const double y = c.exact(static_cast<double>(k) * 0.01);
      off = std::max({off, std::abs(fine.seen.at("y1")[k] - y), std::abs(fine.seen.at("y2")[k] - 2 * y)});
    }
    CHECK(off < 1e-8);
    CHECK(largest_gap(fine.seen.at("y1"), coarse.seen.at("y1")) > 1e-4);
  }
}

TEST_CASE("a flow saved with a block's own solver opens and gives the run solver's result") {
  const Ran clean = ran(loop(), "euler");
  REQUIRE(clean.status == "done");
  const std::vector<std::string> ids = {"i", "lag", "zero", "model", "rate"};
  struct Saved {
    json solver;
    std::string said;  // of each of the five; "": nothing
  };
  const std::vector<Saved> saved = {
      {"auto", ""},
      {"", ""},
      {"cvode", "cvode"},
      {"rk4", "rk4"},
      {"discrete", "discrete"},
      {"nope", "nope"},
      {7, "7"},
      {{{"var", "method"}}, "the variable method"},
  };
  for (const auto& s : saved) {
    INFO(s.solver.dump());
    const json flow = loop({{"solver", s.solver}});
    const auto start = core::flow_start(catalog(), {{"paperboat", 1}, {"station", {{"name", "rig"}}}, {"flow", flow}});
    CHECK(start.graph == loop());  // what a save writes from here on
    std::vector<std::string> said;
    for (const auto& id : ids)
      if (!s.said.empty())
        said.push_back(id + ".solver: it had a solver of its own (" + s.said + ") and uses the run's now");
    CHECK(start.misfits == said);
    // as the page or a program sends it, and as it was read
    for (const json& graph : {flow, start.graph}) {
      const Ran r = ran(graph, "euler");
      INFO(r.errors);
      REQUIRE(r.status == "done");
      CHECK(r.seen.at("y") == clean.seen.at("y"));
    }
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
      {"pid", {{"ki", 1}}},
  };
  // a clock run of the block with nothing wired
  const auto alone = [](const std::string& type, const json& params) {
    return ran({{"nodes", {node("b", type, params)}}, {"edges", json::array()}}, "discrete", 0.1);
  };
  for (const auto& c : cases) {
    INFO(c.type);
    const Ran r = alone(c.type, c.params);
    CHECK(r.status == "failed");
    CHECK(r.errors.starts_with("b: the run's solver \"discrete\" doesn't integrate it: choose rk4, rk45, rk2, euler"));
    CHECK(r.errors.ends_with("in the run settings\n"));
  }
  // a difference equation, and what works in samples, take it
  CHECK(alone("state_space", {{"A", "0.5"}, {"B", "1"}, {"C", "1"}, {"D", "0"}, {"domain", "z"}}).status == "done");
  CHECK(alone("discrete_integrator", json::object()).status == "done");
}
