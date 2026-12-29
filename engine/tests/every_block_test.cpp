// Every built-in block, run in a flow of its own: its outputs follow its inputs, and each of its text and choice
// settings changes what the run gives. A block's own tests call step(); a run may read it another way (outputs(), for a
// block without feedthrough), and gives a text setting by its name in `config`, a choice also by its index in `params`.

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "paperboat/core/cache.hpp"
#include "paperboat/core/graph.hpp"
#include "paperboat/core/run.hpp"
#include "paperboat/core/station.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/solve.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;

namespace {

// What input `n` of the block under test is fed: a wave of its own, at 0 from 0.4 + 0.1 n to 0.7 + 0.1 n.
double wave(double t, double n) {
  const double rest = 0.4 + 0.1 * n;
  return t >= rest && t < rest + 0.3 ? 0.0 : 1.5 * std::cos(9.0 * t + n);
}

// One output for each type of port, all changing with time. `values`: the waves, or for a block that takes no others,
// numbers inside 0 to 1, or 0 and 1.
class Feed final : public tk::Block {
 public:
  static constexpr bool values_ports = true;
  Feed(const tk::Values& p, const tk::Config& c) : n_(tk::get_or(p, "n")), values_(c.at("values")) {}
  bool stateless() const override { return true; }
  tk::Values step(const tk::Context& ctx, const tk::Values&) override {
    const auto value = [&](double n) {
      const double w = wave(ctx.t, n);
      return values_ == "inside" ? 0.5 + w / 5 : values_ == "whole" ? (w > 0 ? 1.0 : 0.0) : w;
    };
    const double a = value(n_), b = value(n_ + 1);
    static const std::vector<std::string> parts = {" Ab", "cD", ",", "7", "ef "};
    const auto part = static_cast<std::size_t>(ctx.t / 0.25);
    return {{"signal", a},
            {"text", n_ > 0 ? parts[part % 5] : " Ab cD," + std::to_string(part * part) + ",ef "},
            {"vector", tk::Vector{a, b}},
            {"points", tk::Table{{a, b}, {b, 1.0}, {1.0, a}}},
            {"matrix", tk::Table{{4.0 + a, 1.0}, {0.5, 4.0 + b}}}};
  }

 private:
  double n_;
  std::string values_;
};

// Keeps what it is given, at each step: the outputs of the block under test, by port.
std::map<std::string, std::vector<tk::Value>> kept;
class Keep final : public tk::Block {
 public:
  static constexpr bool values_ports = true;
  Keep(const tk::Values&, const tk::Config& c) : port_(c.at("port")) {}
  tk::Values step(const tk::Context&, const tk::Values& in) override {
    const auto it = in.find("in");
    kept[port_].push_back(it == in.end() ? tk::Value{std::string("nothing")} : it->second);
    return {};
  }

 private:
  std::string port_;
};

const tk::Catalog& catalog() {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    auto feed = tk::define_block<Feed>("rig", {.type = "feed",
                                               .label = "Feed",
                                               .kind = tk::Kind::Source,
                                               .outputs = {{"signal"},
                                                           {"text", "text"},
                                                           {"vector", "vector"},
                                                           {"points", "points"},
                                                           tk::matrix_port("matrix")},
                                               .params = {{"n", 0.0}, {.id = "values", .type = "text"}}});
    feed.def.sample_time = "continuous";  // the run's solver reads it at its minor steps
    r.add(std::move(feed));
    r.add(tk::define_block<Keep>(
        "rig",
        {.type = "keep", .label = "Keep", .inputs = {{"in", "any"}}, .params = {{.id = "port", .type = "text"}}}));
    return r;
  }();
  static const tk::Catalog c = [] {
    std::string packages;
    for (const auto& name : tk::builtins().packages()) packages += (packages.empty() ? "\"" : ", \"") + name + "\"";
    return tk::load_descriptor("domain = \"rig\"\nimport = [" + packages + "]\n", registry);
  }();
  return c;
}

// The settings a block needs for its others to matter in these runs.
const std::map<std::string, json> needs = {
    {"fft", {{"size", "64"}}},
    {"from_series", {{"file", "a.pbr"}, {"signal", "u"}, {"form", "columns"}, {"columns", "p"}}},
    {"interval", {{"interval", 100}}},
    {"knob", {{"initial", 4.4}}},  // off a step of 3
    {"lamp", {{"threshold", 0.0}}},
    {"pid", {{"ki", 2.0}, {"u_min", -0.5}, {"u_max", 0.5}}},
    {"replace", {{"find", "cD"}, {"replace", "-"}}},
    {"slider", {{"initial", 4.4}}},  // off a step of 2.5
    {"state_space", {{"A", "-1"}, {"B", "1"}, {"C", "1"}, {"D", "0"}}},
    {"switch", {{"key", "KeyA"}}},
    {"timeout", {{"delay", 100}}},
    {"variable", {{"name", "v"}}},
};

