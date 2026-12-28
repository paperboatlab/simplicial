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

#include "paperboat/core/executor.hpp"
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
  std::map<std::string, std::vector<double>> seen, at;  // by scope, its value at each step and the step's time
  std::string errors, warnings;
  std::string said;  // the message ids of the errors
};

// A run of `graph` over `duration` at 0.01 s steps, on the clock.
Ran ran(const json& graph, const std::string& solver = "rk4", double duration = 1,
        const tk::Catalog& blocks = catalog(), double dt = 0.01, const json& variables = nullptr) {
  const core::Station station{
      .engine = "test",
      .catalog = &blocks,
      .run = {.dt = dt, .duration = duration, .emit_every = 1, .real_time = false, .solver = solver}};
  Ran out;
  const auto emit = [&](const json& m) {
    if (m.at("type") == "signal") {
      out.seen[m.at("node").get<std::string>()].push_back(m.at("v").get<double>());
      out.at[m.at("node").get<std::string>()].push_back(m.at("t").get<double>());
    }
    if (m.at("type") != "log") return;
    if (m.value("level", "") == "error") out.errors += m.value("text", "") + "\n", out.said += m.value("msg", "");
    if (m.value("level", "") == "warn") out.warnings += m.value("text", "") + "\n";
  };
  out.status = core::run("r", graph, json{{"objects", json::array()}}, station, emit, nullptr, {}, nullptr, variables);
  return out;
}

double largest_gap(const std::vector<double>& a, const std::vector<double>& b) {
  REQUIRE(a.size() == b.size());
  double gap = 0;
  for (std::size_t k = 0; k < a.size(); ++k) gap = std::max(gap, std::abs(a[k] - b[k]));
  return gap;
}

