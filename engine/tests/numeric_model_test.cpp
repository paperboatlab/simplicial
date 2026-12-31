// NumericModel (#258, E1): a Model on arrays of doubles, run by the engine with no map per call, and Model's Values
// forms as its adapters by its linked block's ports. A Model in both forms gives the same bits.
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "paperboat/core/run.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;

namespace {

// A ball pushed by u, bouncing on the floor and counting its bounces in d (as rig::CountingBall): x = [h, v],
// h'' = u − 9.81 until `stop` bounces, then u. Its outputs: h, v, bounces and h + u (feedthrough).
struct PushedValues final : tk::Model {
  explicit PushedValues(const tk::Values& p)
      : Model({tk::get_or(p, "h0", 1), 0.0}, tk::get_text(p, "solver", "")),
        e(tk::get_or(p, "e", 0.8)),
        stop(tk::get_or(p, "stop", 1e9)) {
    discrete() = {0.0};
  }
  tk::solve::State derivatives(double, const tk::solve::State& s, const tk::Values& in) const override {
    return {s[1], tk::get_or(in, "u") + (d()[0] >= stop ? 0.0 : -9.81)};
  }
  tk::Values outputs(double, const tk::solve::State& s, const tk::Values& in) const override {
    return {{"h", s[0]}, {"v", s[1]}, {"bounces", d()[0]}, {"hu", s[0] + tk::get_or(in, "u")}};
  }
  bool feedthrough() const override { return true; }
  tk::solve::State events(double, const tk::solve::State& s, const tk::Values& in) const override {
    return {s[0], tk::get_or(in, "u") - 5};
  }
  void on_event(std::size_t which, double, tk::solve::State& s, const tk::Values& in) override {
    if (which == 1) {
      s[1] += tk::get_or(in, "u");
      return;
    }
    if (s[1] >= 0) return;
    s = {0.0, -e * s[1]};
    discrete()[0] += 1;
  }
  tk::Values read() const override {
    return {{"h", x()[0]}, {"v", x()[1]}, {"bounces", d()[0]}, {"hu", x()[0] + held}};
  }
  void step(const tk::Context& ctx, const tk::Values& in) override {
    held = tk::get_or(in, "u");
    Model::step(ctx, in);
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
  double e, stop, held = 0;
};

// The same ball on numbers: u[0] is its input u; y is h, v, bounces, hu in its outputs' order.
struct PushedNumbers final : tk::NumericModel {
  explicit PushedNumbers(const tk::Values& p)
      : NumericModel({tk::get_or(p, "h0", 1), 0.0}, tk::get_text(p, "solver", "")),
        e(tk::get_or(p, "e", 0.8)),
        stop(tk::get_or(p, "stop", 1e9)) {
    discrete() = {0.0};
  }
  void derivatives_into(double, std::span<const double> s, std::span<const double> u,
                        std::span<double> dx) const override {
    dx[0] = s[1];
    dx[1] = u[0] + (d()[0] >= stop ? 0.0 : -9.81);
  }
  void outputs_into(double, std::span<const double> s, std::span<const double> u, std::span<double> y) const override {
    y[0] = s[0];
    y[1] = s[1];
    y[2] = d()[0];
    y[3] = s[0] + u[0];
  }
  bool feedthrough() const override { return true; }
  std::size_t event_count() const override { return 2; }
  void events_into(double, std::span<const double> s, std::span<const double> u, std::span<double> g) const override {
    g[0] = s[0];
    g[1] = u[0] - 5;
  }
  void take_event(std::size_t which, double, std::span<double> s, std::span<const double> u) override {
    if (which == 1) {
      s[1] += u[0];
      return;
    }
    if (s[1] >= 0) return;
    s[1] = -e * s[1];
    s[0] = 0.0;
    discrete()[0] += 1;
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
  double e, stop;
};

struct Seen {
  int calls = 0, narrow = 0;  // how often it was called, and with fewer numbers than it has
  double first = 0, rest = 0;  // the sums of what it read
};

// Forty inputs and two outputs, all read and written in every call, and what it found there (#864).
struct Wide final : tk::NumericModel {
  static constexpr std::size_t kInputs = 40;
  static inline Seen seen = {};
  explicit Wide(const tk::Values& p) : NumericModel({0.0}, tk::get_text(p, "solver", "")) {}
  static double sum(std::span<const double> u) {
    ++seen.calls;
    if (u.size() < kInputs) return ++seen.narrow, 0.0;
    seen.first += std::abs(u[0]);
    for (std::size_t i = 1; i < kInputs; ++i) seen.rest += u[i] != 0;
    return u[0];
  }
  void derivatives_into(double, std::span<const double>, std::span<const double> u,
                        std::span<double> dx) const override {
    dx[0] = sum(u);
  }
  void outputs_into(double, std::span<const double> s, std::span<const double> u, std::span<double> y) const override {
    sum(u);
    if (y.size() < 2) return void(++seen.narrow);
    y[0] = s[0];
    y[1] = 7;
  }
  bool feedthrough() const override { return true; }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
};

tk::ObjectDef wide() {
  std::vector<tk::PortDef> inputs;
  for (std::size_t i = 0; i < Wide::kInputs; ++i) inputs.push_back({"u" + std::to_string(i)});
  return {.type = "wide",
          .label = "Wide",
          .props = {{.id = "solver", .type = "text"}},
          .block =
              tk::BlockDef{.type = "wide",
                           .label = "Wide",
                           .kind = tk::Kind::Source,
                           .inputs = inputs,
                           .outputs = {{"y"}, {"seven"}},
                           .params = {{.id = "form", .type = "enum", .default_text = "all", .options = {"all", "one"}}},
                           .forms = {{.name = "all", .inputs = inputs, .outputs = {{"y"}, {"seven"}}},
                                     {.name = "one", .inputs = {{"u0"}}, .outputs = {{"y"}}}}}};
}

// Values of numbers as a map that compares (Values' don't: a Handle has no ==).
std::map<std::string, double> as_map(const tk::Values& values) {
  std::map<std::string, double> out;
  for (const auto& [id, v] : values) out[id] = std::get<double>(v);
  return out;
}

// Works in steps: one more each clock step.
struct Counter final : tk::NumericModel {
  explicit Counter(const tk::Values& p) : NumericModel({0.0}, tk::get_text(p, "solver", "discrete")) {}
  void derivatives_into(double, std::span<const double> x, std::span<const double>,
                        std::span<double> dx) const override {
    dx[0] = x[0] + 1;
  }
  void outputs_into(double, std::span<const double> x, std::span<const double>, std::span<double> y) const override {
    y[0] = x[0];
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
};

// x' = 1000 x from 1: past the largest number within a second or so.
struct Runaway final : tk::NumericModel {
  explicit Runaway(const tk::Values& p) : NumericModel({1.0}, tk::get_text(p, "solver", "")) {}
  void derivatives_into(double, std::span<const double> x, std::span<const double>,
                        std::span<double> dx) const override {
    dx[0] = 1000 * x[0];
  }
  void outputs_into(double, std::span<const double> x, std::span<const double>, std::span<double> y) const override {
    y[0] = x[0];
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
};

// A tank x' = -sqrt(x) from 1: empty at 2 s, where the root of what is left below zero is no number.
struct Draining final : tk::NumericModel {
  explicit Draining(const tk::Values& p) : NumericModel({1.0}, tk::get_text(p, "solver", "")) {}
  void derivatives_into(double, std::span<const double> x, std::span<const double>,
                        std::span<double> dx) const override {
    dx[0] = -std::sqrt(x[0]);
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
};

// x' is past every number below 0.5, from 0: its event, at 0.25, puts x to 1, where it rests.
struct Caught final : tk::NumericModel {
  explicit Caught(const tk::Values& p) : NumericModel({0.0}, tk::get_text(p, "solver", "")) {}
  void derivatives_into(double, std::span<const double> x, std::span<const double>,
                        std::span<double> dx) const override {
    dx[0] = x[0] < 0.5 ? std::numeric_limits<double>::infinity() : 0.0;
  }
  std::size_t event_count() const override { return 1; }
  void events_into(double, std::span<const double> x, std::span<const double>, std::span<double> g) const override {
    g[0] = x[0] - 0.25;
  }
  void take_event(std::size_t, double, std::span<double> x, std::span<const double>) override { x[0] = 1; }
  void outputs_into(double, std::span<const double> x, std::span<const double>, std::span<double> y) const override {
    y[0] = x[0];
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
};

// Its outputs are the time, its input, and a state that counts the same time (x' = 1).
struct Timer final : tk::NumericModel {
  explicit Timer(const tk::Values& p) : NumericModel({0.0}, tk::get_text(p, "solver", "")) {}
  void derivatives_into(double, std::span<const double>, std::span<const double>, std::span<double> dx) const override {
    dx[0] = 1;
  }
  void outputs_into(double t, std::span<const double> x, std::span<const double> u,
                    std::span<double> y) const override {
    y[0] = t;
    y[1] = u[0];
    y[2] = x[0];
  }
  bool feedthrough() const override { return true; }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
};

// Its state takes its input by an event that is due at the start: +1 at t = 0 and -1 just after, until it is taken, or,
// with `forgets`, also then. y is that state, n how often the event was taken.
struct Initialised final : tk::NumericModel {
  explicit Initialised(const tk::Values& p)
      : NumericModel({0.0}, tk::get_text(p, "solver", "")), forgets(tk::get_or(p, "forgets", 0) != 0) {
    discrete() = {0.0};
  }
  void derivatives_into(double, std::span<const double>, std::span<const double>, std::span<double> dx) const override {
    dx[0] = 0;
  }
  void outputs_into(double, std::span<const double> x, std::span<const double>, std::span<double> y) const override {
    y[0] = x[0];
    y[1] = d()[0];
  }
  std::size_t event_count() const override { return 1; }
  void events_into(double t, std::span<const double>, std::span<const double>, std::span<double> g) const override {
    g[0] = t <= 0 || (!forgets && d()[0] > 0) ? 1 : -1;
  }
  void take_event(std::size_t, double, std::span<double> x, std::span<const double> u) override {
    x[0] = u[0];
    discrete()[0] += 1;
  }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
  bool forgets;
};

// A rig with a feedback pin (D9, input 0, no feedthrough) and a direct model input (angle, input 1, feedthrough):
// A0 reads angle from the first sample, while D9 stays 0 in outputs_into() and closes a loop without an algebraic loop.
struct RigNumbers final : tk::NumericModel {
  explicit RigNumbers(const tk::Values&) : NumericModel({0.0}) {}
  void derivatives_into(double, std::span<const double>, std::span<const double> u,
                        std::span<double> dx) const override {
    held_d9_ = u[0];
    dx[0] = u[0];
  }
  void outputs_into(double, std::span<const double>, std::span<const double> u, std::span<double> y) const override {
    y[0] = u[1];
    y[1] = u[0];
    y[2] = held_d9_;
  }
  bool feedthrough() const override { return false; }
  bool feedthrough_from(std::size_t index) const override { return index == 1; }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
  mutable double held_d9_ = 0.0;
};

struct RigValues final : tk::Model {
  explicit RigValues(const tk::Values&) : Model({0.0}) {}
  tk::solve::State derivatives(double, const tk::solve::State&, const tk::Values& in) const override {
    held_d9_ = tk::get_or(in, "D9");
    return {held_d9_};
  }
  tk::Values outputs(double, const tk::solve::State&, const tk::Values& in) const override {
    return {{"A0", tk::get_or(in, "angle")}, {"seen_d9", tk::get_or(in, "D9")}, {"held_d9", held_d9_}};
  }
  tk::Values read() const override { return {}; }
  bool feedthrough() const override { return false; }
  bool feedthrough_from(std::size_t index) const override { return index == 1; }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
  mutable double held_d9_ = 0.0;
};

// Ends a run once it is 0.1 s on.
struct Bell final : tk::DomainState {
  std::optional<std::string> step(const tk::Context& ctx) override {
    if (ctx.t + ctx.dt < 0.1 - 1e-9) return std::nullopt;
    return "the bell rang";
  }
};

tk::ObjectDef plain(const std::string& type) {
  return {.type = type,
          .label = type,
          .props = {{.id = "solver", .type = "text"}},
          .block = tk::BlockDef{.type = type, .label = type, .kind = tk::Kind::Source, .outputs = {{"y"}}}};
}

tk::ObjectDef pushed(const std::string& type) {
  return {.type = type,
          .label = "Pushed ball",
          .props = {{.id = "h0", .default_value = 1},
                    {.id = "e", .default_value = 0.8},
                    {.id = "stop", .default_value = 1e9},
                    {.id = "solver", .type = "text"}},
          .block = tk::BlockDef{.type = type,
                                .label = "Pushed ball",
                                .kind = tk::Kind::Source,
                                .inputs = {{"u"}},
                                .outputs = {{"h"}, {"v"}, {"bounces"}, {"hu"}}}};
}

const tk::Catalog& catalog() {
  static const tk::Registry registry = [] {
    tk::Registry r = rig::registry();
    r.add(tk::define_object<PushedValues>("rig", pushed("pushed-values")));
    r.add(tk::define_object<PushedNumbers>("rig", pushed("pushed-numbers")));
    r.add(tk::define_object<Wide>("rig", wide()));
    r.add(tk::define_object<Runaway>(
        "rig",
        {.type = "runaway",
         .label = "Runaway",
         .props = {{.id = "solver", .type = "text"}},
         .block = tk::BlockDef{.type = "runaway", .label = "Runaway", .kind = tk::Kind::Source, .outputs = {{"y"}}}}));
    r.add(tk::define_object<Timer>("rig", {.type = "timer",
                                           .label = "Timer",
                                           .props = {{.id = "solver", .type = "text"}},
                                           .block = tk::BlockDef{.type = "timer",
                                                                 .label = "Timer",
                                                                 .kind = tk::Kind::Source,
                                                                 .inputs = {{"u"}},
                                                                 .outputs = {{"time"}, {"fed"}, {"x"}}}}));
    r.add(tk::define_object<Initialised>("rig", {.type = "initialised",
                                                 .label = "Initialised",
                                                 .props = {{.id = "solver", .type = "text"}, {.id = "forgets"}},
                                                 .block = tk::BlockDef{.type = "initialised",
                                                                       .label = "Initialised",
                                                                       .kind = tk::Kind::Source,
                                                                       .inputs = {{"u"}},
                                                                       .outputs = {{"y"}, {"n"}}}}));
    r.add(tk::define_object<Draining>("rig", plain("draining")));
    r.add(tk::define_object<Caught>("rig", plain("caught")));
    r.add(tk::define_object<RigNumbers>("rig", {.type = "rig-numbers",
                                                .label = "Rig numbers",
                                                .block = tk::BlockDef{.type = "rig-numbers",
                                                                      .label = "Rig numbers",
                                                                      .kind = tk::Kind::Source,
                                                                      .inputs = {{"D9"}, {"angle"}},
                                                                      .outputs = {{"A0"}, {"seen_d9"}, {"held_d9"}}}}));
    r.add(tk::define_object<RigValues>("rig", {.type = "rig-values",
                                               .label = "Rig values",
                                               .block = tk::BlockDef{.type = "rig-values",
                                                                     .label = "Rig values",
                                                                     .kind = tk::Kind::Source,
                                                                     .inputs = {{"D9"}, {"angle"}},
                                                                     .outputs = {{"A0"}, {"seen_d9"}, {"held_d9"}}}}));
    r.add(tk::define_object<Counter>(
        "rig",
        {.type = "counter",
         .label = "Counter",
         .props = {{.id = "solver", .type = "text", .default_text = "discrete"}},
         .block = tk::BlockDef{.type = "counter", .label = "Counter", .kind = tk::Kind::Source, .outputs = {{"n"}}}}));
    return r;
  }();
  static const tk::Catalog c = tk::load_descriptor(
      "domain = \"rig\"\nimport = [\"base\", \"math\", \"signal\", \"discrete\", \"board\", \"step\"]\n", registry);
  return c;
}

// Every signal message of a run of the ball of `type`, pushed by a sine of amplitude 6 (its events at u = 5),
// on `settings`.
std::vector<json> signals(const std::string& type, const json& props, const json& settings) {
  std::vector<json> out;
  const core::Station spec{.engine = "test", .catalog = &catalog(), .run = {.duration = 3, .real_time = false}};
  const json station = {{"objects", {{{"id", "ball"}, {"type", type}, {"props", props}}}}};
  const json graph = {{"nodes",
                       {{{"id", "ball"}, {"type", type}},
                        {{"id", "push"}, {"type", "sine"}, {"params", {{"amplitude", 6}, {"frequency", 1}}}},
                        {{"id", "gh"}, {"type", "graph"}},
                        {{"id", "gn"}, {"type", "graph"}},
                        {{"id", "gu"}, {"type", "graph"}}}},
                      {"edges",
                       {{{"from", {"push", "y"}}, {"to", {"ball", "u"}}},
                        {{"from", {"ball", "h"}}, {"to", {"gh", "in"}}},
                        {{"from", {"ball", "bounces"}}, {"to", {"gn", "in"}}},
                        {{"from", {"ball", "hu"}}, {"to", {"gu", "in"}}}}}};
  REQUIRE(core::run(
              "r", graph, station, spec,
              [&](const json& m) {
                if (m["type"] == "signal") out.push_back(m);
              },
              nullptr, {}, settings) == "done");
  return out;
}

// What the graphs "y", "held" (y through a zero-order hold) and "n" showed, of a run of an Initialised named "m",
// with `into` giving its input.
std::map<std::string, std::vector<double>> initialised(const json& into, const json& edges,
                                                       const json& props = json::object()) {
  std::map<std::string, std::vector<double>> out;
  const core::Station spec{.engine = "test", .catalog = &catalog(), .run = {.duration = 0.3, .real_time = false}};
  const json station = {{"objects", {{{"id", "m"}, {"type", "initialised"}, {"props", props}}}}};
  json nodes = {{{"id", "m"}, {"type", "initialised"}},
                {{"id", "two"}, {"type", "constant"}, {"params", {{"value", 2}}}},
                {{"id", "hold"}, {"type", "zoh"}, {"params", {{"sample_time", 0.1}}}},
                {{"id", "y"}, {"type", "graph"}},
                {{"id", "held"}, {"type", "graph"}},
                {{"id", "n"}, {"type", "graph"}}};
  nodes.insert(nodes.end(), into.begin(), into.end());
  json wires = {{{"from", {"m", "y"}}, {"to", {"y", "in"}}},
                {{"from", {"m", "y"}}, {"to", {"hold", "u"}}},
                {{"from", {"hold", "y"}}, {"to", {"held", "in"}}},
                {{"from", {"m", "n"}}, {"to", {"n", "in"}}}};
  wires.insert(wires.end(), edges.begin(), edges.end());
  std::string said;  // the run's other messages, shown when it fails
  const std::string ended = core::run(
      "r", {{"nodes", nodes}, {"edges", wires}}, station, spec,
      [&](const json& msg) {
        if (msg["type"] == "signal") out[msg["node"]].push_back(msg["v"].get<double>());
        else said += msg.dump() + "\n";
      },
      nullptr, {}, nullptr);
  INFO(said);
  REQUIRE(ended == "done");
  return out;
}

}  // namespace

TEST_CASE("an event that is due at the start is taken before the first samples") {
  const json straight = {{{"from", {"two", "y"}}, {"to", {"m", "u"}}}};
  for (const int forgets : {0, 1}) {
    auto seen = initialised(json::array(), straight, {{"forgets", forgets}});
    INFO("forgets " << forgets);
    CHECK(seen["y"].front() == 2);
    CHECK(seen["held"].front() == 2);  // the block with a sample time took it after the event
    CHECK(seen["n"].front() == 1);
    CHECK(seen["n"].back() == 1);  // once, not again as the first step ends
  }
  // an input from a block with a sample time isn't there before the first pass: taken as the first step ends
  auto sampled =
      initialised(json::array({{{"id", "z"}, {"type", "zoh"}, {"params", {{"sample_time", 0.1}}}}}),
                  {{{"from", {"two", "y"}}, {"to", {"z", "u"}}}, {{"from", {"z", "y"}}, {"to", {"m", "u"}}}});
  CHECK(sampled["y"].front() == 0);
  CHECK(sampled["y"].back() == 2);
  // a loop through the model runs as it did: u = 2 + y / 2
  auto looped =
      initialised({{{"id", "half"}, {"type", "gain"}, {"params", {{"k", 0.5}}}}, {{"id", "add"}, {"type", "sum"}}},
                  {{{"from", {"m", "y"}}, {"to", {"half", "u"}}},
                   {{"from", {"two", "y"}}, {"to", {"add", "a"}}},
                   {{"from", {"half", "y"}}, {"to", {"add", "b"}}},
                   {{"from", {"add", "y"}}, {"to", {"m", "u"}}}});
  CHECK(looped["y"].front() == 0);
  CHECK(looped["y"].back() == 2);
}

TEST_CASE("a NumericModel runs as the same Model on Values, bit for bit (#258)") {
  const json props = {{"h0", 1}, {"e", 0.8}, {"stop", 4}};
  for (const json& settings :
       {json{{"solver", "rk4"}},
        json{{"solver", "rk45"}, {"solver_options", {{"rtol", 1e-9}, {"atol", 1e-12}, {"max_step", 0.02}}}}}) {
    const auto values = signals("pushed-values", props, settings);
    const auto numbers = signals("pushed-numbers", props, settings);
    REQUIRE(values.size() > 100);
    CHECK(numbers == values);
  }
  // one that works in steps steps itself: step() and read(), its adapters, under the inputs it held
  json own = props;
  own["solver"] = "discrete";
  const auto values = signals("pushed-values", own, {{"solver", "rk4"}});
  REQUIRE(values.size() > 100);
  CHECK(signals("pushed-numbers", own, {{"solver", "rk4"}}) == values);
}

TEST_CASE("a NumericModel's Values forms are adapters by its linked block's ports (#258)") {
  const tk::Values props = {{"h0", 2.0}, {"e", 0.5}, {"stop", 1.0}};
  const PushedValues values(props);
  PushedNumbers numbers(props);
  numbers.set_ports({"u"}, {"h", "v", "bounces", "hu"});
  const tk::solve::State x = {0.25, -3.0};
  const tk::Values in = {{"u", 1.5}};
  CHECK(numbers.derivatives(0, x, in) == values.derivatives(0, x, in));
  CHECK(numbers.derivatives(0, x, {}) == values.derivatives(0, x, {}));  // unwired: u reads 0
  CHECK(as_map(numbers.outputs(0, x, in)) == as_map(values.outputs(0, x, in)));
  CHECK(numbers.events(0, x, in) == values.events(0, x, in));
  auto a = x, b = x;
  PushedValues moved(props);
  moved.on_event(0, 0, a, in);
  numbers.on_event(0, 0, b, in);
  CHECK(a == b);
  CHECK(numbers.d() == moved.d());

  // made through define_object, its ports are its linked block's
  const auto* made = catalog().find_object("pushed-numbers");
  REQUIRE(made);
  const auto instance = made->make(props);
  const auto* numeric = dynamic_cast<const tk::NumericModel*>(instance.get());
  REQUIRE(numeric);
  CHECK(numeric->input_ids() == std::vector<std::string>{"u"});
  CHECK(numeric->output_ids() == std::vector<std::string>{"h", "v", "bounces", "hu"});
}

TEST_CASE("an object reads 0 at each input that no block of the flow has (#864)") {
  const core::Station spec{.engine = "test", .catalog = &catalog(), .run = {.duration = 1, .real_time = false}};
  const json sine = {{"id", "push"}, {"type", "sine"}, {"params", {{"amplitude", 6}, {"frequency", 1}}}};
  const json shown = {{"id", "shown"}, {"type", "graph"}};
  const auto linked = [](const char* form) {
    return json{{"id", "wide"}, {"type", "wide"}, {"params", {{"form", form}}}};
  };
  const auto wire = [](json from, json to) { return json{{"from", std::move(from)}, {"to", std::move(to)}}; };
  const json pushed = wire({"push", "y"}, {"wide", "u0"}), plotted = wire({"wide", "y"}, {"shown", "in"});
  struct Case {
    const char* what;
    json nodes, edges;
    bool pushed;  // u0 is wired
  };
  for (const Case& c : {
           Case{"an empty flow", json::array(), json::array(), false},
           Case{"no block with an input", json::array({sine}), json::array(), false},
           Case{"a block with one input", json::array({sine, shown}),
                json::array({wire({"push", "y"}, {"shown", "in"})}), false},
           Case{"its block, all its inputs", json::array({sine, shown, linked("all")}), json::array({pushed, plotted}),
                true},
           Case{"its block in a form with one input", json::array({sine, shown, linked("one")}),
                json::array({pushed, plotted}), true},
       })
    for (const char* solver : {"", "discrete"}) {  // integrated by the run, and stepping itself
      INFO(c.what << ", solver " << solver);
      Wide::seen = {};
      const json station = {{"objects", {{{"id", "wide"}, {"type", "wide"}, {"props", {{"solver", solver}}}}}}};
      std::vector<double> samples;
      REQUIRE(core::run("r", {{"nodes", c.nodes}, {"edges", c.edges}}, station, spec,
                        [&](const json& m) {
                          if (m["type"] == "signal" && m["node"] == "shown") samples.push_back(m["v"].get<double>());
                        },
                        nullptr, {}, {{"solver", "rk4"}}) == "done");
      CHECK(Wide::seen.calls > 100);
      CHECK(Wide::seen.narrow == 0);
      CHECK(Wide::seen.rest == 0);
      CHECK((Wide::seen.first > 0) == c.pushed);
      if (c.pushed) CHECK(std::ranges::any_of(samples, [](double y) { return y > 0.1 && y < 7; }));
    }
}

TEST_CASE("an object that works in steps runs beside what rk4 integrates; one that names another solver is refused") {
  const core::Station spec{.engine = "test", .catalog = &catalog(), .run = {.duration = 1, .real_time = false}};
  const json graph = {{"nodes",
                       {{{"id", "n"}, {"type", "counter"}},
                        {{"id", "three"}, {"type", "constant"}, {"params", {{"value", 3}}}},
                        {{"id", "sum"}, {"type", "integrator"}},
                        {{"id", "steps"}, {"type", "graph"}},
                        {{"id", "area"}, {"type", "graph"}}}},
                      {"edges",
                       {{{"from", {"n", "n"}}, {"to", {"steps", "in"}}},
                        {{"from", {"three", "y"}}, {"to", {"sum", "u"}}},
                        {{"from", {"sum", "y"}}, {"to", {"area", "in"}}}}}};
  const auto run = [&](const json& props, std::map<std::string, double>& last, std::string& errors) {
    const json station = {{"objects", {{{"id", "n"}, {"type", "counter"}, {"props", props}}}}};
    return core::run("r", graph, station, spec,
                     [&](const json& m) {
                       if (m["type"] == "signal") last[m["node"].get<std::string>()] = m["v"].get<double>();
                       if (m["type"] == "log" && m.value("level", "") == "error") errors += m.value("text", "") + "\n";
                     },
                     nullptr, {}, {{"solver", "rk4"}});
  };
  std::map<std::string, double> last;
  std::string errors;
  REQUIRE(run(json::object(), last, errors) == "done");
  CHECK(last["steps"] == 100);  // x = x + 1 once each clock step
  CHECK(std::abs(last["area"] - 3) < 1e-12);
  CHECK(run({{"solver", "rk4"}}, last, errors) == "failed");
  CHECK(errors == "n: invalid graph: the run's solver integrates it now: delete the word \"rk4\"\n");
}

TEST_CASE("an object whose state grows past every number ends the run, which names it") {
  const core::Station spec{.engine = "test", .catalog = &catalog(), .run = {.duration = 5, .real_time = false}};
  const json station = {{"objects", {{{"id", "plant"}, {"type", "runaway"}}}}};
  const json alone = {{"nodes", json::array()}, {"edges", json::array()}};
  // and in a Step flow, where an object steps itself, on a solver all the same
  const json steps = {
      {"nodes",
       {{{"id", "start"}, {"type", "start"}}, {{"id", "wait"}, {"type", "wait"}, {"params", {{"seconds", 3}}}}}},
      {"edges", {{{"from", {"start", "next"}}, {"to", {"wait", "in"}}}}}};
  for (const json& graph : {alone, steps})
    for (const char* solver : {"rk4", "rk45"}) {
      std::string errors, node, said;
      const auto status = core::run("r", graph, station, spec,
                                    [&](const json& m) {
                                      if (m["type"] != "log" || m.value("level", "") != "error") return;
                                      errors += m.value("text", "") + "\n";
                                      node += m.value("node", "");
                                      said += m.value("msg", "");
                                    },
                                    nullptr, {}, {{"solver", solver}});
      INFO(solver << " " << graph.dump() << " " << errors);
      CHECK(status == "failed");
      CHECK(errors.starts_with("plant: its state is no longer finite: the run stopped at "));
      CHECK((errors.find("RK45") == std::string::npos) == (std::string(solver) == "rk45"));
      CHECK(node == "plant");
      CHECK(said == "simplicial.msg.not-finite");
    }
}

TEST_CASE("an object an adaptive solver gives up on is told its value is no number, and one its event saves runs on") {
  const core::Station spec{.engine = "test", .catalog = &catalog(), .run = {.duration = 5, .real_time = false}};
  const json alone = {{"nodes", json::array()}, {"edges", json::array()}};
  const json steps = {
      {"nodes",
       {{{"id", "start"}, {"type", "start"}}, {{"id", "wait"}, {"type", "wait"}, {"params", {{"seconds", 3}}}}}},
      {"edges", {{{"from", {"start", "next"}}, {"to", {"wait", "in"}}}}}};
  const auto run = [&](const std::string& type, const json& graph, const char* solver, std::string& errors,
                       std::string& said) {
    const json station = {{"objects", {{{"id", "plant"}, {"type", type}}}}};
    return core::run("r", graph, station, spec,
                     [&](const json& m) {
                       if (m["type"] != "log" || m.value("level", "") != "error") return;
                       errors += m.value("text", "") + "\n";
                       said += m.value("msg", "");
                     },
                     nullptr, {}, {{"solver", solver}});
  };
  for (const json& graph : {alone, steps})
    for (const char* solver : {"rk45", "cvode", "ida"}) {
      std::string errors, said;
      const auto status = run("draining", graph, solver, errors, said);
      INFO(solver << " " << graph.dump() << " " << errors);
      CHECK(status == "failed");
      CHECK(errors.starts_with("plant: it gave a value that isn't a number: the run stopped at "));
      CHECK(said == "simplicial.msg.not-a-number");
    }
  std::string errors, said;
  const auto status = run("caught", alone, "rk4", errors, said);
  INFO(errors);
  CHECK(status == "done");
  CHECK(errors.empty());
}

// The lines a run logs at its end for its objects, of one that a sine of amplitude 6 feeds and one the flow lacks.
std::vector<std::string> readout(const json& settings, double duration, bool bell = false) {
  std::vector<std::string> out;
  core::Station spec{.engine = "test", .catalog = &catalog(), .run = {.duration = duration, .real_time = false}};
  if (bell) spec.state = [] { return std::make_unique<Bell>(); };
  const json station = {{"objects",
                         {{{"id", "fed"}, {"type", "timer"}, {"props", json::object()}},
                          {{"id", "alone"}, {"type", "timer"}, {"props", json::object()}}}}};
  const json graph = {{"nodes",
                       {{{"id", "fed"}, {"type", "timer"}},
                        {{"id", "push"}, {"type", "sine"}, {"params", {{"amplitude", 6}, {"frequency", 1}}}}}},
                      {"edges", {{{"from", {"push", "y"}}, {"to", {"fed", "u"}}}}}};
  REQUIRE(core::run(
              "r", graph, station, spec,
              [&](const json& m) {
                if (m["type"] != "log") return;
                const auto text = m["text"].get<std::string>();
                if (text.starts_with("fed: ") || text.starts_with("alone: ")) out.push_back(text);
              },
              nullptr, {}, settings) == "done");
  return out;
}

TEST_CASE("a NumericModel reads out at the end of a run at the time and inputs there") {
  for (const char* solver : {"rk4", "rk45"}) {
    CAPTURE(solver);
    CHECK(readout({{"solver", solver}}, 0.25) ==
          std::vector<std::string>{"fed: fed = 6, time = 0.25, x = 0.25", "alone: fed = 0, time = 0.25, x = 0.25"});
  }
  // a run that its station ends early: where the states are, a step past the last pass
  const auto lines = readout({{"solver", "rk4"}}, 1, true);
  REQUIRE(lines.size() == 2);
  CHECK(lines[1] == "alone: fed = 0, time = 0.1, x = 0.1");
  CHECK(lines[0].ends_with("time = 0.1, x = 0.1"));
}

TEST_CASE("a Model with feedthrough_from reads that input at t = 0 without an algebraic loop") {
  static_assert(PAPERBOAT_MODEL_FEEDTHROUGH_FROM == 1);
  for (const std::string type : {"rig-numbers", "rig-values"}) {
    CAPTURE(type);
    std::map<std::string, std::vector<std::pair<double, double>>> series;
    std::string errors;
    const core::Station spec{.engine = "test", .catalog = &catalog(), .run = {.duration = 0.05, .real_time = false}};
    const json station = {{"objects", {{{"id", "plant"}, {"type", type}}}}};
    const json graph = {{"nodes",
                         {{{"id", "plant"}, {"type", type}},
                          {{"id", "angle"}, {"type", "constant"}, {"params", {{"value", 189}}}},
                          {{"id", "drive"}, {"type", "gain"}, {"params", {{"k", 0.5}}}},
                          {{"id", "ga"}, {"type", "graph"}},
                          {{"id", "gs"}, {"type", "graph"}},
                          {{"id", "gh"}, {"type", "graph"}}}},
                        {"edges",
                         {{{"from", {"angle", "y"}}, {"to", {"plant", "angle"}}},
                          {{"from", {"plant", "A0"}}, {"to", {"drive", "u"}}},
                          {{"from", {"drive", "y"}}, {"to", {"plant", "D9"}}},
                          {{"from", {"plant", "A0"}}, {"to", {"ga", "in"}}},
                          {{"from", {"plant", "seen_d9"}}, {"to", {"gs", "in"}}},
                          {{"from", {"plant", "held_d9"}}, {"to", {"gh", "in"}}}}}};
    const auto status =
        core::run("r", graph, station, spec,
                  [&](const json& m) {
                    if (m["type"] == "log" && m.value("level", "") == "error") errors += m.value("text", "") + "\n";
                    if (m["type"] == "signal")
                      series[m["node"].get<std::string>()].emplace_back(m["t"].get<double>(), m["v"].get<double>());
                  },
                  nullptr, {}, {{"solver", "rk4"}, {"dt", 0.01}});
    INFO(errors);
    REQUIRE(status == "done");
    REQUIRE(series["ga"].size() >= 2);
    CHECK(series["ga"].front().first == 0.0);
    CHECK(series["ga"].front().second == 189.0);
    CHECK(series["gs"].front().second == 0.0);
    CHECK(series["gh"].front().second == 0.0);
    CHECK(series["ga"][1].second == 189.0);
    CHECK(series["gs"][1].second == 0.0);
    CHECK(series["gh"][1].second == 94.5);
  }
}
