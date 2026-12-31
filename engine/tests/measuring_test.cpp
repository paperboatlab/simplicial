// The plant a PID drives, measured during a run (tune.measure): the fit against plants that are known, and in runs of whole
// flows the swing, the plant that comes from it, what its gains do with the true one, and how it ends early.

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <numbers>
#include <optional>
#include <random>
#include <set>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "flow_run.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/toolkit/plant_test.hpp"
#include "received.hpp"

namespace tk = paperboat::toolkit;
namespace core = paperboat::core;
using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using flow_run::json;
using flow_run::node;
using flow_run::wire;

namespace {

using Wires = std::vector<std::pair<std::string, std::string>>;
using State = std::vector<double>;

// ---- a plant alone ----

struct Known {
  std::function<State(const State&, double)> f;
  std::function<double(const State&)> y;
  double delay, dt;
  State x;
  tk::SwingTest::Settings swing;
};

// The swing of `p`, and what is fitted to it; `noise`: its deviation on what is measured.
tk::PlantFit fit_of(const Known& p, double noise = 0.0) {
  tk::SwingTest test(p.swing);
  std::mt19937 random(7);
  std::normal_distribution<double> gauss;
  State x = p.x;
  std::vector<double> late(static_cast<std::size_t>(std::lround(p.delay / p.dt)) + 1, p.y(x));
  double u = p.swing.held;
  for (std::size_t k = 0; test.state() == tk::SwingTest::State::Running; ++k) {
    REQUIRE(k < 200'000);
    late[k % late.size()] = p.y(x);
    const double next =
        test.step(static_cast<double>(k) * p.dt, late[(k + 1) % late.size()] + noise * gauss(random), u);
    const auto moved = [&](const State& d, double h) {
      State out = x;
      for (std::size_t i = 0; i < x.size(); ++i) out[i] += h * d[i];
      return out;
    };
    const State a = p.f(x, u), b = p.f(moved(a, p.dt / 2), u), c = p.f(moved(b, p.dt / 2), u),
                d = p.f(moved(c, p.dt), u);
    for (std::size_t i = 0; i < x.size(); ++i) x[i] += p.dt / 6 * (a[i] + 2 * b[i] + 2 * c[i] + d[i]);
    u = next;
  }
  REQUIRE(test.state() == tk::SwingTest::State::Done);
  CHECK(test.output() == p.swing.held);
  const auto fit = tk::fit_plant(test.record(), test.period());
  REQUIRE(fit);
  return *fit;
}

void check(const tk::PlantFit& got, const std::vector<double>& num, const std::vector<double>& den, double delay,
           double within) {
  INFO("fit " << got.fit << " % num " << json(got.plant.num) << " den " << json(got.plant.den) << " dead time "
              << got.plant.delay);
  REQUIRE(got.plant.num.size() == num.size());
  REQUIRE(got.plant.den.size() == den.size());
  for (std::size_t i = 0; i < num.size(); ++i) CHECK_THAT(got.plant.num[i], WithinRel(num[i], within));
  for (std::size_t i = 0; i < den.size(); ++i) CHECK_THAT(got.plant.den[i], WithinRel(den[i], within));
  CHECK_THAT(got.plant.delay, WithinAbs(delay, within * std::max(delay, 0.1)));
}

double first(const State& x) { return x[0]; }

// ---- a flow ----

json sum(const std::string& id, const std::string& signs) { return node(id, "sum", {{"signs", signs}}); }
json tf(const std::string& id, const std::string& num, const std::string& den) {
  return node(id, "transfer_fn", {{"num", num}, {"den", den}});
}
Wires operator+(Wires a, const Wires& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}
json operator+(json a, const json& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

// r → Sum → "pid" → `plant` → back; `r` is 0 until 1 s, then `to`.
json loop(const json& pid, const json& plant, const Wires& inside, const std::string& in, const std::string& out,
          double to = 1.0) {
  json edges = {wire("r.y", "e.a"), wire(out, "e.b"),  wire("e.y", "pid.e"),
                wire("pid.u", in),  wire(out, "y.in"), wire("pid.u", "u.in")};
  for (const auto& [a, b] : inside) edges.push_back(wire(a, b));
  return {{"nodes", json::array({node("r", "step", {{"at", 1.0}, {"value", to}}), sum("e", "+-"),
                                 node("pid", "pid", pid), node("y", "graph"), node("u", "graph")}) +
                        plant},
          {"edges", edges},
          {"flow", "signal"}};
}

const json kMotor = {sum("emf", "+-"), tf("winding", "1", "0.5 1"), node("k", "gain", {{"k", 0.01}}),
                     tf("shaft", "1", "0.01 0.1"), node("ke", "gain", {{"k", 0.01}})};
const Wires kMotorWires = {
    {"emf.y", "winding.u"}, {"winding.y", "k.u"}, {"k.y", "shaft.u"}, {"shaft.y", "ke.u"}, {"ke.y", "emf.b"}};

// A tank: 0.05 u flows in, 0.02 √level out, over an area of 2. So around a level of 1 it is 0.025/(s + 0.005).
json tank(const json& pid = {{"kp", 2.0}, {"ki", 0.05}, {"u_min", 0.0}, {"u_max", 1.0}}) {
  return loop(pid,
              {node("in", "gain", {{"k", 0.025}}), node("half", "constant", {{"value", 0.5}}),
               node("root", "arithmetic", {{"op", "^"}}), node("out", "gain", {{"k", 0.01}}), sum("flows", "+-"),
               node("tank", "integrator", {{"initial", 0.2}})},
              {{"tank.y", "root.a"},
               {"half.y", "root.b"},
               {"root.y", "out.u"},
               {"in.y", "flows.a"},
               {"out.y", "flows.b"},
               {"flows.y", "tank.u"}},
              "in.u", "tank.y");
}

const tk::Catalog& catalog(const tk::Registry& registry = tk::builtins()) {
  static const tk::Catalog out = tk::load_descriptor(
      "domain = \"t\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"discrete\", \"board\"]\n", registry);
  return out;
}
const core::Station& station() {
  static const core::Station out{
      .engine = "test", .catalog = &catalog(), .run = {.dt = 0.01, .duration = 10, .real_time = false}};
  return out;
}

// What the UI sends, by the clock step it reaches the run at.
using Sent = std::vector<std::pair<int, json>>;

flow_run::Result run(const json& graph, const json& settings, const Sent& sent, const core::Station& on = station()) {
  flow_run::Result out;
  int step = 0;
  std::stop_source stop;  // a run that doesn't end by itself is cancelled: a test fails then, and doesn't hang
  const auto given = [&]() -> std::optional<json> {
    const int now = step++;
    if (now > 100'000) stop.request_stop();
    for (const auto& [at, what] : sent)
      if (at == now) return json{{"measure", what}};
    return std::nullopt;
  };
  out.status = core::run(
      "r", graph, nullptr, on, [&](const json& m) { out.messages.push_back(m); }, nullptr, stop.get_token(), settings,
      nullptr, given);
  return out;
}

json measure(const json& more = json::object()) {
  json out = {{"id", "m1"}, {"pid", "pid"}};
  out.update(more);
  return out;
}
const json kAlone = {{"alone", true}};

std::vector<json> of_type(const flow_run::Result& r, const std::string& type) {
  std::vector<json> out;
  std::ranges::copy_if(r.messages, std::back_inserter(out), [&](const json& m) { return m["type"] == type; });
  return out;
}
json measured(const flow_run::Result& r) {
  const auto all = of_type(r, "tune.measured");
  INFO(r.said("error"));
  REQUIRE(all.size() == 1);
  return all.front();
}

}  // namespace

TEST_CASE("the plant that is fitted to a swing is the one that swung") {
  using tk::SwingTest;
  const SwingTest::Settings tenth{.held = 5, .push = 1, .band = 1.25, .u_min = 0, .u_max = 10};
  check(fit_of({[](const State& x, double u) { return State{(u - x[0]) / 60}; }, first, 60, 0.1, {5}, tenth}),
        {1.0 / 60}, {1, 1.0 / 60}, 60, 0.01);
  check(fit_of({[](const State& x, double u) { return State{x[1], 2 * (u - 5) - 3 * x[1]}; },
                first,
                0,
                0.01,
                {0, 0},
                tenth}),
        {2}, {1, 3, 0}, 0, 0.01);
  check(fit_of({[](const State& x, double u) { return State{x[1], u - 0.2 * x[1] - x[0]}; },
                first,
                0,
                0.01,
                {5, 0},
                {.held = 5, .push = 1, .band = 4, .u_min = 0, .u_max = 10}}),
        {1}, {1, 0.2, 1}, 0, 0.01);
  // it falls first, then rises
  check(fit_of({[](const State& x, double u) { return State{x[1], u - 2 * x[1] - x[0]}; },
                [](const State& x) { return x[0] - 0.5 * x[1]; },
                0,
                0.01,
                {5, 0},
                tenth}),
        {-0.5, 1}, {1, 2, 1}, 0, 0.01);
  // it goes down when the PID goes up, whatever the PID's gains say
  for (const double sign : {-1.0, 1.0})
    check(fit_of({[](const State& x, double u) { return State{(-3 * u - x[0]) / 2}; },
                  first,
                  0.5,
                  0.01,
                  {-15},
                  {.held = 5, .push = 1, .band = 3.75, .sign = sign, .u_min = 0, .u_max = 10}}),
          {-1.5}, {1, 0.5}, 0.5, 0.02);
  // five lags are three and a dead time
  const auto lags = fit_of({[](const State& x, double u) {
                              State d(5);
                              for (std::size_t i = 0; i < 5; ++i) d[i] = (i ? x[i - 1] : u) - x[i];
                              return d;
                            },
                            [](const State& x) { return x[4]; },
                            0,
                            0.01,
                            {5, 5, 5, 5, 5},
                            tenth});
  CHECK(lags.fit > 99);
  CHECK_THAT(lags.plant.num.back() / lags.plant.den.back(), WithinRel(1.0, 0.05));
}

TEST_CASE("a record with nothing to fit, or with numbers that aren't, gives no plant") {
  tk::PlantRecord swing;
  for (int k = 0; k < 400; ++k) {
    swing.t.push_back(0.01 * k), swing.y.push_back(std::sin(0.0628 * k));
    if (k % 50 == 0) swing.u.emplace_back(0.01 * k, k % 100 == 0 ? 1.0 : -1.0);
  }
  REQUIRE(tk::fit_plant(swing, 1.0));
  const auto with = [&](const std::function<double(double, std::size_t)>& y) {
    auto out = swing;
    for (std::size_t k = 0; k < out.y.size(); ++k) out.y[k] = y(out.y[k], k);
    return tk::fit_plant(out, 1.0);
  };
  for (const double level : {0.0, 0.1, 0.3, 1.0 / 3.0, -7.77e8, 1e300})
    CHECK_FALSE(with([&](double, std::size_t) { return level; }));
  const double inf = std::numeric_limits<double>::infinity(), nan = std::numeric_limits<double>::quiet_NaN();
  for (const double odd : {inf, -inf, nan}) {
    CHECK_FALSE(with([&](double v, std::size_t k) { return k == 200 ? odd : v; }));
    CHECK_FALSE(with([&](double, std::size_t) { return odd; }));
    auto pushed = swing;
    pushed.u.back().second = odd;
    CHECK_FALSE(tk::fit_plant(pushed, 1.0));
  }
  CHECK_FALSE(with([](double v, std::size_t) { return 1e300 * v; }));  // its square isn't finite
}

TEST_CASE("noise on what is measured leaves the swing and the plant as they are") {
  const auto quiet = fit_of({[](const State& x, double u) { return State{(u - x[0]) / 60}; },
                             first,
                             30,
                             0.1,
                             {50},
                             {.held = 50, .push = 10, .band = 12.5, .u_min = 0, .u_max = 100}},
                            0.25);
  CHECK(quiet.fit < 98.5);  // the noise is no part of the model
  check(quiet, {1.0 / 60}, {1, 1.0 / 60}, 30, 0.05);
  const auto motor = fit_of({[](const State& x, double u) { return State{x[1], 400 * u - 12 * x[1] - 20 * x[0]}; },
                             first,
                             0,
                             0.002,
                             {100, 0},
                             {.held = 5, .push = 4.8, .band = 25, .u_min = -24, .u_max = 24}},
                            0.25);
  check(motor, {400}, {1, 12, 20}, 0, 0.1);
}

TEST_CASE("a push that the limits leave no room for is refused; near one of them it is smaller on that side") {
  using tk::SwingTest;
  CHECK_THROWS_AS(SwingTest({.held = 10, .push = 1, .band = 1, .u_min = 0, .u_max = 10}), std::invalid_argument);
  CHECK_THROWS_AS(SwingTest({.held = 0.1, .push = 1, .band = 1, .u_min = 0, .u_max = 10}), std::invalid_argument);
  check(fit_of({[](const State& x, double u) { return State{(u - x[0]) / 60}; },
                first,
                20,
                0.1,
                {9.5},
                {.held = 9.5, .push = 1, .band = 2.5, .u_min = 0, .u_max = 10}}),
        {1.0 / 60}, {1, 1.0 / 60}, 20, 0.01);
}

// The PIDs of five control flows: what each drives is known, the tank's around the level it is measured at.
TEST_CASE("a PID measures the plant it drives, and its new gains do with the true one what they promise") {
  struct Example {
    std::string name;
    json graph, settings;
    std::vector<double> num, den;
    double delay = 0;
  };
  const json heater = {tf("heater", "1", "60 1"), node("pipe", "transport_delay", {{"delay", 60.0}})};
  const json calm = {{"kp", 0.6}, {"ki", 0.008}, {"u_min", 0.0}, {"u_max", 100.0}};
  json position = loop({{"kp", 17.0}, {"ki", 9.4}, {"kd", 7.6}, {"n", 15.0}, {"u_min", -24.0}, {"u_max", 24.0}},
                       kMotor + json::array({node("angle", "integrator")}), kMotorWires, "emf.a", "angle.y");
  position["edges"].push_back(wire("shaft.y", "angle.u"));
  // the speed's loop inside the position's, whose own set point is what a gain makes of the angle's error
  json cascade = loop(
      {{"kp", 32.0}, {"ki", 66.0}, {"u_min", -24.0}, {"u_max", 24.0}},
      kMotor + json::array({node("angle", "integrator"), sum("error", "+-"), node("outer", "gain", {{"k", 2.0}})}),
      kMotorWires + Wires{{"shaft.y", "angle.u"}, {"angle.y", "error.b"}, {"error.y", "outer.u"}}, "emf.a", "shaft.y");
  cascade["edges"][0] = wire("outer.y", "e.a"), cascade["edges"].push_back(wire("r.y", "error.a"));
  // a Smith predictor: what the PID sees is the heater without its pipe
  json smith = loop(
      {{"kp", 2.0}, {"ki", 0.03333}, {"u_min", 0.0}, {"u_max", 100.0}},
      heater + json{tf("model", "1", "60 1"), node("late", "transport_delay", {{"delay", 60.0}}), sum("ahead", "+-")},
      {{"heater.y", "pipe.u"},
       {"pid.u", "model.u"},
       {"model.y", "late.u"},
       {"model.y", "ahead.a"},
       {"late.y", "ahead.b"},
       {"ahead.y", "e.c"}},
      "heater.u", "pipe.y", 50);
  smith["nodes"][1] = sum("e", "+--");
  const std::vector<Example> examples = {
      {"motor speed",
       loop({{"kp", 32.0}, {"ki", 66.0}}, kMotor, kMotorWires, "emf.a", "shaft.y"),
       {{"duration", 6}},
       {2},
       {1, 12, 20.02}},
      {"motor position", position, {{"duration", 14}}, {2}, {1, 12, 20.02, 0}},
      {"cascade", cascade, {{"duration", 14}}, {2}, {1, 12, 20.02}},
      {"tank", tank(), {{"duration", 400}, {"dt", 0.05}}, {0.025}, {1, 0.005}},
      {"heater",
       loop(calm, heater, {{"heater.y", "pipe.u"}}, "heater.u", "pipe.y", 50),
       {{"duration", 1800}, {"dt", 0.1}},
       {1.0 / 60},
       {1, 1.0 / 60},
       60},
      {"Smith predictor", smith, {{"duration", 1800}, {"dt", 0.1}}, {1.0 / 60}, {1, 1.0 / 60}},
  };
  for (const auto& x : examples) {
    INFO(x.name);
    const auto r = run(x.graph, x.settings, {{0, measure(kAlone)}});
    CHECK(r.status == "done");
    const json got = measured(r);
    INFO(got.dump());
    REQUIRE(got.contains("plant"));
    CHECK(got["fit"].get<double>() > 98);
    CHECK(got["swing"].get<double>() < got["band"].get<double>());
    CHECK(got["plant"]["around"] == got["around"]);
    CHECK(got["plant"]["held"] == got["held"]);
    json request = {{"type", "tune.request"}, {"id", "t"}, {"pid", "pid"}, {"graph", x.graph}, {"plant", got["plant"]}};
    const json tuned = core::tune(request, station(), nullptr, nullptr);
    INFO(tuned.dump().substr(0, 600));
    REQUIRE(tuned.contains("new"));
    CHECK(tuned["measured"] == got["measured"]);
    // the same gains on the plant as it is
    request["plant"] = {{"num", x.num}, {"den", x.den}, {"delay", x.delay}};
    for (auto& n : request["graph"]["nodes"])
      if (n["id"] == "pid") n["params"].update(tuned["new"]["gains"]);
    const json real = core::tune(request, station(), nullptr, nullptr)["now"];
    CHECK(real["stable"] == true);
    CHECK_THAT(real["phase_margin"].get<double>(), WithinAbs(60, 3));
    CHECK_THAT(real["crossover"].get<double>(), WithinRel(tuned["new"]["crossover"].get<double>(), 0.03));
  }
}

TEST_CASE("a measured plant's answers start where it stood, its PID's limits as far away as they were there") {
  const json heater = json::array({tf("heater", "1", "60 1")});
  const auto asked = [&](double u_min, double u_max, double jump, json stood) {
    json plant = {{"num", {1.0 / 60}}, {"den", {1, 1.0 / 60}}, {"delay", 0.0}};
    plant.update(stood);
    return core::tune({{"type", "tune.request"},
                       {"id", "t"},
                       {"pid", "pid"},
                       {"graph", loop({{"kp", 9.0}, {"ki", 0.5}, {"u_min", u_min}, {"u_max", u_max}}, heater, {},
                                      "heater.u", "heater.y", jump)},
                       {"plant", plant}},
                      station(), nullptr, nullptr);
  };
  // it stands where the flow's jump of 50 brought it: about a quarter of that again, not 50 more
  const json there = asked(0, 100, 50, {{"around", 50.0}, {"held", 60.0}}), rest = asked(-60, 40, 10, json::object());
  CHECK(there["step"] == 10);
  CHECK(there["now"]["gains"] == rest["now"]["gains"]);
  CHECK(there["now"]["rise_time"] == rest["now"]["rise_time"]);
  CHECK(there["step"] == rest["step"]);
  const auto y = there["now"]["y"].get<std::vector<double>>(), u = there["now"]["u"].get<std::vector<double>>();
  const auto y0 = rest["now"]["y"].get<std::vector<double>>(), u0 = rest["now"]["u"].get<std::vector<double>>();
  REQUIRE(y.size() == y0.size());
  for (std::size_t i = 0; i < y.size(); ++i) {
    CHECK_THAT(y[i], WithinAbs(y0[i] + 50, 1e-4));
    CHECK_THAT(u[i], WithinAbs(u0[i] + 60, 1e-4));
  }
  CHECK(y.front() == 50);
  CHECK_THAT(std::ranges::max(u), WithinAbs(100, 1e-4));  // it reaches the limit it has, not 60 more
}

TEST_CASE("the run goes on: its PID swings within its limits, then its gains go on as before") {
  const json settings = {{"duration", 1500}, {"dt", 0.05}};
  const auto plain = run(tank(), settings, {}), with = run(tank(), settings, {{4000, measure()}});  // from 200 s on
  REQUIRE(with.status == "done");
  const auto u = with.all("u"), y = with.all("y"), u0 = plain.all("u"), y0 = plain.all("y");
  REQUIRE(u.size() == u0.size());  // no longer and no shorter for it
  for (std::size_t k = 0; k <= 4000; ++k) REQUIRE(u[k] == u0[k]);
  const json got = measured(with);
  INFO(got.dump());
  CHECK(got.contains("plant"));
  const double held = got["held"], push = got["push"];
  CHECK_THAT(push, WithinAbs(0.1, 1e-12));  // a tenth of 0…1
  // it gives three values, and no other, while it swings
  const auto news = of_type(with, "tune.measuring");
  REQUIRE_FALSE(news.empty());
  CHECK(news.back()["done"] == 4);
  double last = 0;
  for (const auto& m : news)
    for (std::size_t i = 0; i < m["t"].size(); ++i) {
      const double t = m["t"][i], v = m["u"][i];
      CHECK((t == 200.0 || t > last));
      last = t;
      CHECK(std::min({std::abs(v - held), std::abs(v - held - push), std::abs(v - held + push)}) < 1e-9);
    }
  CHECK(last < 1200);
  // and the level is back where it was
  CHECK_THAT(y.back().get<double>(), WithinAbs(y0.back().get<double>(), 2e-3));
  CHECK_THAT(u.back().get<double>(), WithinAbs(u0.back().get<double>(), 2e-3));
}

TEST_CASE("a measuring ends early at its band, at Stop and with the run, and says so") {
  const json settings = {{"duration", 300}, {"dt", 0.05}};
  const auto goes_on = [](const flow_run::Result& r) {  // the PID by itself again: it gives more than three values
    const auto u = r.all("u");
    std::set<double> last;
    for (std::size_t k = u.size() - 100; k < u.size(); ++k) last.insert(u[k].get<double>());
    return last.size() > 50;
  };
  const auto left = run(tank(), settings, {{4000, measure({{"band", 0.002}, {"strength", 5.0}})}});
  CHECK(left.status == "done");
  CHECK_THAT(measured(left).value("error", ""), ContainsSubstring("went more than 0.002 from where it stood"));
  CHECK_FALSE(measured(left).contains("plant"));
  CHECK(goes_on(left));

  const auto stopped = run(tank(), settings, {{4000, measure()}, {4500, nullptr}});
  CHECK(measured(stopped)["error"] == "Stopped");
  CHECK(goes_on(stopped));

  const auto ended = run(tank(), settings, {{4000, measure()}});
  CHECK(ended.status == "done");
  CHECK_THAT(measured(ended).value("error", ""), ContainsSubstring("The run ended"));
  const auto& all = ended.messages;
  CHECK(all.back()["type"] == "run.finished");

  // a second one takes the place of the first
  json second = measure();
  second["id"] = "m2";
  const auto two = of_type(run(tank(), settings, {{4000, measure()}, {4100, second}}), "tune.measured");
  REQUIRE(two.size() == 2);
  CHECK(two[0]["id"] == "m1");
  CHECK(two[0]["error"] == "Stopped");
  CHECK(two[1]["id"] == "m2");
}

TEST_CASE("a PID that can't be measured says why, and the run is as it was") {
  const auto says = [](const json& graph, const std::string& text, const json& ask = measure(), int at = 5) {
    const auto r = run(graph, {{"duration", 2}, {"dt", 0.05}}, {{at, ask}});
    CHECK(r.status == "done");
    INFO(measured(r).dump());
    CHECK_THAT(measured(r).value("error", ""), ContainsSubstring(text));
  };
  // on its way up the valve is open as far as it goes
  says(tank(), "is at its limit, so it has no room to swing", measure(), 30);
  says(tank(), "There is no PID \"nobody\" in the flow that runs", {{"id", "m1"}, {"pid", "nobody"}});
  json unwired = tank();
  unwired["edges"].erase(2);
  says(unwired, "Nothing is wired into the error e");
  json off = tank();
  off["nodes"][2]["commented"] = true;
  says(off, "is commented out");
}

TEST_CASE("a run that is for a measuring alone ends with it: refused, or stopped") {
  const json long_run = {{"duration", 1000}, {"dt", 0.05}};  // 20000 steps, were it to go on
  const auto soon = [](const flow_run::Result& r, std::size_t samples) {
    CHECK(r.status == "done");
    CHECK(r.all("u").size() < samples);
  };
  json off = tank();
  off["nodes"][2]["commented"] = true;
  const auto refused = run(off, long_run, {{0, measure(kAlone)}});
  CHECK_THAT(measured(refused).value("error", ""), ContainsSubstring("is commented out"));
  soon(refused, 10);

  const auto stopped = run(tank(), long_run, {{0, measure(kAlone)}, {100, nullptr}});
  CHECK(measured(stopped)["error"] == "Stopped");
  soon(stopped, 200);
}

TEST_CASE("in a Step flow a run that is for a measuring alone ends too") {
  static const tk::Catalog with_steps = tk::load_descriptor(
      "domain = \"t\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"board\", \"step\"]\n",
      tk::builtins());
  const core::Station on{
      .engine = "t", .catalog = &with_steps, .run = {.dt = 0.01, .duration = 10, .real_time = false}};
  json graph = tank();
  graph["flow"] = "step";
  graph["nodes"].push_back(node("listens", "when"));  // a hat that listens: the flow does not end by itself
  const auto r = run(graph, {{"duration", 100}, {"dt", 0.05}}, {{0, measure(kAlone)}}, on);
  CHECK_THAT(measured(r).value("error", ""), ContainsSubstring("This is a Step flow"));
  CHECK(r.status == "done");
  CHECK(r.all("u").size() < 10);
}

TEST_CASE("every form of the PID, and every solver, measures the same plant") {
  const json limits = {{"kp", 1.0}, {"ki", 0.5}, {"u_min", -5.0}, {"u_max", 5.0}};
  const auto plant = [](const json& pid, const json& settings) {
    const auto r = run(loop(pid, json::array({tf("plant", "2", "1 1")}), {}, "plant.u", "plant.y"), settings,
                       {{0, measure(kAlone)}});
    const json got = measured(r);
    INFO(settings.dump() << got.dump());
    REQUIRE(got.contains("plant"));
    CHECK_THAT(got["plant"]["num"][0].get<double>(), WithinRel(2.0, 0.02));
    REQUIRE(got["plant"]["den"].size() == 2);
    CHECK_THAT(got["plant"]["den"][1].get<double>(), WithinRel(1.0, 0.03));
    CHECK(got["plant"]["delay"] == 0.0);
  };
  for (const char* solver : {"rk4", "rk45", "cvode", "euler"})
    plant(limits, {{"duration", 20}, {"dt", 0.005}, {"solver", solver}});
  // with a derivative and no filter it is sampled
  json sampled = limits;
  sampled["kd"] = 0.05;
  plant(sampled, {{"duration", 20}, {"dt", 0.005}});
  // its gains by wire
  json wired = loop({{"external_gains", true}, {"ki", 0.5}, {"u_min", -5.0}, {"u_max", 5.0}},
                    {tf("plant", "2", "1 1"), node("k", "constant", {{"value", 1.0}})}, {{"k.y", "pid.kp"}}, "plant.u",
                    "plant.y");
  CHECK(measured(run(wired, {{"duration", 20}}, {{0, measure(kAlone)}})).contains("plant"));
}

namespace {

// A plant that is wired to nothing: a valve writes what a gauge reads, as over a station's hardware.
struct Hardware {
  double x = 0.0, u = 0.0, t = 0.0;
};
Hardware& hardware() {
  static Hardware out;
  return out;
}
struct Valve final : tk::Block {
  Valve() = default;
  explicit Valve(const tk::Values&) {}
  tk::Values step(const tk::Context& ctx, const tk::Values& in) override {
    auto& h = hardware();
    h.x += (h.u - h.x) / 2 * ctx.dt, h.u = tk::get_or(in, "u");
    return {};
  }
};
struct Gauge final : tk::Block {
  Gauge() = default;
  explicit Gauge(const tk::Values&) {}
  tk::Values step(const tk::Context&, const tk::Values&) override { return {{"y", hardware().x}}; }
};

}  // namespace

TEST_CASE(
    "a loop that closes over a station's hardware, not over wires, is measured, and tuned with what was measured") {
  hardware() = {};
  tk::Registry registry = tk::builtins();
  registry.add(tk::define_block<Valve>("t", {.type = "valve", .label = "Valve", .inputs = {{"u"}}}));
  registry.add(tk::define_block<Gauge>("t", {.type = "gauge", .label = "Gauge", .outputs = {{"y"}}}));
  const auto own = tk::load_descriptor(
      "domain = \"t\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"board\", \"t\"]\n", registry);
  const core::Station rig{.engine = "rig", .catalog = &own, .run = {.dt = 0.01, .duration = 10, .real_time = false}};
  const json graph = {
      {"nodes",
       {node("r", "constant", {{"value", 2.0}}), sum("e", "+-"),
        node("pid", "pid", {{"kp", 1.0}, {"ki", 1.0}, {"u_min", 0.0}, {"u_max", 10.0}}), node("valve", "valve"),
        node("gauge", "gauge")}},
      {"edges", {wire("r.y", "e.a"), wire("gauge.y", "e.b"), wire("e.y", "pid.e"), wire("pid.u", "valve.u")}},
      {"flow", "signal"}};
  json request = {{"type", "tune.request"}, {"id", "t"}, {"pid", "pid"}, {"graph", graph}};
  CHECK_THAT(core::tune(request, rig, nullptr, nullptr).value("error", ""),
             ContainsSubstring("doesn't come back to its error e"));
  const json got = measured(run(graph, {{"duration", 30}}, {{0, measure(kAlone)}}, rig));
  INFO(got.dump());
  REQUIRE(got.contains("plant"));
  CHECK(got["measured"] == json{"gauge", "y"});
  CHECK_THAT(got["around"].get<double>(), WithinAbs(2, 0.05));
  CHECK_THAT(got["plant"]["num"][0].get<double>(), WithinRel(0.5, 0.05));
  request["plant"] = got["plant"];
  const json tuned = core::tune(request, rig, nullptr, nullptr);
  INFO(tuned.dump().substr(0, 600));
  CHECK(tuned["new"]["stable"] == true);
  CHECK_THAT(tuned["step"].get<double>(), WithinAbs(0.45, 0.06));  // about a quarter of the 2 it stands at
  // a plant that isn't one is refused in words
  request["plant"] = {{"num", {0}}, {"den", {1, 1}}, {"delay", 0}};
  CHECK_THAT(core::tune(request, rig, nullptr, nullptr).value("error", ""),
             ContainsSubstring("a plant needs num and den"));
}

TEST_CASE("a session measures with a run of its own or during one, and always answers") {
  std::vector<json> sent;
  std::mutex mutex;
  std::condition_variable changed;
  core::Session session(station(), [&](const std::string& text) {
    std::lock_guard lock(mutex);
    receive(sent, text);
    changed.notify_all();
  });
  const auto answer = [&](const std::string& type) {
    std::unique_lock lock(mutex);
    const auto is = [&](const json& m) { return m.value("type", "") == type; };
    REQUIRE(changed.wait_for(lock, std::chrono::seconds(20), [&] { return std::ranges::any_of(sent, is); }));
    const auto at = std::ranges::find_if(sent, is);
    const json out = *at;
    sent.erase(sent.begin(), at + 1);
    return out;
  };
  json ask = measure();
  ask["type"] = "tune.measure";
  session.on_message(ask.dump());
  CHECK_THAT(answer("tune.measured")["error"].get<std::string>(), ContainsSubstring("Nothing runs"));

  json start = {{"type", "graph.run"},
                {"graph", tank()},
                {"settings", {{"duration", 400}, {"dt", 0.05}}},
                {"measure", measure()}};
  session.on_message(start.dump());
  CHECK(answer("tune.measuring")["id"] == "m1");
  CHECK(answer("tune.measured").contains("plant"));
  CHECK(answer("run.finished")["status"] == "done");

  // a run that Measure started ends by itself when it is refused, and when Stop comes before the run has taken the ask
  json unwired = tank();
  unwired["edges"].erase(2);
  start["graph"] = unwired;
  start["settings"] = {{"duration", 0}, {"dt", 0.05}};  // no end of its own
  session.on_message(start.dump());
  CHECK_THAT(answer("tune.measured")["error"].get<std::string>(), ContainsSubstring("Nothing is wired"));
  CHECK(answer("run.finished")["status"] == "done");
  start["graph"] = tank();
  session.on_message(start.dump());
  session.on_message(R"({"type": "tune.stop"})");
  CHECK(answer("run.finished")["status"] == "done");

  start.erase("measure");
  start["settings"] = {{"duration", 0}, {"dt", 0.05}};  // until it is stopped
  session.on_message(start.dump());
  answer("signal");
  session.on_message(ask.dump());
  session.on_message(R"({"type": "run.cancel"})");
  CHECK(answer("tune.measured").contains("error"));  // whether the run had taken it or not
  CHECK(answer("run.finished")["status"] == "cancelled");
}

TEST_CASE("a Stop counts when the page shows another flow by then") {
  static const core::Station paced = [] {
    core::Station out = station();
    out.run.real_time = true;
    return out;
  }();
  std::vector<json> sent;
  std::mutex mutex;
  std::condition_variable changed;
  core::Session session(paced, [&](const std::string& text) {
    std::lock_guard lock(mutex);
    receive(sent, text);
    changed.notify_all();
  });
  // as slow as the clock, with ten minutes to go before it swings
  const json start = {{"type", "graph.run"},
                      {"graph", tank()},
                      {"settings", {{"duration", 600}, {"dt", 0.05}, {"speed", 1}}},
                      {"measure", measure()}};
  session.on_message(start.dump());
  // a window that goes with its flow says Stop after the page has said which flow it shows now
  session.on_message(R"({"type": "flow.watch", "flow": "other.psf"})");
  session.on_message(R"({"type": "tune.stop"})");
  std::unique_lock lock(mutex);
  CHECK(changed.wait_for(lock, std::chrono::seconds(20), [&] {
    return std::ranges::any_of(
        sent, [](const json& m) { return m.value("type", "") == "run.finished" && m.value("status", "") == "done"; });
  }));
}

TEST_CASE("a run that is asked to measure and doesn't start says why to whoever waits") {
  static const core::Station paced = [] {
    core::Station out = station();
    out.run.real_time = true;
    return out;
  }();
  // a connection of the station's: what it asks, and the answer to it
  struct Window {
    std::vector<json> sent;
    std::mutex mutex;
    std::condition_variable changed;
    core::Session session;
    Window(const core::Station& on, core::SharedRuns::Member member = {})
        : session(
              on,
              [this](const std::string& text) {
                std::lock_guard lock(mutex);
                receive(sent, text);
                changed.notify_all();
              },
              {}, {}, std::move(member)) {}
    void say(const json& message) { session.on_message(message.dump()); }
    std::string why() {
      std::unique_lock lock(mutex);
      const auto is = [](const json& m) { return m.value("type", "") == "tune.measured" && m.value("id", "") == "m1"; };
      if (!changed.wait_for(lock, std::chrono::seconds(5), [&] { return std::ranges::any_of(sent, is); }))
        return "no answer";
      return std::ranges::find_if(sent, is)->value("error", "");
    }
  };
  const json endless = {{"type", "graph.run"}, {"graph", tank()}, {"settings", {{"duration", 0}, {"dt", 0.05}}}};
  json asks = endless;
  asks["measure"] = measure();

  SECTION("the station is missing toolkits") {
    static const tk::Catalog lacking = [] {
      tk::Catalog out = catalog();
      out.missing_imports = {"elsewhere"};
      return out;
    }();
    core::Station on = station();
    on.catalog = &lacking;
    Window window(on);
    window.say(asks);
    CHECK_THAT(window.why(), ContainsSubstring("elsewhere"));
  }
  SECTION("somebody else runs the flow") {
    core::SharedRuns runs;
    Window theirs(paced, {.runs = &runs, .connection = "a", .person = {}});
    Window mine(paced, {.runs = &runs, .connection = "b", .person = {}});
    for (Window* window : {&theirs, &mine}) window->say({{"type", "flow.watch"}, {"flow", "one.psf"}});
    json run = endless;
    run["flow_file"] = "one.psf";
    theirs.say(run);
    asks["flow_file"] = "one.psf";
    mine.say(asks);
    CHECK_THAT(mine.why(), ContainsSubstring("Somebody else is running this flow"));
  }
  SECTION("a shared station has this connection's run already") {
    ::setenv("PAPERBOAT_STATION_TOKEN", "test", 1);
    {
      Window window(paced);
      window.say(endless);
      window.say(asks);
      CHECK_THAT(window.why(), ContainsSubstring("A run is in progress"));
    }
    ::unsetenv("PAPERBOAT_STATION_TOKEN");
  }
  SECTION("the message isn't what it says") {
    Window window(station());
    asks["flow_file"] = 5;
    window.say(asks);
    CHECK_THAT(window.why(), ContainsSubstring("type"));
  }
}