// Another value for each text setting (a choice takes each of its options); a form's own by the form's name.
const std::map<std::string, std::string> another = {
    {"choice.options", "Rye, Corn"}, {"concat.separator", "; "},    {"constant.matrix.value", "1 2; 3 4"},
    {"constant.text.value", "bye"},  {"coordinates.names", "p q"},  {"coordinates.units", "m s"},
    {"demux.names", "p q"},          {"demux.units", "m s"},        {"format.template", "{x} is it"},
    {"from_series.columns", "q"},    {"from_series.file", "b.pbr"}, {"from_series.signal", "w"},
    {"from_series.unit", "m"},       {"function.f", "2 * t"},       {"key.key", "KeyA"},
    {"key_hold.key", "KeyA"},        {"mux.names", "p q"},          {"mux.units", "m s"},
    {"points.names", "p q"},         {"points.units", "m s"},       {"replace.find", "Ab"},
    {"replace.replace", "+"},        {"say.text", "bye"},           {"split.delimiter", "D"},
    {"state_space.A", "-2"},         {"state_space.B", "3"},        {"state_space.C", "2"},
    {"state_space.D", "1"},          {"state_space.x0", "1"},       {"sum.signs", "+-"},
    {"switch.key", "KeyB"},          {"to_series.file", "b.pbr"},   {"to_series.name", "w"},
    {"to_series.unit", "m"},         {"transfer_fn.den", "2 1"},    {"transfer_fn.num", "3"},
    {"variable.name", "w"},          {"zpk.poles", "-2"},           {"zpk.zeros", "-3"},
    {"knob.unit", "rad/s"},          {"slider.step", "2.5"},        {"knob.step", "3"},
    {"slider.unit", "rad/s"},
};

// Blocks that take no other numbers than these.
const std::map<std::string, std::string> feeds = {
    {"bessel", "inside"}, {"distribution", "inside"}, {"gamma", "inside"}, {"item", "whole"}};
// Options that say what the default finds by itself here.
const std::set<std::string> alike = {"constant.form=boolean",  // on is 1, as the number it starts with
                                     "from_series.interpolation=linear", "to_series.interpolation=linear"};
// Settings no run reads: the page's, and a group's port names.
const std::set<std::string> not_in_a_run = {"comment.text", "gauge.red_from", "inport.name",
                                            "lamp.color",   "lamp.label",     "outport.name"};
// Outputs that stay the same while the inputs change: the feeds keep their type and their size.
const std::set<std::string> steady = {"list_length.n", "size.cols", "size.rows", "type_of.y"};

struct Ran {
  std::string status = {}, errors = {};
  json ports = {};  // the block's, as its settings make them
  std::map<std::string, std::vector<tk::Value>> outputs = {};
  std::vector<json> said = {};  // the run's other messages, each with the step it came at
};

json ports_json(const std::vector<tk::PortDef>& ports) {
  json out = json::array();
  for (const auto& p : ports) {
    json components = json::array();
    for (const auto& c : p.components) components.push_back({c.id, c.unit});
    out.push_back({p.id, p.type, p.unit, components});
  }
  return out;
}