// y at each step (0.01 s) of a run of 1 s of the block `type`, with 1 into its first input from the start, or a ramp t.
std::vector<double> response(const std::string& type, const json& params, const std::string& output,
                             const std::string& input = "constant") {
  const tk::BlockDef& def = def_of(type);
  json nodes = {node("one", input), node("b", type, params), node("y", "scope", {{"inputs", 1}})};
  json edges = json::array();
  if (type == "state_space" && output == "x") {  // the states: a list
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
  std::string input = "constant";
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
        node("out", "demux", {{"names", "a"}}), node("rate", "derivative", with({{"tau", 0.5}})),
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
      {"derivative", {{"tau", 0.5}}, [](double t) { return 1 - std::exp(-2 * t); }, "y", "ramp"},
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
    const auto y = response(c.type, c.params, c.output, c.input);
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

TEST_CASE("State space with one output gives a number: what follows behaves as behind the same transfer function") {
  // 5 / (s + 5), written both ways, in a loop with a PID, and what follows it into an Integrator and a Compare
  const auto with = [](const json& plant) {
    json nodes = {node("r", "step", {{"at", 0.2}}),
                  node("error", "sum", {{"signs", "+-"}}),
                  node("pid", "pid", {{"kp", 2}, {"ki", 4}, {"kd", 0.1}, {"n", 20}}),
                  plant,
                  node("area", "integrator"),
                  node("over", "compare")};
    json edges = {edge("r", "y", "error", "a"),
                  edge("plant", "y", "error", "b"),
                  edge("error", "y", "pid", "e"),
                  edge("pid", "u", "plant", "u"),
                  edge("plant", "y", "area", def_of("integrator").inputs[0].id),
                  edge("plant", "y", "over", "a")};
    const std::vector<std::pair<std::string, std::string>> shown = {
        {"plant", "y"}, {"pid", "u"}, {"area", "y"}, {"over", "y"}};
    for (const auto& [from, port] : shown) {
      nodes.push_back(node("see_" + from, "scope", {{"inputs", 1}}));
      edges.push_back(edge(from, port, "see_" + from, "a"));
    }
    return json{{"nodes", nodes}, {"edges", edges}};
  };
  const Ran model = ran(with(node("plant", "state_space", {{"A", "-5"}, {"B", "1"}, {"C", "5"}})), "rk4", 2),
            transfer = ran(with(node("plant", "transfer_fn", {{"num", "5"}, {"den", "1 5"}})), "rk4", 2);
  INFO(model.errors << transfer.errors);
  REQUIRE(model.status == "done");
  REQUIRE(transfer.status == "done");
  for (const char* scope : {"see_plant", "see_pid", "see_area", "see_over"}) {
    INFO(scope);
    CHECK(largest_gap(model.seen.at(scope), transfer.seen.at(scope)) < 1e-12);
  }
}

TEST_CASE("State space's one output reads as a list of one, and several outputs are a list as before") {
  const json one = node("plant", "state_space", {{"A", "-5"}, {"B", "1"}, {"C", "5"}});
  // what reads a list reads the number as one of one, as a flow saved when y was always a list has it
  const json reads = {
      {"nodes",
       {node("in", "step", {{"at", 0.2}}), one, node("item", "item", {{"index", -1}}),
        node("total", "aggregate", {{"op", "sum"}}), node("count", "list_length"),
        node("apart", "demux", {{"names", "a"}}), node("see", "scope", {{"inputs", 1}}),
        node("see_item", "scope", {{"inputs", 1}}), node("see_total", "scope", {{"inputs", 1}}),
        node("see_count", "scope", {{"inputs", 1}}), node("see_apart", "scope", {{"inputs", 1}})}},
      {"edges",
       {edge("in", "y", "plant", "u"), edge("plant", "y", "item", "list"), edge("plant", "y", "total", "list"),
        edge("plant", "y", "count", "list"), edge("plant", "y", "apart", "u"), edge("plant", "y", "see", "a"),
        edge("item", "y", "see_item", "a"), edge("total", "y", "see_total", "a"), edge("count", "n", "see_count", "a"),
        edge("apart", "a", "see_apart", "a")}}};
  const Ran r = ran(reads);
  INFO(r.errors);
  REQUIRE(r.status == "done");
  for (const char* scope : {"see_item", "see_total", "see_apart"}) {
    INFO(scope);
    CHECK(largest_gap(r.seen.at(scope), r.seen.at("see")) == 0);
  }
  CHECK(r.seen.at("see_count") == std::vector<double>(r.seen.at("see").size(), 1.0));

  // and so does a list input read the number a Variable gives
  const Ran level =
      ran({{"nodes",
            {node("v", "variable", {{"name", "level"}}), node("item", "item"), node("see", "scope", {{"inputs", 1}})}},
           {"edges", {edge("v", "y", "item", "list"), edge("item", "y", "see", "a")}}},
          "rk4", 1, catalog(), 0.01, json::array({{{"name", "level"}, {"type", "number"}, {"value", 2}}}));
  INFO(level.errors);
  REQUIRE(level.status == "done");
  CHECK(level.seen.at("see") == std::vector<double>(101, 2.0));

  // two outputs, however C is written: a list, which a number's input doesn't take
  for (const char* c : {"5; 1", "[[5], [1]]", "[5\n1]"}) {
    INFO(c);
    const json two = node("plant", "state_space", {{"A", "-5"}, {"B", "1"}, {"C", c}});
    const Ran apart = ran({{"nodes",
                            {node("in", "step"), two, node("out", "demux", {{"names", "a b"}}),
                             node("y1", "scope", {{"inputs", 1}}), node("y2", "scope", {{"inputs", 1}})}},
                           {"edges",
                            {edge("in", "y", "plant", "u"), edge("plant", "y", "out", "u"), edge("out", "a", "y1", "a"),
                             edge("out", "b", "y2", "a")}}});
    INFO(apart.errors);
    REQUIRE(apart.status == "done");
    CHECK(std::abs(apart.seen.at("y1").back() - 5 * apart.seen.at("y2").back()) < 1e-12);
    const Ran refused = ran({{"nodes", {node("in", "step"), two, node("over", "compare")}},
                             {"edges", {edge("in", "y", "plant", "u"), edge("plant", "y", "over", "a")}}});
    CHECK(refused.status == "failed");
    CHECK(refused.errors.find("plant.y -> over.a joins a numbers port to a signal port") != std::string::npos);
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
      if (!s.said.empty()) said.push_back(id + ".solver = " + s.said + ": the block has it no more");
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
      {"derivative", {{"tau", 0.5}}},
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
    const bool in_z = c.type == "transfer_fn" || c.type == "zpk" || c.type == "derivative";
    CHECK(r.errors.ends_with(in_z ? "in the run settings, or z in Transfer function or Zero-pole-gain\n"
                                  : "in the run settings\n"));
  }
  // fed a list whose length only the run knows, a block steps itself, and is refused all the same
  const auto listed = [](const std::string& type, const json& params) {
    return ran({{"nodes", {node("l", "range", {{"start", 1}, {"stop", 2}, {"count", 2}}), node("b", type, params)}},
                {"edges", {edge("l", "y", "b", "u")}}},
               "discrete", 0.1);
  };
  for (const auto& c : cases) {
    if (c.type != "transfer_fn" && c.type != "zpk" && c.type != "derivative") continue;
    const Ran r = listed(c.type, c.params);
    INFO(c.type << " " << r.errors);
    CHECK(r.status == "failed");
    CHECK(r.errors.starts_with("b: the run's solver \"discrete\" doesn't integrate it: choose rk4, rk45, rk2, euler"));
    CHECK(r.errors.ends_with("in the run settings, or z in Transfer function or Zero-pole-gain\n"));
  }
  CHECK(listed("transfer_fn", {{"num", "1"}, {"den", "1 -0.5"}, {"domain", "z"}}).status == "done");
  // a block with a sample_time of its own and no domain (a toolkit's filter) has samples as a way out
  tk::Catalog sampled = catalog();
  std::ranges::find_if(sampled.entries, [](const auto& e) {
    return e.def.type == "integrator";
  })->def.params.push_back({.id = "sample_time", .default_value = 0.0, .unit = "s"});
  const Ran filter = ran({{"nodes", {node("b", "integrator")}}, {"edges", json::array()}}, "discrete", 0.1, sampled);
  CHECK(filter.errors.ends_with("in the run settings, or give it a sample_time\n"));
  // a difference equation, and what works in samples, take it
  CHECK(alone("state_space", {{"A", "0.5"}, {"B", "1"}, {"C", "1"}, {"D", "0"}, {"domain", "z"}}).status == "done");
  CHECK(alone("transfer_fn", {{"num", "1"}, {"den", "1 -0.5"}, {"domain", "z"}}).status == "done");
  CHECK(alone("discrete_integrator", json::object()).status == "done");
}

TEST_CASE("a Derivative starts from its first input: 0 at the start and no spike, whatever that value is") {
  const json graph = {
      {"nodes",
       {node("five", "constant", {{"value", 5}}), node("d", "derivative"), node("y", "scope", {{"inputs", 1}})}},
      {"edges", {edge("five", "y", "d", "u"), edge("d", "y", "y", "a")}}};
  for (const char* solver : {"rk4", "rk45", "ida"}) {
    const Ran r = ran(graph, solver);
    INFO(solver << " " << r.errors);
    REQUIRE(r.status == "done");
    for (const double y : r.seen.at("y")) CHECK(std::abs(y) < 1e-9);
  }
}

TEST_CASE("a Derivative closes an algebraic loop: before its first input it gives 0, whatever comes in") {
  // y = 5 - 0.01 dy/dt, from the steady state: y stays 5
  const json graph = {{"nodes",
                       {node("five", "constant", {{"value", 5}}), node("sum", "sum", {{"signs", "+-"}}),
                        node("d", "derivative", {{"tau", 0.1}}), node("g", "gain", {{"k", 0.01}}),
                        node("y", "scope", {{"inputs", 1}})}},
                      {"edges",
                       {edge("five", "y", "sum", "a"), edge("g", "y", "sum", "b"), edge("sum", "y", "d", "u"),
                        edge("d", "y", "g", "u"), edge("sum", "y", "y", "a")}}};
  for (const char* solver : {"rk4", "rk45", "ida"}) {
    const Ran r = ran(graph, solver);
    INFO(solver << " " << r.errors);
    REQUIRE(r.status == "done");
    for (const double y : r.seen.at("y")) CHECK(std::abs(y - 5) < 1e-9);
  }
}

TEST_CASE("a transfer function in s gives the exact answer under rk4, rk45 and ida, however it was saved") {
  // 4 / (s² + 2 s + 4), a step into it from the start; the second was saved to work in samples
  const double w = std::sqrt(3.0);
  for (const json& params : {json{{"num", "4"}, {"den", "1 2 4"}},
                             json{{"num", "4"}, {"den", "1 2 4"}, {"realize", "tustin"}, {"sample_time", 0.1}}}) {
    const json graph = {
        {"nodes", {node("one", "constant"), node("h", "transfer_fn", params), node("y", "scope", {{"inputs", 1}})}},
        {"edges", {edge("one", "y", "h", "u"), edge("h", "y", "y", "a")}}};
    for (const char* solver : {"rk4", "rk45", "ida"}) {
      const Ran r = ran(graph, solver, 3);
      INFO(params.dump() << " " << solver << " " << r.errors);
      REQUIRE(r.status == "done");
      double off = 0;
      for (std::size_t k = 0; k < r.seen.at("y").size(); ++k) {
        const double t = r.at.at("y")[k];
        off = std::max(off, std::abs(r.seen.at("y")[k] - (1 - std::exp(-t) * (std::cos(w * t) + std::sin(w * t) / w))));
      }
      CHECK(off < 1e-4);
      CHECK(r.at.at("y").back() > 2.99);
    }
  }
}

TEST_CASE("sample_time is for z: a Transfer function samples that often there, and it does nothing in s") {
  const auto run = [](const json& params) {
    return ran({{"nodes", {node("t", "ramp"), node("g", "transfer_fn", params), node("y", "scope", {{"inputs", 1}})}},
                {"edges", {edge("t", "y", "g", "u"), edge("g", "y", "y", "a")}}});
  };
  const Ran plain = run({{"num", "2"}, {"den", "1"}}), in_s = run({{"num", "2"}, {"den", "1"}, {"sample_time", 0.1}}),
            in_z = run({{"num", "2"}, {"den", "1"}, {"domain", "z"}, {"sample_time", 0.1}});
  INFO(plain.errors << in_s.errors << in_z.errors);
  REQUIRE(in_z.status == "done");
  CHECK(in_s.seen.at("y") == plain.seen.at("y"));
  CHECK(std::abs(in_z.seen.at("y")[15] - 0.2) < 1e-9);  // at 0.15 s still the sample of 0.1 s
}

TEST_CASE("an old flow with realize or start opens, names once what may matter, and saves without them") {
  struct Old {
    std::string type;
    json saved, kept;
    std::string named;  // the settings, "" for none
  };
  const json z = {{"domain", "z"}, {"sample_time", 0.1}};
  const auto with = [](json settings, const json& more) {
    settings.update(more);
    return settings;
  };
  const std::vector<Old> cases = {
      {"transfer_fn",
       {{"num", "3"}, {"realize", "solver"}, {"start", "zero"}, {"sample_time", 0.1}},
       {{"num", "3"}},
       ""},
      {"transfer_fn", {{"realize", "tustin"}}, json::object(), "b.realize = tustin"},
      {"transfer_fn",
       {{"realize", "tustin"}, {"sample_time", 0.1}, {"start", "steady"}},
       json::object(),
       "b.realize = tustin, b.start = steady, b.sample_time = 0.1"},
      {"zpk", {{"start", "steady"}}, json::object(), "b.start = steady"},
      // it works in samples and always did: its solver and realize were never read
      {"zpk", with(z, {{"realize", "tustin"}, {"solver", "cvode"}}), z, ""},
      {"derivative",
       {{"tau", 0.5}, {"realize", "tustin"}, {"start", "steady"}},
       {{"tau", 0.5}},
       "b.realize = tustin, b.start = steady"},
      // on the run's solver it started from zero, not from its first input: the others with realize = solver compute
      // as they did
      {"derivative",
       {{"realize", "solver"}, {"sample_time", 0.1}, {"start", "zero"}},
       json::object(),
       "b.realize = solver"},
      {"derivative", {{"sample_time", 0.1}}, json::object(), "b.sample_time = 0.1"},
      {"derivative", {{"sample_time", 0}}, json::object(), ""},
      {"derivative", json::object(), json::object(), ""},
      {"derivative",
       {{"sample_time", nullptr}, {"start", nullptr}, {"realize", nullptr}, {"solver", ""}},
       json::object(),
       ""},
      // a variable or a formula is never quiet
      {"transfer_fn",
       {{"realize", {{"var", "method"}}}, {"start", {{"var", "from"}}}},
       json::object(),
       "b.realize = the variable method, b.start = the variable from"},
      {"transfer_fn", {{"start", {{"expr", "rest"}}}}, json::object(), "b.start = rest"},
      // the domain from a variable may say z: the block keeps how often it samples
      {"transfer_fn",
       {{"domain", {{"var", "d"}}}, {"sample_time", 0.1}, {"realize", "tustin"}},
       {{"domain", {{"var", "d"}}}, {"sample_time", 0.1}},
       "b.realize = tustin"},
  };
  const auto opened = [](const json& flow) {
    return core::flow_start(catalog(), {{"paperboat", 1}, {"station", {{"name", "rig"}}}, {"flow", flow}});
  };
  for (const auto& c : cases) {
    INFO(c.type << " " << c.saved.dump());
    const auto first = opened({{"nodes", {node("b", c.type, c.saved)}}, {"edges", json::array()}});
    CHECK(first.graph.at("nodes")[0].at("params") == c.kept);
    const std::string no_more = c.named.find(',') == std::string::npos ? "it no more" : "them no more";
    CHECK(first.misfits ==
          (c.named.empty() ? std::vector<std::string>{} : std::vector{c.named + ": the block has " + no_more}));
    CHECK(opened(first.graph).misfits.empty());
  }
}

// The error of a run stopped at `id`, and the time it gives: of a block with a state, else of one without.
static double stopped_line(const Ran& r, const std::string& id, const std::string& what, const std::string& after) {
  const std::string head = id + ": " + what + ": the run stopped at ";
  INFO(r.status << " " << r.errors);
  REQUIRE(r.status == "failed");
  REQUIRE(r.errors.starts_with(head));
  CHECK(r.errors.ends_with(" s." + after + "\n"));
  return std::stod(r.errors.substr(head.size()));
}
static double stopped(const Ran& r, const std::string& id, bool adaptive = false) {
  CHECK(r.said == "simplicial.msg.not-finite");
  return stopped_line(r, id, "its state is no longer finite",
                      std::string(" The clock step may be too long for it: make it smaller") +
                          (adaptive ? "." : ", or choose RK45 in Run settings."));
}
static double stateless(const Ran& r, const std::string& id) {
  CHECK(r.said == "simplicial.msg.not-finite");
  CHECK(r.errors.find("clock step") == std::string::npos);
  return stopped_line(r, id, "its output is no longer finite", "");
}

// rk4 at a clock step of five times a time constant: each step multiplies the error by 13.7
static const json kShortLag = {{"num", "1"}, {"den", "0.01 1"}};
static const json kDerivativeOfRamp = {{"nodes", {node("t", "ramp"), node("d", "derivative")}},
                                       {"edges", {edge("t", "y", "d", "u")}}};

TEST_CASE("a state that grows past every number ends the run, which says where it began and when") {
  const json transfer = {{"nodes", {node("one", "constant"), node("g", "transfer_fn", kShortLag)}},
                         {"edges", {edge("one", "y", "g", "u")}}};
  const json listed = {
      {"nodes", {node("l", "range", {{"start", 1}, {"stop", 2}, {"count", 2}}), node("g", "transfer_fn", kShortLag)}},
      {"edges", {edge("l", "y", "g", "u")}}};
  for (const auto& [graph, id] : {std::pair{kDerivativeOfRamp, "d"}, {transfer, "g"}, {listed, "g"}}) {
    const double t = stopped(ran(graph, "rk4", 60, catalog(), 0.05), id);
    CHECK(t > 5);
    CHECK(t < 20);
    CHECK(ran(graph, "rk45", 60, catalog(), 0.05).status == "done");
  }
  // what a derivative gives is past every number while its own state is not yet: it is where that began, not the block
  // that integrates it
  const json followed = {{"nodes", {node("t", "ramp"), node("d", "derivative"), node("i", "integrator")}},
                         {"edges", {edge("t", "y", "d", "u"), edge("d", "y", "i", "u")}}};
  CHECK(stopped(ran(followed, "rk4", 60, catalog(), 0.05), "d") < 20);
  // ... and a gain between them is where it began, which has no state: nothing about the clock step
  const json amplified = {{"nodes",
                           {node("one", "constant"), node("f", "transfer_fn", kShortLag),
                            node("g", "gain", {{"k", 1000}}), node("i", "integrator")}},
                          {"edges", {edge("one", "y", "f", "u"), edge("f", "y", "g", "u"), edge("g", "y", "i", "u")}}};
  CHECK(stateless(ran(amplified, "rk4", 60, catalog(), 0.05), "g") < 20);
  // a division by zero, at the first step
  const json divided = {{"nodes",
                         {node("one", "constant"), node("zero", "constant", {{"value", 0}}),
                          node("q", "arithmetic", {{"op", "/"}}), node("i", "integrator")}},
                        {"edges", {edge("one", "y", "q", "a"), edge("zero", "y", "q", "b"), edge("q", "y", "i", "u")}}};
  CHECK(stateless(ran(divided), "q") == 0.01);
  // what comes in is infinite: the first step's end, at the block that made it so
  const json infinite = {
      {"nodes", {node("big", "constant", {{"value", 1e308}}), node("g", "gain", {{"k", 10}}), node("i", "integrator")}},
      {"edges", {edge("big", "y", "g", "u"), edge("g", "y", "i", "u")}}};
  CHECK(stateless(ran(infinite), "g") == 0.01);
  // x' = 1000 x passes the largest number at 0.71 s: what the gain gives goes first, and a solver with steps of its
  // own gives up there and says the same. RK45's own sum of stages can pass it first: then the state is what went.
  const json runaway = {{"nodes", {node("i", "integrator", {{"initial", 1}}), node("g", "gain", {{"k", 1000}})}},
                        {"edges", {edge("i", "y", "g", "u"), edge("g", "y", "i", "u")}}};
  for (const char* solver : {"euler", "rk4", "rk45", "cvode", "ida"}) {
    INFO(solver);
    const Ran r = ran(runaway, solver, 5);
    const double t =
        std::string(solver) == "rk45" && r.errors.starts_with("i: ") ? stopped(r, "i", true) : stateless(r, "g");
    CHECK(t > 0.5);
    CHECK(t < 4);
  }
  // a loop all past every number ends where it began: x' = x from 1e308 passes it in one step of a second
  const json lost = {{"nodes", {node("i", "integrator", {{"initial", 1e308}}), node("g", "gain")}},
                     {"edges", {edge("i", "y", "g", "u"), edge("g", "y", "i", "u")}}};
  CHECK(stopped(ran(lost, "rk4", 5, catalog(), 1.0), "i") == 1);
  // a signal may be what it likes, and a state that steps itself in samples is not the solver's
  const json signal = {{"nodes",
                        {node("big", "constant", {{"value", 1e308}}), node("g", "gain", {{"k", 10}}),
                         node("y", "scope", {{"inputs", 1}})}},
                       {"edges", {edge("big", "y", "g", "u"), edge("g", "y", "y", "a")}}};
  const Ran loud = ran(signal);
  REQUIRE(loud.status == "done");
  CHECK(std::isinf(loud.seen.at("y").back()));
  const json sampled = {
      {"nodes",
       {node("one", "constant"), node("g", "transfer_fn", {{"num", "1"}, {"den", "1 -1e200"}, {"domain", "z"}})}},
      {"edges", {edge("one", "y", "g", "u")}}};
  CHECK(ran(sampled).status == "done");
  // the run taken a step at a time, as in the browser's station
  const core::Station station{
      .engine = "test", .catalog = &catalog(), .run = {.dt = 0.05, .duration = 60, .real_time = false}};
  std::string said;
  core::SteppedRun run("r", kDerivativeOfRamp, json{{"objects", json::array()}}, station, [&](const json& m) {
    if (m.at("type") == "log" && m.value("level", "") == "error") said += m.value("msg", "");
  });
  while (run.step()) {
  }
  CHECK(run.status() == "failed");
  CHECK(said == "simplicial.msg.not-finite");
}

TEST_CASE("a block that steps itself says the time an integrated one does") {
  // a list's block steps itself, on whichever solver
  const json pole = {{"num", "1"}, {"den", "1 -1000"}};
  const json fast = {
      {"nodes", {node("l", "range", {{"start", 1}, {"stop", 1}, {"count", 1}}), node("g", "transfer_fn", pole)}},
      {"edges", {edge("l", "y", "g", "u")}}};
  const json integrated = {{"nodes", {node("one", "constant"), node("g", "transfer_fn", pole)}},
                           {"edges", {edge("one", "y", "g", "u")}}};
  CHECK(stopped(ran(fast, "rk4", 5), "g") == stopped(ran(integrated, "rk4", 5), "g"));
  for (const char* solver : {"rk45", "cvode", "ida"}) {
    INFO(solver);
    CHECK(stopped(ran(fast, solver, 5), "g", true) < 4);
    CHECK(stopped(ran(integrated, solver, 5), "g", true) < 4);
  }
}

TEST_CASE("a limit holds the state of what is fed an infinite number, and that run goes on") {
  const json limited = {
      {"nodes",
       {node("big", "constant", {{"value", 1e308}}), node("g", "gain", {{"k", 10}}),
        node("i", "integrator", {{"limit", true}, {"lower", -1}, {"upper", 1}}), node("y", "scope", {{"inputs", 1}})}},
      {"edges", {edge("big", "y", "g", "u"), edge("g", "y", "i", "u"), edge("i", "y", "y", "a")}}};
  for (const char* solver : {"euler", "rk4"}) {
    const Ran held = ran(limited, solver);
    INFO(solver << " " << held.errors);
    REQUIRE(held.status == "done");
    CHECK(held.seen.at("y").back() == 1);
  }
}

TEST_CASE("a solver with steps of its own says when what it gave up on is no number at all") {
  // a tank x' = -sqrt(x) that runs empty
  const json tank = {{"nodes",
                      {node("x", "integrator", {{"initial", 1}}), node("half", "constant", {{"value", 0.5}}),
                       node("root", "arithmetic", {{"op", "^"}}), node("out", "gain", {{"k", -1}})}},
                     {"edges",
                      {edge("x", "y", "root", "a"), edge("half", "y", "root", "b"), edge("root", "y", "out", "u"),
                       edge("out", "y", "x", "u")}}};
  for (const char* solver : {"rk45", "cvode", "ida"}) {
    INFO(solver);
    const Ran empty = ran(tank, solver, 5);
    CHECK(empty.said == "simplicial.msg.not-a-number");
    const double t = stopped_line(empty, "root", "it gave a value that isn't a number",
                                  " Look at what it computes there, as a root of a negative number.");
    CHECK(t > 1.5);
    CHECK(t < 3);
  }
}
