#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "paperboat/core/run.hpp"
#include "paperboat/core/sample.hpp"
#include "paperboat/toolkit/series_data.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using Catch::Matchers::ContainsSubstring;
using core::json;

namespace {

struct Ran {
  std::string status, log;
  // what each scope input showed, by port, at each time
  std::map<std::string, std::vector<std::pair<double, std::variant<double, std::vector<double>, std::string>>>> seen;

  std::variant<double, std::vector<double>, std::string> at(const std::string& port, double t) const {
    for (const auto& [time, value] : seen.at(port))
      if (std::abs(time - t) < 1e-9) return value;
    FAIL("no sample on " << port << " at " << t);
    return 0.0;
  }
  double number(const std::string& port, double t) const { return std::get<double>(at(port, t)); }
};

struct Bench {
  tk::Registry registry = rig::registry();
  tk::Catalog catalog =
      tk::load_descriptor("domain = \"rig\"\nimport = [\"base\", \"board\", \"continuous\", \"math\"]\n", registry);
  core::Station station{.engine = "rig", .catalog = &catalog, .run = {.dt = 0.25, .duration = 1.5, .real_time = false}};

  Ran run(const json& graph, std::vector<core::SeriesInput> series = {}, const json& settings = nullptr,
          core::SeriesReader read = nullptr) const {
    Ran out;
    const core::Records sink = [&](std::span<const core::Sample> samples) {
      for (const auto& s : samples) out.seen[std::string(s.port.empty() ? s.node : s.port)].push_back({s.t, s.v});
    };
    out.status = core::run(
        "r", graph, json{{"objects", json::array()}}, station,
        [&](const json& m) {
          if (m.value("type", "") == "log") out.log += m.value("text", "") + "\n";
        },
        nullptr, {}, settings, nullptr, nullptr, nullptr, nullptr, sink, std::move(series), std::move(read));
    return out;
  }
};

json block(const std::string& id, const std::string& type, json params = json::object()) {
  return {{"id", id}, {"type", type}, {"params", std::move(params)}};
}
json wire(const std::string& from, const std::string& port, const std::string& to, const std::string& in) {
  return {{"from", {from, port}}, {"to", {to, in}}};
}
// From series `src` into a scope's input a, with these params
json into_scope(const json& params) {
  return {{"nodes", {block("src", "from_series", params), block("scope", "scope")}},
          {"edges", {wire("src", "y", "scope", "a")}}};
}
core::SeriesInput samples(std::vector<double> times, std::vector<double> values, bool hold, std::uint32_t columns = 1) {
  return {.node = "src",
          .columns = columns,
          .samples = {.times = std::move(times), .values = std::move(values), .hold = hold}};
}

}  // namespace

TEST_CASE("From series plays held and linear samples, holding or zeroing or extrapolating or repeating outside") {
  const Bench bench;
  const auto series = [](bool hold) { return samples({0.25, 0.5, 1.0}, {1, 2, 4}, hold); };
  const auto ran = [&](const json& params, bool hold) {
    Ran r = bench.run(into_scope(params), {series(hold)});
    INFO(r.log);
    REQUIRE(r.status == "done");
    return r;
  };

  const Ran held = ran(json::object(), true);
  const std::vector<std::pair<double, double>> steps = {{0, 1}, {0.25, 1}, {0.5, 2}, {0.75, 2}, {1, 4}, {1.25, 4}};
  for (const auto& [t, v] : steps) CHECK(held.number("a", t) == v);
  const Ran linear = ran(json::object(), false);
  CHECK(linear.number("a", 0.75) == 3.0);
  CHECK(linear.number("a", 0.0) == 1.0);
  CHECK(linear.number("a", 1.5) == 4.0);
  // the block's own choice over the series'
  CHECK(ran({{"interpolation", "hold"}}, false).number("a", 0.75) == 2.0);
  CHECK(ran({{"interpolation", "linear"}}, true).number("a", 0.75) == 3.0);

  const Ran zero = ran({{"before", "zero"}, {"after", "zero"}}, false);
  CHECK(zero.number("a", 0.0) == 0.0);
  CHECK(zero.number("a", 0.25) == 1.0);
  CHECK(zero.number("a", 1.0) == 4.0);
  CHECK(zero.number("a", 1.25) == 0.0);
  const Ran beyond = ran({{"before", "extrapolate"}, {"after", "extrapolate"}}, false);
  CHECK(beyond.number("a", 0.0) == 0.0);
  CHECK(beyond.number("a", 1.25) == 5.0);
  const Ran again = ran({{"after", "repeat"}}, false);  // the span is 0.25 … 1.0
  CHECK(again.number("a", 1.25) == 2.0);
  CHECK(again.number("a", 1.5) == 3.0);
  const Ran later = ran({{"offset", 0.25}}, true);
  CHECK(later.number("a", 0.25) == 1.0);
  CHECK(later.number("a", 0.75) == 2.0);
  CHECK(later.number("a", 1.0) == 2.0);
  CHECK(later.number("a", 1.25) == 4.0);
  // a sample time of its own: it changes at its hits only
  const Ran rated = ran({{"sample_time", 0.5}}, false);
  CHECK(rated.number("a", 0.5) == 2.0);
  CHECK(rated.number("a", 1.0) == 4.0);
  CHECK(rated.seen.at("a").size() == 4);  // 0, 0.5, 1 and 1.5 s, not the solver's steps
}