// The block `type` with `params` in a run of 2 s: a feed into each input but `unwired`, what each output gives kept.
Ran run(const std::string& type, const json& params, const std::string& unwired = {}) {
  json nodes = {{{"id", "b"}, {"type", type}, {"params", params}}}, edges = json::array();
  core::StationObjects none;
  const core::Graph alone = core::prepare_graph({{"nodes", nodes}, {"edges", edges}}, catalog(), none);
  const tk::BlockDef& def = alone.nodes.at("b").def;
  const std::string values = feeds.contains(type) ? feeds.at(type) : "waves";
  Ran out{.ports = {{"in", ports_json(def.inputs)}, {"out", ports_json(def.outputs)}}};
  for (std::size_t i = 0; i < def.inputs.size(); ++i) {
    const auto& in = def.inputs[i];
    if (in.id == unwired) continue;
    const std::string from = "from-" + in.id;
    if (in.type == "step") nodes.push_back({{"id", from}, {"type", "start"}});
    else nodes.push_back({{"id", from}, {"type", "feed"}, {"params", {{"n", i}, {"values", values}}}});
    const std::string port = in.type == "step"      ? "next"
                             : in.matrix            ? "matrix"
                             : in.type == "any"     ? "signal"
                             : in.type == "numbers" ? "vector"
                                                    : in.type;
    edges.push_back({{"from", {from, port}}, {"to", {"b", in.id}}});
  }
  for (const auto& o : def.outputs) {
    const std::string to = "to-" + o.id;
    if (o.type == "step") {  // a while on the path, then a line in the Console
      nodes.push_back({{"id", to}, {"type", "wait"}, {"params", {{"seconds", 0.6}}}});
      nodes.push_back({{"id", to + "-say"}, {"type", "say"}, {"params", {{"text", "by " + o.id}}}});
      edges.push_back({{"from", {"b", o.id}}, {"to", {to, "in"}}});
      edges.push_back({{"from", {to, "next"}}, {"to", {to + "-say", "in"}}});
    } else {
      nodes.push_back({{"id", to}, {"type", "keep"}, {"params", {{"port", o.id}}}});
      edges.push_back({{"from", {"b", o.id}}, {"to", {to, "in"}}});
    }
  }
  kept.clear();
  int steps = 0;
  const core::Station station{.engine = "test", .catalog = &catalog(), .run = {.duration = 2, .real_time = false}};
  const auto emit = [&](const json& m) {
    const auto what = m.at("type").get<std::string>();
    if (what == "log" && m.value("level", "") == "error") out.errors += m.value("text", "") + "\n";
    if (what != "signal" && what != "run.started" && what != "run.progress" && what != "run.finished")
      out.said.push_back({steps, m});
  };
  // Both keys held for a while, twice, B later than A
  const auto keys = [&] {
    const int at = steps++ % 100;
    tk::KeySet held;
    if (at >= 20 && at < 40) held.insert("KeyA");
    if (at >= 30 && at < 70) held.insert("KeyB");
    return held;
  };
  const json variables = {{{"name", "v"}, {"type", "number"}, {"value", 1}},
                          {{"name", "w"}, {"type", "number"}, {"value", 2}}};
  const auto read = [](const std::string& node, const std::string& file, const std::string& signal) {
    const double k = (file == "a.pbr" ? 1 : 2) * (signal == "u" ? 1 : 3);
    return core::SeriesInput{
        .node = node, .columns = 1, .samples = {.times = {0.5, 1.0, 1.5}, .values = {k, 3 * k, 2 * k}, .hold = false}};
  };
  out.status = core::run("r", {{"nodes", nodes}, {"edges", edges}}, json{{"objects", json::array()}}, station, emit,
                         keys, {}, nullptr, variables, nullptr, nullptr, nullptr, nullptr, {}, read);
  out.outputs = kept;
  return out;
}

bool same(const std::vector<tk::Value>& a, const std::vector<tk::Value>& b) {
  return std::ranges::equal(a, b, [](const auto& x, const auto& y) { return core::same_value(x, y); });
}
bool same(const Ran& a, const Ran& b) {
  return a.ports == b.ports && a.said == b.said &&
         std::ranges::equal(a.outputs, b.outputs, [](const auto& x, const auto& y) {
           return x.first == y.first && same(x.second, y.second);
         });
}

json with(json params, const json& more) {
  params.update(more);
  return params;
}

}  // namespace

TEST_CASE("every built-in block's outputs follow its inputs in a run") {
  std::size_t run_blocks = 0;
  for (const auto& entry : catalog().entries) {
    const std::string& type = entry.def.type;
    if (type == "feed" || type == "keep") continue;
    json forms = json::array({json::object()});
    if (!entry.def.forms.empty()) forms.clear();
    for (const auto& f : entry.def.forms) forms.push_back({{"form", f.name}});
    for (const auto& form : forms) {
      const json params = with(needs.contains(type) ? needs.at(type) : json::object(), form);
      INFO(type << " " << params.dump());
      const Ran ran = run(type, params);
      INFO(ran.errors);
      CHECK(ran.status == "done");
      ++run_blocks;
      if (ran.ports["in"].empty()) continue;  // a source: nothing to follow
      for (const auto& [port, values] : ran.outputs) {
        INFO("its output " << port << " never changes, though every input does");
        const bool moves = std::ranges::any_of(values, [&](const auto& v) { return !core::same_value(v, values[0]); });
        CHECK(moves == !steady.contains(type + "." + port));
      }
    }
  }
  CHECK(run_blocks > 80);
}

