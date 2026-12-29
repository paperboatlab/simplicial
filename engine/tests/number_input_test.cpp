// A number's input takes a number. A matrix and a text are refused by the wire; what a wire can't tell before the run
// (the output of a Variable or a Unit delay is of any type), by the run as it reads it.
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "flow_run.hpp"

using flow_run::json;
using flow_run::node;
using flow_run::wire;

namespace {

struct Input {
  json block;
  std::string port;
};

// number inputs of each kind: a block on numbers, one with states, a stateless expression, a condition, a monitor
const std::vector<Input>& number_inputs() {
  static const std::vector<Input> all = {
      {node("b", "gain"), "u"},           {node("b", "sum"), "b"},           {node("b", "integrator"), "u"},
      {node("b", "integrator"), "reset"}, {node("b", "pid"), "e"},           {node("b", "transfer_fn"), "u"},
      {node("b", "saturation"), "u"},     {node("b", "in_range"), "u"},      {node("b", "sine"), "t"},
      {node("b", "scope"), "a"},          {node("b", "zoh"), "u"},           {node("b", "discrete_integrator"), "u"},
      {node("b", "min_max"), "a"},        {node("b", "signal_switch"), "u2"}};
  return all;
}

void refused(const flow_run::Result& run, const std::string& why) {
  CHECK(run.status == "failed");
  INFO(run.said("error"));
  CHECK(run.said("error").find(why) != std::string::npos);
}

const json kMatrix = node("m", "constant", {{"form", "matrix"}, {"value", "1 2; 3 4"}});

// `nodes` and `edges` with the Variable `t`, which holds this text.
flow_run::Result with_text(const std::string& text, std::vector<json> nodes, const std::vector<json>& edges,
                           const std::string& flow = "signal") {
  nodes.push_back(node("t", "variable", {{"name", "say"}}));
  const json say = {{"name", "say"}, {"type", "text"}, {"value", text}};
  return flow_run::run(nodes, edges, flow, json::array({say}));
}

}  // namespace

TEST_CASE("a matrix doesn't join a number's input") {
  for (const auto& in : number_inputs()) {
    INFO(in.block["type"] << "." << in.port);
    refused(flow_run::run({kMatrix, in.block}, json::array({wire("m.y", "b." + in.port)})),
            "wire m.y -> b." + in.port + " joins a matrix to a number's input");
  }
  // a matrix's input, and one of any type, take it
  const auto run = flow_run::run(
      {kMatrix, node("det", "determinant"), node("y", "display"), node("late", "unit_delay"), node("whole", "display")},
      {wire("m.y", "det.a"), wire("det.det", "y.in"), wire("m.y", "late.u"), wire("late.y", "whole.in")});
  INFO(run.said("error"));
  REQUIRE(run.status == "done");
  CHECK(run.shown("y") == json(-2.0));
  CHECK(run.shown("whole").is_string());
}

TEST_CASE("a text doesn't join a number's input") {
  for (const auto& in : number_inputs()) {
    INFO(in.block["type"] << "." << in.port);
    refused(flow_run::run({node("t", "constant", {{"form", "text"}, {"value", "7"}}), in.block},
                          json::array({wire("t.y", "b." + in.port)})),
            "wire t.y -> b." + in.port + " joins a text port to a signal port");
  }
}

TEST_CASE("a text into a number's input stops the run at its start, with the text") {
  for (const auto& in : number_inputs()) {
    INFO(in.block["type"] << "." << in.port);
    const auto run = with_text("hello", {in.block}, {wire("t.y", "b." + in.port)});
    refused(run, "input b." + in.port + " expects a number, not the text hello");
    CHECK(run.all("b").empty());
  }
  refused(with_text("", {node("b", "gain")}, {wire("t.y", "b.u")}), "input b.u expects a number, not an empty text");
  // a long one is cut between two letters
  std::string forty, shown;
  for (int i = 0; i < 30; ++i) forty += "é";
  for (int i = 0; i < 20; ++i) shown += "é";
  refused(with_text(forty, {node("b", "gain")}, {wire("t.y", "b.u")}), "not the text " + shown + "…");
}

TEST_CASE("what a wire can't tell before the run is refused as it is read") {
  // after a Unit delay: its first output is its initial number, then what came in
  refused(flow_run::run({kMatrix, node("late", "unit_delay"), node("b", "gain")},
                        {wire("m.y", "late.u"), wire("late.y", "b.u")}),
          "input b.u expects a number, not a matrix");
  const json two = {node("m", "mux", {{"names", "p q"}}), node("late", "unit_delay")};
  json nodes = two;
  nodes.push_back(node("b", "gain"));
  refused(flow_run::run(nodes, {wire("m.y", "late.u"), wire("late.y", "b.u")}),
          "input b.u expects a number, not a vector of 2 values");
  // a Scope takes a vector, one line for each value
  nodes = two;
  nodes.push_back(node("b", "scope"));
  const auto run = flow_run::run(nodes, {wire("m.y", "late.u"), wire("late.y", "b.a")});
  INFO(run.said("error"));
  CHECK(run.status == "done");
}

TEST_CASE("a condition in a Step flow takes a number, not a text") {
  refused(with_text("hello", {node("start", "start"), node("b", "wait"), node("when", "when"), node("stop", "stop")},
                    {wire("start.next", "b.in"), wire("t.y", "when.cond"), wire("when.next", "stop.in")}, "step"),
          "input when.cond expects a number, not the text hello");
}