TEST_CASE("a variable-step run steps onto every sample of a From series") {
  const Bench bench;
  const json graph = {
      {"nodes", {block("src", "from_series"), block("sum", "integrator"), block("scope", "scope")}},
      {"edges", {wire("src", "y", "sum", "u"), wire("src", "y", "scope", "a"), wire("sum", "y", "scope", "b")}}};
  const json settings = {{"solver", "rk45"}, {"duration", 1.0}};

  const Ran held = bench.run(graph, {samples({0.0, 0.33, 0.7}, {1, 3, -2}, true)}, settings);
  INFO(held.log);
  REQUIRE(held.status == "done");
  CHECK(held.number("a", 0.33) == 3.0);  // on a sample, its own value
  CHECK(held.number("a", 0.7) == -2.0);
  // the jumps stay on their samples: 0.33 · 1 + 0.37 · 3 − 0.3 · 2
  CHECK(std::abs(held.number("b", 1.0) - 0.84) < 1e-9);

  const Ran linear = bench.run(graph, {samples({0.0, 0.33, 1.0}, {0, 2, 0}, false)}, settings);
  REQUIRE(linear.status == "done");
  CHECK(linear.number("a", 0.33) == 2.0);
  CHECK(std::abs(linear.number("b", 1.0) - 1.0) < 1e-9);

  const Ran repeated =
      bench.run(graph, {samples({0.0, 0.25, 0.4}, {1, -1, -1}, true)}, {{"solver", "rk45"}, {"duration", 1.2}});
  json again = graph;
  again["nodes"][0]["params"] = {{"after", "repeat"}};
  const Ran cycles =
      bench.run(again, {samples({0.0, 0.25, 0.4}, {1, -1, -1}, true)}, {{"solver", "rk45"}, {"duration", 1.2}});
  REQUIRE(repeated.status == "done");
  REQUIRE(cycles.status == "done");
  // three periods of 0.4, each 0.25 up and 0.15 down
  CHECK(std::abs(cycles.number("b", 1.2) - 0.3) < 1e-6);
}

TEST_CASE("a From series on a fixed step's grid leaves the grid: each step once") {
  const Bench bench;
  const json graph = {
      {"nodes", {block("src", "from_series"), block("sum", "integrator"), block("scope", "scope")}},
      {"edges", {wire("src", "y", "sum", "u"), wire("src", "y", "scope", "a"), wire("sum", "y", "scope", "b")}}};
  std::vector<double> times, values;
  for (int k = 0; k <= 300; ++k) {
    times.push_back(k * 0.01);
    values.push_back(k < 50 ? 0.0 : 1.0);
  }
  const Ran r = bench.run(graph, {samples(times, values, true)}, {{"solver", "rk4"}, {"dt", 0.01}, {"duration", 3.0}});
  INFO(r.log);
  REQUIRE(r.status == "done");
  REQUIRE(r.seen.at("a").size() == 301);
  for (std::size_t k = 0; k < 301; ++k) CHECK(std::abs(r.seen.at("a")[k].first - times[k]) < 1e-9);
}