TEST_CASE("every text and choice setting of the built-in blocks changes what a run gives") {
  std::set<std::string> unused;
  for (const auto& [setting, value] : another) unused.insert(setting);
  for (const auto& entry : catalog().entries) {
    const std::string& type = entry.def.type;
    if (type == "feed" || type == "keep") continue;
    std::vector<std::pair<std::string, tk::ParamDef>> settings;
    for (const auto& p : entry.def.params) settings.emplace_back("", p);
    for (const auto& form : entry.def.forms)
      for (const auto& p : form.params) settings.emplace_back(form.name, p);
    for (const auto& [form, p] : settings) {
      if (p.is_number()) continue;
      const std::string setting = type + (form.empty() ? "" : "." + form) + "." + p.id;
      if (not_in_a_run.contains(setting) || !p.pins.empty()) continue;  // a pin: a run has its stand-in
      std::vector<std::string> values = p.options;
      if (p.type != "enum") {
        INFO("give " << setting << " another value here, or name it in not_in_a_run if no run reads it");
        CHECK(another.contains(setting));
        if (another.contains(setting)) values = {another.at(setting)};
        unused.erase(setting);
      }
      json params = needs.contains(type) ? needs.at(type) : json::object();
      if (!form.empty()) params["form"] = form;
      const std::string was = params.value(p.id, p.default_text);
      const Ran first = run(type, params, p.id);
      for (const auto& value : values) {
        if (value == was) continue;
        const Ran ran = run(type, with(params, {{p.id, value}}), p.id);
        INFO(setting << " = \"" << value << "\" for \"" << was << "\"");
        INFO(ran.errors);
        CHECK(ran.status == "done");
        CHECK(same(ran, first) == alike.contains(setting + "=" + value));
      }
    }
  }
  INFO("no block has these settings any more: " << json(unused).dump());
  CHECK(unused.empty());
}

namespace {

double first_number(const tk::Value& v) {
  const auto* vector = std::get_if<tk::Vector>(&v);
  return vector ? vector->at(0) : std::get<double>(v);
}

// source → block → kept: the block's output at each step (0.01 s) of a run of `seconds`, a vector's first number; what
// it was given is kept as "u". `held`: through a Zero-order hold, so it jumps at each step and holds in between.
std::vector<double> through(const json& source, const json& block, const std::string& in, double seconds,
                            const std::string& solver = "rk4", bool held = false) {
  const std::string gives = source["type"] != "feed" ? "y" : block["type"] == "state_space" ? "vector" : "signal";
  const auto keep = [](const char* id, const char* port) {
    return json{{"id", id}, {"type", "keep"}, {"params", {{"port", port}}}};
  };
  const json id = held ? json("hold") : source["id"];
  const json port = held ? json("y") : json(gives);
  json graph = {{"nodes", {source, block, keep("to", "y"), keep("from", "u")}},
                {"edges",
                 {{{"from", {id, port}}, {"to", {block["id"], in}}},
                  {{"from", {id, port}}, {"to", {"from", "in"}}},
                  {{"from", {block["id"], "y"}}, {"to", {"to", "in"}}}}}};
  if (held) {
    graph["nodes"].push_back({{"id", "hold"}, {"type", "zoh"}, {"params", {{"sample_time", 0.01}}}});
    graph["edges"].push_back({{"from", {source["id"], gives}}, {"to", {"hold", "u"}}});
  }
  const core::Station station{
      .engine = "test", .catalog = &catalog(), .run = {.duration = seconds, .real_time = false, .solver = solver}};
  kept.clear();
  REQUIRE(core::run("r", graph, json{{"objects", json::array()}}, station, [](const json&) {}, nullptr, {}) == "done");
  std::vector<double> out;
  for (const auto& v : kept.at("y")) out.push_back(first_number(v));
  REQUIRE(out.size() == static_cast<std::size_t>(std::lround(seconds / 0.01)) + 1);
  return out;
}

}  // namespace