TEST_CASE("From series gives a vector as one port or a port per element, and a matrix as it is") {
  const Bench bench;
  const auto pair = [] { return samples({0.0, 1.0}, {1, 10, 3, 30}, false, 2); };
  // one port: a vector wire, which an element-wise block runs on
  const json whole = {
      {"nodes",
       {block("src", "from_series", {{"columns", "x v"}}), block("k", "gain", {{"k", 2}}), block("scope", "scope")}},
      {"edges", {wire("src", "y", "k", "u"), wire("k", "y", "scope", "a")}}};
  const Ran one = bench.run(whole, {pair()});
  INFO(one.log);
  REQUIRE(one.status == "done");
  CHECK(std::get<std::vector<double>>(one.at("a", 0.5)) == std::vector<double>{4, 40});

  const json split = {
      {"nodes", {block("src", "from_series", {{"form", "columns"}, {"columns", "x v"}}), block("scope", "scope")}},
      {"edges", {wire("src", "x", "scope", "a"), wire("src", "v", "scope", "b")}}};
  const Ran each = bench.run(split, {pair()});
  INFO(each.log);
  REQUIRE(each.status == "done");
  CHECK(each.number("a", 0.5) == 2.0);
  CHECK(each.number("b", 0.5) == 20.0);

  const auto* made = bench.catalog.find("from_series");
  REQUIRE(made);
  const auto matrix = made->make({}, {{"columns", "a b c; d e f"}});
  auto* source = dynamic_cast<tk::SeriesSource*>(matrix.get());
  REQUIRE(source);
  REQUIRE(source->data_columns() == 6);
  source->set_data({.times = {0.0}, .values = {1, 2, 3, 4, 5, 6}, .hold = true});
  const tk::Values out = matrix->step({}, {});
  CHECK(std::get<tk::Table>(out.at("y")) == tk::Table{{1, 2, 3}, {4, 5, 6}});
}

TEST_CASE("From series takes what its host reads for it, and a run says what is wrong by its block") {
  const Bench bench;
  const json graph = {
      {"flow_dir", "/project/flows"},
      {"nodes", {block("src", "from_series", {{"file", "../data/u.pbr"}, {"signal", "u"}}), block("scope", "scope")}},
      {"edges", {wire("src", "y", "scope", "a")}}};
  std::vector<std::string> asked;
  const core::SeriesReader read = [&](const std::string& node, const std::string& file, const std::string& signal) {
    asked = {node, file, signal};
    return samples({0.0}, {7}, true);
  };
  const Ran ran = bench.run(graph, {}, nullptr, read);
  INFO(ran.log);
  REQUIRE(ran.status == "done");
  CHECK(asked == std::vector<std::string>{"src", "/project/data/u.pbr", "u"});
  CHECK(ran.number("a", 0.0) == 7.0);

  asked.clear();  // data the host gave is not read again
  REQUIRE(bench.run(graph, {samples({0.0}, {8}, true)}, nullptr, read).status == "done");
  CHECK(asked.empty());

  const Ran wider = bench.run(graph, {}, nullptr, [](const std::string&, const std::string&, const std::string&) {
    return samples({0.0}, {1, 2}, true, 2);
  });
  CHECK(wider.status == "failed");
  CHECK_THAT(wider.log,
             ContainsSubstring("src: invalid graph: signal 'u' of u.pbr: has 2 values in each sample, not the 1"));
  const Ran broken = bench.run(graph, {}, nullptr,
                               [](const std::string&, const std::string&, const std::string&) -> core::SeriesInput {
                                 throw std::runtime_error("has no such signal");
                               });
  CHECK_THAT(broken.log, ContainsSubstring("src: invalid graph: signal 'u' of u.pbr: has no such signal"));
  const Ran gone = bench.run(graph, {}, nullptr,
                             [](const std::string&, const std::string&, const std::string&) -> core::SeriesInput {
                               throw core::SeriesFileError("is not there");
                             });
  CHECK_THAT(gone.log, ContainsSubstring("src: invalid graph: the file u.pbr is not there"));

  const Ran unread = bench.run(graph);
  CHECK(unread.status == "failed");
  CHECK_THAT(unread.log, ContainsSubstring("no samples of signal 'u'"));
  CHECK_THAT(bench.run(into_scope(json::object())).log, ContainsSubstring("pick a results file"));
}