TEST_CASE("Delay: a run gives what came in, its milliseconds later") {
  const auto late = [](const json& source, double ms) {
    return through(source, {{"id", "late"}, {"type", "delay"}, {"params", {{"delay", ms}}}}, "in", 2);
  };
  const auto step = late({{"id", "s"}, {"type", "step"}, {"params", {{"at", 0.5}}}}, 1000);
  for (std::size_t k = 0; k < step.size(); ++k) REQUIRE(step[k] == (k < 150 ? 0.0 : 1.0));
  const json ramp = {{"id", "r"}, {"type", "ramp"}};
  const auto shifted = [&](double ms, std::size_t steps) {
    const auto y = late(ramp, ms);
    return std::ranges::all_of(std::views::iota(std::size_t{0}, y.size()), [&](std::size_t k) {
      return std::abs(y[k] - (k < steps ? 0.0 : static_cast<double>(k - steps) * 0.01)) < 1e-9;
    });
  };
  CHECK(shifted(250, 25));
  CHECK(shifted(4, 1));  // under the clock step: one clock step
  CHECK(shifted(0, 0));  // straight through
}

TEST_CASE("a run's cvode or ida goes through the jumps of its input") {
  // x' = a x + u, y = c x + d u: with u held over a step h, x takes e^(a h) x + (e^(a h) - 1) / a u
  struct Case {
    std::string type;
    json params;
    double a, c, d;
  };
  const std::vector<Case> cases = {
      {"transfer_fn", {{"num", "1"}, {"den", "1 50"}}, -50, 1, 0},
      {"zpk", {{"zeros", ""}, {"poles", "-50"}, {"gain", 1}}, -50, 1, 0},
      {"state_space", {{"A", "-50"}, {"B", "1 0"}, {"C", "1"}, {"D", "0 0"}}, -50, 1, 0},
      {"derivative", {{"tau", 0.02}}, -50, -2500, 50},
      {"integrator", json::object(), 0, 1, 0},
  };
  for (const char* solver : {"cvode", "ida"}) {
    if (std::ranges::find(tk::solve::names(), solver) == tk::solve::names().end())
      SKIP("the engine is built without SUNDIALS");
    for (const auto& c : cases)
      for (int n = 0; n < 6; ++n) {
        INFO(c.type << " on " << solver << ", wave " << n);
        const auto y = through({{"id", "s"}, {"type", "feed"}, {"params", {{"n", n}, {"values", "waves"}}}},
                               {{"id", "b"}, {"type", c.type}, {"params", c.params}}, "u", 2, solver, true);
        const double e = std::exp(c.a * 0.01), of_u = c.a == 0 ? 0.01 : (e - 1) / c.a;
        // a Derivative starts in the steady state of its first input
        double x = c.type == "derivative" ? -first_number(kept.at("u").at(0)) / c.a : 0, off = 0, size = 0;
        for (std::size_t k = 0; k < y.size(); ++k) {
          const double u = first_number(kept.at("u").at(k)), exact = c.c * x + c.d * u;
          off = std::max(off, std::abs(y[k] - exact));
          size = std::max(size, std::abs(exact));
          x = e * x + of_u * u;
        }
        CHECK(off < 1e-4 * size);
      }
  }
}

TEST_CASE("a built-in block's curve is drawn open: a closed shape has a side to close it, not a line over the plate") {
  std::vector<std::pair<std::string, json>> icons;
  for (const auto& entry : catalog().entries) {
    icons.emplace_back(entry.def.type, entry.def.view.icon);
    for (const auto& form : entry.def.forms) icons.emplace_back(entry.def.type + " as " + form.name, form.view.icon);
  }
  for (const auto& [name, icon] : icons) {
    if (!icon.is_object()) continue;
    for (const auto& shape : icon.at("g")) {
      if (shape.at("t") != "poly") continue;
      const auto& p = shape.at("p");
      const double x0 = p.front()[0], y0 = p.front()[1], x1 = p.back()[0], y1 = p.back()[1];
      double lowest = 0;
      for (const auto& point : p) lowest = std::max(lowest, point[1].get<double>());
      INFO(name << ": use \"line\" for a curve; from its last point a \"poly\" goes back to its first");
      CHECK((x0 == x1 || (y0 == y1 && y0 == lowest)));
    }
  }
}

TEST_CASE("every built-in block has a sign of its own, or its value as one; a Note is its text") {
  for (const auto& entry : catalog().entries) {
    const auto& type = entry.def.type;
    const auto& view = entry.def.view;
    if (type == "feed" || type == "keep" || type == "comment") continue;
    INFO(type);
    CHECK((view.icon.is_object() || !view.glyph.empty() || !view.value.empty()));
  }
}
