// A PID's tuning (tune.request): its gains against ControlSystemsBase.jl 1.25.7 (loopshapingPI, loopshapingPD, evalfr,
// margin, stepinfo) and MATLAB's page for pidtune, the loop it finds in a flow, and its answer against a run of that flow.

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "flow_run.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/toolkit/pid_tuning.hpp"
#include "received.hpp"

namespace tk = paperboat::toolkit;
namespace core = paperboat::core;
using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::MessageMatches;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using flow_run::json;
using flow_run::node;
using flow_run::wire;
using tk::PidKind;

namespace {

using Plant = tk::LoopPlant;
using Wires = std::vector<std::pair<std::string, std::string>>;

const Plant kMotorSpeed{{2}, {1, 12, 20.02}}, kMotorPosition{{2}, {1, 12, 20.02, 0}}, kThreeLags{{1}, {1, 3, 3, 1}};
const Plant kOneLag{{0.4}, {1, 0.2}}, kLateLag{{0.1}, {1, 0.1}, 2.0};

tk::PidLoop tuned(const Plant& plant, PidKind kind, std::optional<double> w = {}, double phase_margin = 60,
                  double n = 0) {
  const auto out = tk::tune_pid(plant, tk::PidGains{.kp = 1}, {.n = n},
                                {.kind = kind, .crossover = w, .phase_margin = phase_margin, .step = 1.0});
  INFO(out.why);
  REQUIRE(out.tuned);
  return *out.tuned;
}

bool stable(const Plant& plant, double kp) {
  return tk::tune_pid(plant, tk::PidGains{.kp = kp}, {}, {.crossover = 1.0}).now->numbers.stable;
}

const tk::Catalog& catalog() {
  static const tk::Catalog out = tk::load_descriptor(
      "domain = \"t\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"discrete\", \"board\"]\n",
      tk::builtins());
  return out;
}
const core::Station& station() {
  static const core::Station out{.engine = "test", .catalog = &catalog()};
  return out;
}

json flow(json nodes, const Wires& wires) {
  json edges = json::array();
  for (const auto& [from, to] : wires) edges.push_back(wire(from, to));
  return {{"nodes", std::move(nodes)}, {"edges", std::move(edges)}, {"flow", "signal"}};
}

json ask(const json& graph, const std::string& pid, const json& more = json::object()) {
  json request = {{"type", "tune.request"}, {"id", "r1"}, {"pid", pid}, {"graph", graph}};
  request.update(more);
  return core::tune(request, station(), nullptr, nullptr);
}

void check_plant(const json& answer, const std::vector<double>& num, const std::vector<double>& den, double delay = 0) {
  INFO(answer.dump());
  REQUIRE(answer.contains("plant"));
  const auto is = [&](const json& got, const std::vector<double>& want) {
    REQUIRE(got.size() == want.size());
    for (std::size_t i = 0; i < want.size(); ++i) CHECK_THAT(got[i].get<double>(), WithinAbs(want[i], 1e-9));
  };
  is(answer["plant"]["num"], num), is(answer["plant"]["den"], den);
  CHECK(answer["plant"]["delay"] == delay);
}

json nothing() { return json::object(); }
json sum(const std::string& id, const std::string& signs) { return node(id, "sum", {{"signs", signs}}); }
json tf(const std::string& id, const std::string& num, const std::string& den) {
  return node(id, "transfer_fn", {{"num", num}, {"den", den}});
}

// A DC motor: its voltage goes to `emf.a`, its speed comes from `shaft.y`; the back EMF is a loop of its own.
const json kMotor = {sum("emf", "+-"), tf("winding", "1", "0.5 1"), node("k", "gain", {{"k", 0.01}}),
                     tf("shaft", "1", "0.01 0.1"), node("ke", "gain", {{"k", 0.01}})};
const Wires kMotorWires = {
    {"emf.y", "winding.u"}, {"winding.y", "k.u"}, {"k.y", "shaft.u"}, {"shaft.y", "ke.u"}, {"ke.y", "emf.b"}};

json operator+(json a, const json& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}
Wires operator+(Wires a, const Wires& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

// r → Sum → PID → `plant` (from its input to its output) → back to the Sum
json loop(const json& plant, const Wires& inside, const std::string& in, const std::string& out,
          const json& pid = {{"kp", 1.0}}) {
  return flow(json::array({node("r", "constant", {{"value", 1.0}}), sum("e", "+-"), node("pid", "pid", pid)}) + plant,
              Wires{{"r.y", "e.a"}, {out, "e.b"}, {"e.y", "pid.e"}, {"pid.u", in}} + inside);
}

}  // namespace

TEST_CASE("a PID's gains are ControlSystemsBase's") {
  struct Row {
    Plant plant;
    PidKind kind;
    double w, kp, ki, kd;
  };
  const Row rows[] = {
      {kThreeLags, PidKind::PI, 0.5205, 1.1365573, 0.45408261, 0},  // MATLAB's page: 1.14 and 0.454
      {kMotorSpeed, PidKind::PI, 5.66, 32.414123, 66.658344, 0},
      {{{0.01}, {1, 1.01, 0.01}}, PidKind::PI, 0.2234, 21.535856, 1.7482399, 0},
      {kLateLag, PidKind::PI, 0.25, 2.4757073, 0.26467826, 0},
      {kMotorPosition, PidKind::PID, 1.5, 18.29195357, 10.45702978, 7.999297423},
      {kThreeLags, PidKind::PID, 1.0, 2.732050808, 1.048188159, 1.780238966},
      {kOneLag, PidKind::PID, 0.6, 1.049038106, 0.8292454596, 0.3317717735},
      {{{-0.5}, {1, 1.25, 0.25}}, PidKind::PID, 1.4, -4.741088913, -2.577189314, -2.180468851},
      {kLateLag, PidKind::PID, 0.35, 3.621173416, 0.7018076259, 4.671115141},
      {kMotorPosition, PidKind::PD, 2.0, 25.873727, 0, 6.3873048},
  };
  for (const Row& row : rows) {
    const auto got = tuned(row.plant, row.kind, row.w);
    INFO("crossover " << row.w);
    CHECK_THAT(got.gains.kp, WithinRel(row.kp, 1e-7));
    CHECK_THAT(got.gains.ki, WithinRel(row.ki, 1e-7));
    CHECK_THAT(got.gains.kd, WithinRel(row.kd, 1e-7));
  }
}

TEST_CASE(
    "a tuned loop crosses 1 where it was asked to, with the phase margin asked for, its derivative filtered or not") {
  for (const PidKind kind : {PidKind::PI, PidKind::PID, PidKind::PD})
    for (const double n : {0.0, 5.0, 100.0})
      for (const double margin : {45.0, 60.0, 70.0}) {
        // a PI only takes phase away and a PD only adds it: before and past the plant's own margin
        const double w = kind == PidKind::PI ? 0.5 : kind == PidKind::PD ? 1.4 : 0.8;
        const auto got = tuned(kThreeLags, kind, w, margin, n);
        INFO(static_cast<int>(kind) << " n " << n << " margin " << margin);
        CHECK_THAT(got.numbers.crossover, WithinRel(w, 1e-9));
        CHECK_THAT(got.numbers.phase_margin, WithinAbs(margin, 1e-7));
        if (kind == PidKind::PID)
          CHECK_THAT(got.gains.kp * got.gains.kp, WithinRel(4 * got.gains.ki * got.gains.kd, 1e-12));  // Ti = 4 Td
      }
}

TEST_CASE("a tuned loop's margins and the numbers of its answer") {
  // ControlSystemsBase's margin, and its step() read every 0.2 ms
  const auto pi = tuned(kThreeLags, PidKind::PI, 0.5205).numbers;
  CHECK_THAT(pi.phase_margin, WithinAbs(60, 1e-6));
  CHECK_THAT(pi.crossover, WithinRel(0.5205, 1e-9));
  CHECK_THAT(pi.gain_margin, WithinAbs(12.877, 0.01));
  struct Row {
    Plant plant;
    PidKind kind;
    double w, n, kp, ki, kd, rise_time, overshoot, settling_time, drop;
  };
  const Row rows[] = {
      {kThreeLags, PidKind::PI, 0.5205, 0, 1.136557345, 0.4540826135, 0, 3.345190, 8.24206, 10.7270, 0.4863278},
      {kMotorPosition, PidKind::PID, 1.5, 100, 18.11327582, 10.32638573, 7.943020179, 0.897567, 23.53387, 6.6156,
       0.0427699},
      {kOneLag, PidKind::PID, 0.6, 12, 1.03926797, 0.8270492495, 0.3264853678, 2.543889, 18.26203, 13.7724, 0.3548560},
  };
  for (const Row& row : rows) {
    // the load is half of what holds the jump, the reference's 1
    const auto out = tk::tune_pid(row.plant, {}, {.n = row.n}, {.kind = row.kind, .crossover = row.w, .step = 1.0});
    REQUIRE(out.tuned);
    const auto& [gains, numbers, y, u] = *out.tuned;
    INFO("crossover " << row.w);
    CHECK_THAT(gains.kp, WithinRel(row.kp, 1e-7));
    CHECK_THAT(gains.ki, WithinAbs(row.ki, 1e-7));
    CHECK_THAT(gains.kd, WithinAbs(row.kd, 1e-7));
    CHECK_THAT(numbers.rise_time, WithinRel(row.rise_time, 1e-4));
    CHECK_THAT(numbers.overshoot, WithinAbs(row.overshoot, 1e-3));
    CHECK_THAT(numbers.settling_time, WithinAbs(row.settling_time, 0.03));
    CHECK_THAT(numbers.drop / std::abs(out.load), WithinRel(row.drop, 0.06));  // not quite at rest when it comes
  }
  // a loop whose phase never gets to −180° has no gain margin
  CHECK(std::isinf(tuned(kMotorSpeed, PidKind::PI).numbers.gain_margin));
}

TEST_CASE("with no crossover asked for, a loop's speed comes from its plant's phase") {
  const auto speed = [](const Plant& plant, PidKind kind) { return tuned(plant, kind).numbers.crossover; };
  // one lag: three times its corner, 0.2 rad/s
  CHECK_THAT(speed(kOneLag, PidKind::PI), WithinRel(0.6, 1e-6));
  // three lags, −100°: each −33.3°
  CHECK_THAT(speed(kThreeLags, PidKind::PI), WithinRel(std::tan(std::numbers::pi * 100 / 540), 1e-6));
  // a PID at −135°, each −45°; on one lag as a PI
  CHECK_THAT(speed(kThreeLags, PidKind::PID), WithinRel(1.0, 1e-6));
  CHECK_THAT(speed(kOneLag, PidKind::PID), WithinRel(0.6, 1e-6));
  // a plant with much dead time, or that starts the wrong way: lower, until the loop has its 6 dB
  for (const PidKind kind : {PidKind::PI, PidKind::PID})
    for (const Plant& plant : {Plant{{1}, {1, 1}, 5.0}, Plant{{-1, 1}, {1, 2, 1}}}) {
      const auto slow = tuned(plant, kind).numbers;
      CHECK(slow.gain_margin >= 6.0);
      CHECK(slow.gain_margin < 7.0);
    }
  // past a light resonance, (s + 1)(s²/100 + 0.006 s + 1), the loop would cross 1 again, with less margin: lower, until it
  // does not
  for (const PidKind kind : {PidKind::PI, PidKind::PID}) {
    const auto calm = tuned({{100}, {1, 1.6, 100.6, 100}, 0.2}, kind).numbers;
    CHECK_THAT(calm.phase_margin, WithinAbs(60, 1e-6));
    CHECK(calm.gain_margin >= 6.0);
  }
  // a plant that answers the wrong way round gets negative gains
  const auto back = tuned({{-0.5}, {1, 1.25, 0.25}}, PidKind::PI).gains;
  CHECK(back.kp < 0);
  CHECK(back.ki < 0);
  // an integrator has no speed of its own: the loop keeps the one it has, 3 rad/s with kp = 1
  CHECK_THAT(speed({{3}, {1, 0}}, PidKind::PI), WithinRel(3.0, 1e-6));
}

TEST_CASE("a PID that gets no gains says why, and the loop as it is comes all the same") {
  const auto why = [](const Plant& plant, const tk::PidAsk& given) {
    const auto out = tk::tune_pid(plant, tk::PidGains{.kp = 0.1}, {}, given);
    CHECK_FALSE(out.tuned);
    CHECK(out.now->y.size() > 1);
    return out.why;
  };
  // a resonance no PI with 60° keeps below 1
  CHECK_THAT(why({{1}, {1, 1.02, 1.02, 1}, 0.2}, {}), ContainsSubstring("No PI was found"));
  CHECK_THAT(why({{1, 2}, {1, 1}}, {.kind = PidKind::PID}), ContainsSubstring("needs a filter on its derivative"));
  CHECK_THROWS_MATCHES(tk::tune_pid(kOneLag, {}, {}, {.phase_margin = 180}), std::invalid_argument,
                       MessageMatches(ContainsSubstring("phase margin")));
  CHECK_THROWS_MATCHES(tk::tune_pid({{0}, {1, 1}}, {}, {}, {}), std::invalid_argument,
                       MessageMatches(ContainsSubstring("no effect")));
  // asked to be faster than its dead time lets it be: the gains come, and that the loop is not stable
  const auto fast = tuned({{1}, {1, 1}, 5.0}, PidKind::PI, 3.0);
  CHECK_FALSE(fast.numbers.stable);
  CHECK(std::isinf(fast.numbers.settling_time));
}

TEST_CASE("the gains for the speed and the damping a loop has are the gains it has") {
  const auto same = [](const Plant& plant, PidKind kind, const tk::PidGains& now, const tk::PidSettings& pid) {
    const auto first = tk::tune_pid(plant, now, pid, {.kind = kind});
    REQUIRE(first.now->numbers.stable);
    const auto again = tk::tune_pid(
        plant, now, pid,
        {.kind = kind, .crossover = first.now->numbers.crossover, .phase_margin = first.now->numbers.phase_margin});
    REQUIRE(again.tuned);
    CHECK_THAT(again.tuned->gains.kp, WithinRel(now.kp, 1e-6));
    CHECK_THAT(again.tuned->gains.ki, WithinRel(now.ki, 1e-6) || WithinAbs(0, 1e-9));
    CHECK_THAT(again.tuned->gains.kd, WithinRel(now.kd, 1e-6));
  };
  same(kMotorSpeed, PidKind::PI, {.kp = 40, .ki = 80}, {});
  same(kMotorPosition, PidKind::PI, {.kp = 20}, {});  // kp alone: no ki comes
  // a PID keeps how its derivative and its integral stand to each other
  same(kMotorPosition, PidKind::PID, {.kp = 20, .ki = 4, .kd = 3}, {.n = 15});
  same(kThreeLags, PidKind::PID, {.kp = 1, .ki = 1, .kd = 1.2}, {.n = 100});
}

TEST_CASE("asked for what a PI can't give, the gains are the nearest that are still on the plant's side") {
  // at 0.1 rad/s this plant is at −17°, so kp alone leaves 163°; a PI adds no phase
  const auto most = tuned(kThreeLags, PidKind::PI, 0.1, 170);
  CHECK(most.gains.kp > 0);
  CHECK_THAT(most.gains.ki, WithinAbs(0, 1e-9));
  CHECK_THAT(most.numbers.crossover, WithinRel(0.1, 1e-6));
  for (const PidKind kind : {PidKind::PI, PidKind::PID, PidKind::PD})
    for (const double w : {0.05, 0.5, 5.0})
      for (const double margin : {30.0, 80.0}) {
        const auto g = tuned(kThreeLags, kind, w, margin, 50).gains;
        INFO(static_cast<int>(kind) << " at " << w << ", " << margin << "°: " << g.kp << " " << g.ki << " " << g.kd);
        CHECK((g.kp >= 0 && g.ki >= 0 && g.kd >= 0));
      }
}

TEST_CASE("the jump and the load stay within the PID's limits, and are round") {
  const auto with = [](const Plant& plant, const tk::PidSettings& pid, std::optional<double> step = {}) {
    return tk::tune_pid(plant, tk::PidGains{.kp = 1}, pid, {.step = step});
  };
  // a motor of 20 rad/s for a volt, ±24 V: 100 rad/s take 5 V, and the load is 4 V
  const Plant motor{{400}, {1, 12, 20}};
  const auto asked = with(motor, {.u_min = -24, .u_max = 24}, 100.0);
  CHECK(asked.step == 100.0);
  CHECK(asked.load == -4.0);
  const auto own = with(motor, {.u_min = -24, .u_max = 24});
  CHECK(own.step == 200.0);  // 12 V hold 240
  // a cooler: more of it, less temperature
  const auto cool = with({{-0.5}, {10, 1}}, {.u_min = 0, .u_max = 100}, -10.0);
  CHECK(cool.load == -10.0);
  CHECK(cool.now->numbers.drop > 0);
  // no limits, and a plant that holds without any output
  CHECK(with(kMotorPosition, {}).step == 1.0);
  CHECK(with(kMotorPosition, {}).load < 0);
  // a jump the limits can't hold is drawn as it is: at the limit, and never there
  const auto far = with(motor, {.u_min = -24, .u_max = 24}, 1000.0);
  REQUIRE(far.tuned);
  CHECK(*std::ranges::max_element(far.tuned->u) == 24.0);
  CHECK(std::isinf(far.tuned->numbers.rise_time));
}

TEST_CASE("a motor at its limits: now and tuned, against a simulation of its own in steps of a millisecond") {
  const auto out = tk::tune_pid({{400}, {1, 12, 20}}, tk::PidGains{.kp = 0.4, .ki = 0.8}, {.u_min = -24, .u_max = 24},
                                {.crossover = 4.0105, .phase_margin = 70, .step = 100.0});
  CHECK(out.load_at == 1.5);
  const auto is = [](const tk::PidLoop& loop, double rise, double overshoot, double settled, double drop, double pm) {
    CHECK_THAT(loop.numbers.rise_time, WithinAbs(rise, 0.005));
    CHECK_THAT(loop.numbers.overshoot, WithinAbs(overshoot, 0.5));
    CHECK_THAT(loop.numbers.settling_time, WithinAbs(settled, 0.05));
    CHECK_THAT(loop.numbers.drop, WithinAbs(drop, 0.6));  // there from the target, here from where it was
    CHECK_THAT(loop.numbers.phase_margin, WithinAbs(pm, 0.5));
  };
  is(*out.now, 0.21, 10, 1.13, 10, 43);
  is(*out.tuned, 0.44, 1, 0.56, 22, 70);
  CHECK_THAT(out.tuned->gains.kp, WithinAbs(0.11, 5e-4));
  CHECK_THAT(out.tuned->gains.ki, WithinAbs(0.202, 5e-4));
}

TEST_CASE("a plant with a part ten thousand times faster is drawn all the same") {
  const auto slow = tuned({{1}, {1, 1}}, PidKind::PI, 2.0).numbers;
  // (s + 1)(1e-4 s + 1)²
  const auto both = tuned({{1e8}, {1, 20001, 1.0002e8, 1e8}}, PidKind::PI, 2.0).numbers;
  CHECK_THAT(both.rise_time, WithinRel(slow.rise_time, 1e-2));
  CHECK_THAT(both.overshoot, WithinAbs(slow.overshoot, 0.1));
  CHECK_THAT(both.drop, WithinRel(slow.drop, 1e-2));
}

TEST_CASE("a loop is stable when its roots are") {
  // k/(s+1)³ is stable up to k = 8
  CHECK(stable(kThreeLags, 7.9));
  CHECK_FALSE(stable(kThreeLags, 8.1));
  // k/(s − 1) needs k > 1
  CHECK(stable({{1}, {1, -1}}, 1.1));
  CHECK_FALSE(stable({{1}, {1, -1}}, 0.9));
  // e^(−s)/s is stable up to k = π/2
  CHECK(stable({{1}, {1, 0}, 1}, 1.55));
  CHECK_FALSE(stable({{1}, {1, 0}, 1}, 1.59));
  // k (s + 1/2)/(s + 1) with a dead time is stable while k < 1: each echo smaller than the last
  CHECK(stable({{1, 0.5}, {1, 1}, 0.3}, 0.95));
  CHECK_FALSE(stable({{1, 0.5}, {1, 1}, 0.3}, 1.05));
  // far too fast for its dead time: the loop turns many times round, and each turn counts
  for (double k = 1.6; k < 1e6; k *= 1.5) CHECK_FALSE(stable({{1}, {1, 0}, 1}, k));
  // 1/(s² + s/500 + 1) is above 1/k from 0.995 to 1.005 only, and these dead times turn there from 40 rad on
  for (double delay = 4000; delay < 1e6; delay *= 1.1) {
    INFO(delay);
    CHECK_FALSE(stable({{1}, {1, 0.002, 1}, delay}, 0.01));
    CHECK(stable({{1}, {1, 0.002, 1}, delay}, 0.0019));
  }
  // below 1 at every frequency a dead time does nothing, however long
  CHECK(stable({{1}, {1, 1}, 1000}, 0.99));
  CHECK_FALSE(stable({{1}, {1, 1}, 1000}, 1.01));
  CHECK(stable({{1, 0.5}, {1, 1}, 1000}, 0.95));
}

TEST_CASE("the plant is what the flow has around the PID, a loop inside it closed") {
  const json speed = loop(kMotor, kMotorWires, "emf.a", "shaft.y");
  check_plant(ask(speed, "pid"), {2}, {1, 12, 20.02});
  // the angle: an integrator more, and exactly one
  const json angle = loop(kMotor + json::array({node("angle", "integrator")}),
                          kMotorWires + Wires{{"shaft.y", "angle.u"}}, "emf.a", "angle.y");
  check_plant(ask(angle, "pid"), {2}, {1, 12, 20.02, 0});
  // limits and what comes from outside the loop change nothing: a load on the shaft, a feedforward, a monitor
  json more =
      loop(kMotor + json::array({node("limit", "saturation", {{"min", 0.0}, {"max", 12.0}}), sum("volts", "++"),
                                 node("ff", "constant", {{"value", 5.0}}), node("load", "constant", {{"value", 1.0}}),
                                 sum("torque", "+-"), node("shown", "graph")}),
           Wires{{"emf.y", "winding.u"},
                 {"winding.y", "k.u"},
                 {"k.y", "torque.a"},
                 {"load.y", "torque.b"},
                 {"torque.y", "shaft.u"},
                 {"shaft.y", "ke.u"},
                 {"ke.y", "emf.b"},
                 {"limit.y", "volts.a"},
                 {"ff.y", "volts.b"},
                 {"volts.y", "emf.a"},
                 {"shaft.y", "shown.in"}},
           "limit.u", "shaft.y");
  check_plant(ask(more, "pid"), {2}, {1, 12, 20.02});
  // a commented block that lets its input through is a wire
  more["nodes"].push_back(node("off", "absolute"));
  more["nodes"].back().update({{"commented", true}, {"comment_mode", "through"}});
  for (auto& e : more["edges"])
    if (e["to"] == json{"e", "b"}) e["from"] = {"off", "y"};
  more["edges"].push_back(wire("shaft.y", "off.u"));
  check_plant(ask(more, "pid"), {2}, {1, 12, 20.02});
}

TEST_CASE("a PID inside another's loop is tuned with the outer loop open, the outer one with the inner closed") {
  const json inner = {{"kp", 32.0}, {"ki", 66.0}};
  const json cascade = flow(json::array({node("r", "constant"), sum("e", "+-"), node("position", "pid", {{"kp", 3.0}}),
                                         sum("de", "+-"), node("speed", "pid", inner), node("angle", "integrator")}) +
                                kMotor,
                            Wires{{"r.y", "e.a"},
                                  {"angle.y", "e.b"},
                                  {"e.y", "position.e"},
                                  {"position.u", "de.a"},
                                  {"shaft.y", "de.b"},
                                  {"de.y", "speed.e"},
                                  {"speed.u", "emf.a"},
                                  {"shaft.y", "angle.u"}} +
                                kMotorWires);
  check_plant(ask(cascade, "speed"), {2}, {1, 12, 20.02});
  // 2 (32 s + 66) / (s (s² + 12 s + 20.02) + 2 (32 s + 66)) / s
  check_plant(ask(cascade, "position"), {64, 132}, {1, 12, 84.02, 132, 0});
  // the same with the comparison the other way round, and its sign made good after it
  json turned = cascade;
  turned["nodes"].push_back(node("back", "gain", {{"k", -1.0}}));
  for (auto& n : turned["nodes"])
    if (n["id"] == "de") n["params"]["signs"] = "-+";
  for (auto& e : turned["edges"])
    if (e["to"] == json{"speed", "e"}) e["from"] = {"back", "y"};
  turned["edges"].push_back(wire("de.y", "back.u"));
  check_plant(ask(turned, "speed"), {2}, {1, 12, 20.02});
  // a comparison that adds both says that it can't be read
  for (auto& n : turned["nodes"])
    if (n["id"] == "de") n["params"]["signs"] = "--";
  const json unread = ask(turned, "speed");
  CHECK(unread["block"] == "de");
  CHECK_THAT(unread["error"].get<std::string>(), ContainsSubstring("takes nothing away"));
}

TEST_CASE("a dead time on the way round is the plant's; on one of two ways, or in a loop inside, it stops the tuning") {
  const json heater = {tf("heater", "2", "40 1"), node("pipe", "transport_delay", {{"delay", 6.0}})};
  const json chain = loop(heater, {{"heater.y", "pipe.u"}}, "heater.u", "pipe.y");
  check_plant(ask(chain, "pid"), {0.05}, {1, 0.025}, 6.0);
  const json smith =
      loop(heater + json::array({tf("model", "2", "40 1"), node("late", "transport_delay", {{"delay", 6.0}}),
                                 sum("off", "+-"), sum("ahead", "++")}),
           {{"heater.y", "pipe.u"},
            {"pid.u", "model.u"},
            {"model.y", "late.u"},
            {"pipe.y", "off.a"},
            {"late.y", "off.b"},
            {"off.y", "ahead.a"},
            {"model.y", "ahead.b"}},
           "heater.u", "ahead.y");
  const json two = ask(smith, "pid");
  CHECK_FALSE(two.contains("plant"));
  CHECK_THAT(two["error"].get<std::string>(), ContainsSubstring("only on one of the ways"));
  const json inside = loop(heater + json::array({sum("in", "+-")}),
                           {{"in.y", "heater.u"}, {"heater.y", "pipe.u"}, {"pipe.y", "in.b"}}, "in.a", "pipe.y");
  CHECK_THAT(ask(inside, "pid")["error"].get<std::string>(),
             ContainsSubstring("Transport delay \"pipe\": its dead time is in a loop"));
}

TEST_CASE("a loop that can't be tuned names the block that is the reason") {
  const auto says = [](const json& graph, const std::string& block, const std::string& text) {
    const json answer = ask(graph, "pid");
    INFO(answer.dump());
    CHECK(answer.value("block", "") == block);
    CHECK_THAT(answer.value("error", ""), ContainsSubstring(text));
    CHECK_FALSE(answer.contains("new"));
  };
  const auto through = [](const json& block, const std::string& in = "u", const std::string& out = "y") {
    return loop(json::array({tf("plant", "1", "1 1"), block}), {{"plant.y", "x." + in}}, "plant.u", "x." + out);
  };
  says(through(node("x", "absolute")), "x", "Absolute \"x\" is not linear");
  says(through(node("x", "deadband")), "x", "is not linear");
  says(through(node("x", "zoh")), "x", "is sampled, and the rest of the loop is continuous");
  says(through(node("x", "unit_delay")), "x", "is sampled");
  says(through(node("x", "transfer_fn", {{"num", "1"}, {"den", "1 0"}, {"domain", "z"}})), "x", "is sampled");
  says(through(node("x", "relay")), "x", "has no linear model");
  // of two reasons, the plant's: a block without memory comes second
  json two = loop(json::array({node("a", "absolute"), node("x", "relay")}), {{"a.y", "x.u"}}, "a.u", "x.y");
  says(two, "x", "has no linear model");
  json open = through(node("x", "gain"));
  open["edges"].erase(1);  // the wire back
  says(open, "pid", "doesn't come back to its error e");
  json unwired = through(node("x", "gain"));
  unwired["edges"].erase(2);
  says(unwired, "pid", "Nothing is wired into the error e");
  says(flow(json::array({node("pid", "gain")}), {}), "pid", "There is no PID \"pid\" in this flow");
  says(flow(json::array(), {}), "pid", "There is no PID \"pid\" in this flow");
}

TEST_CASE("an answer without a plant says whether measuring can give one") {
  const auto measurable = [](const json& graph) {
    const json answer = ask(graph, "pid");
    INFO(answer.dump());
    CHECK_FALSE(answer.contains("plant"));
    return answer.value("measurable", false);
  };
  const json curved =
      loop(json::array({tf("plant", "1", "1 1"), node("x", "absolute")}), {{"plant.y", "x.u"}}, "plant.u", "x.y");
  CHECK(measurable(curved));
  json open = curved;
  open["edges"].erase(1);  // over a station's hardware no wire comes back
  CHECK(measurable(open));
  json unwired = curved;
  unwired["edges"].erase(2);
  CHECK_FALSE(measurable(unwired));
  json off = curved;
  for (auto& n : off["nodes"])
    if (n["id"] == "pid") n["commented"] = true;
  CHECK_FALSE(measurable(off));
  json steps = curved;
  steps["flow"] = "step";
  CHECK_FALSE(measurable(steps));
  CHECK_FALSE(
      ask(loop(json::array({tf("plant", "1", "1 1")}), {}, "plant.u", "plant.y"), "pid").contains("measurable"));
}

TEST_CASE("the set point jumps as it does in the flow, and what is measured is in its own units") {
  const auto of = [](const json& from, const Wires& more = {}, const json& pid = {{"kp", 1.0}}) {
    json graph = loop(json::array({tf("plant", "1", "1 1")}), more, "plant.u", "plant.y", pid);
    graph["nodes"].erase(0);  // r
    for (const auto& n : from) graph["nodes"].push_back(n);
    return ask(graph, "pid");
  };
  CHECK(of(json::array({node("r", "constant", {{"value", 40.0}})}))["step"] == 40.0);
  // 20 → 60: a jump of 40
  CHECK(of({sum("r", "++"), node("base", "constant", {{"value", 20.0}}), node("s", "step", {{"value", 40.0}})},
           {{"base.y", "r.a"}, {"s.y", "r.b"}})["step"] == 40.0);
  CHECK(of({node("r", "gain", {{"k", 0.1}}), node("s", "step", {{"at", 1.0}, {"value", 50.0}})},
           {{"s.y", "r.u"}})["step"] == 5.0);
  // no jump to be read off a sine: one for the limits, half of the 10 that hold it
  CHECK(of(json::array({node("r", "sine")}), {}, {{"kp", 1.0}, {"u_min", -10.0}, {"u_max", 10.0}})["step"] == 5.0);
  // nor off blocks that feed each other
  CHECK(of({sum("r", "++"), node("base", "constant"), node("half", "gain", {{"k", 0.5}})},
           {{"base.y", "r.a"}, {"r.y", "half.u"}, {"half.y", "r.b"}})["step"] == 1.0);
  // an error made three times as large on its way to the PID is the plant's, not the measured value's
  json graph = loop(json::array({tf("plant", "2", "1 1"), node("more", "gain", {{"k", 3.0}})}), {{"e.y", "more.u"}},
                    "plant.u", "plant.y", {{"kp", 1.0}, {"ki", 1.0}});
  for (auto& e : graph["edges"])
    if (e["to"] == json{"pid", "e"}) e["from"] = {"more", "y"};
  const json answer = ask(graph, "pid");
  check_plant(answer, {6}, {1, 1});
  CHECK(answer["step"] == 1.0);
  CHECK(answer["measured"] == json{"plant", "y"});
  CHECK_THAT(answer["now"]["y"][149].get<double>(), WithinAbs(1.0, 0.02));
}

TEST_CASE("gains that come by a wire are the ones it has when the wire brings a number") {
  const json pid = {{"external_gains", true}, {"ki", 0.5}};
  const json wired = loop(json::array({tf("plant", "1", "1 1"), node("k", "constant", {{"value", 3.0}})}),
                          {{"k.y", "pid.kp"}}, "plant.u", "plant.y", pid);
  const json known = ask(wired, "pid");
  CHECK(known["now"]["gains"] == json{{"kp", 3.0}, {"ki", 0.5}, {"kd", 0.0}});
  CHECK(known.contains("new"));
  const json follows = ask(
      loop(json::array({tf("plant", "1", "1 1"), node("k", "sine")}), {{"k.y", "pid.kp"}}, "plant.u", "plant.y", pid),
      "pid");
  CHECK_FALSE(follows.contains("now"));
  CHECK(follows.contains("new"));
}

TEST_CASE("the loop's answers are what a run of the flow gives, with the PID's limits, filter and anti-windup") {
  const auto compared = [](json graph, const json& more, double off, double to = 1.0) {
    // from rest a second in, when the set point jumps; the load comes on what the PID gives
    for (auto& n : graph["nodes"])
      if (n["id"] == "r") n = node("r", "step", {{"at", 1.0}, {"value", to}});
    const json answer = ask(graph, "pid", more);
    INFO(answer.value("error", ""));
    REQUIRE(answer.contains("new"));
    const double load_at = answer["load_at"], end = 1 + answer["t"].back().get<double>();
    graph["nodes"].push_back(sum("pushed", "++"));
    graph["nodes"].push_back(node("load", "step", {{"at", 1 + load_at}, {"value", answer["load"]}}));
    for (auto& e : graph["edges"])
      if (e["from"] == json{"pid", "u"}) e["from"] = {"pushed", "y"};
    graph["edges"].push_back(wire("pid.u", "pushed.a")), graph["edges"].push_back(wire("load.y", "pushed.b"));
    graph["nodes"].push_back(node("y", "graph")), graph["nodes"].push_back(node("u", "graph"));
    graph["edges"].push_back(wire("pid.u", "u.in")), graph["edges"].push_back(wire("e.y", "y.in"));
    for (const char* which : {"now", "new"}) {
      const json& got = answer[which];
      for (auto& n : graph["nodes"])
        if (n["id"] == "pid") n["params"].update(got["gains"]);
      const double dt = 1.0 / std::ceil(4000 / end);
      const auto run = flow_run::run(graph["nodes"], graph["edges"], "signal", nullptr,
                                     {{"dt", dt}, {"duration", end}, {"solver", "rk4"}});
      INFO(run.said("error"));
      REQUIRE(run.status == "done");
      const auto y = run.all("y"), u = run.all("u");
      REQUIRE(y.size() > 3000);
      REQUIRE(u.size() == y.size());
      // the mean distance, so that a jump one step early or late doesn't count as one
      const double step = answer["step"];
      double off_y = 0, off_u = 0, most_u = 1e-9;
      const std::size_t points = got["y"].size();
      REQUIRE(points == answer["t"].size());
      for (std::size_t k = 0; k < points; ++k) {
        const auto i =
            std::min(y.size() - 1, static_cast<std::size_t>(std::llround((1 + answer["t"][k].get<double>()) / dt)));
        off_y += std::abs(step - y[i].get<double>() - got["y"][k].get<double>()) / std::abs(step);
        off_u += std::abs(u[i].get<double>() - got["u"][k].get<double>());
        most_u = std::max(most_u, std::abs(got["u"][k].get<double>()));
      }
      INFO(which << " " << got["gains"].dump() << " step " << step << " load " << answer["load"].dump() << " u up to "
                 << most_u);
      CHECK(off_y / static_cast<double>(points) < off);
      CHECK(off_u / static_cast<double>(points) / most_u < 2 * off);
    }
  };
  compared(loop(kMotor, kMotorWires, "emf.a", "shaft.y", {{"kp", 20.0}, {"ki", 30.0}}), nothing(), 1e-3);
  compared(loop(json::array({tf("plant", "1", "1 3 3 1")}), {}, "plant.u", "plant.y",
                {{"kp", 1.0}, {"ki", 0.2}, {"kd", 0.5}, {"n", 10.0}}),
           nothing(), 1e-3);
  compared(loop(json::array({tf("heater", "2", "40 1"), node("pipe", "transport_delay", {{"delay", 6.0}})}),
                {{"heater.y", "pipe.u"}}, "heater.u", "pipe.y", {{"kp", 0.5}, {"ki", 0.01}}),
           nothing(), 3e-3);
  // at its limits for a good part of the way, with each way against windup
  for (const char* way : {"none", "clamp", "back_calc"}) {
    INFO(way);
    compared(loop(json::array({tf("motor", "400", "1 12 20")}), {}, "motor.u", "motor.y",
                  {{"kp", 0.4}, {"ki", 0.8}, {"u_min", -5.5}, {"u_max", 5.5}, {"anti_windup", way}, {"kt", 2.0}}),
             {{"crossover", 8.0}, {"phase_margin", 50.0}}, 3e-3, 100.0);
    compared(loop(json::array({tf("plant", "1", "1 3 3 1")}), {}, "plant.u", "plant.y",
                  {{"kp", 6.0},
                   {"ki", 2.0},
                   {"kd", 4.0},
                   {"n", 20.0},
                   {"u_min", -0.5},
                   {"u_max", 1.5},
                   {"anti_windup", way}}),
             nothing(), 3e-3);
  }
}

TEST_CASE("a session answers tune.request, its variables in place, and draws a loop that runs away as far as it goes") {
  std::vector<json> sent;
  std::mutex mutex;
  core::Session session(station(), [&](const std::string& text) {
    std::lock_guard lock(mutex);
    receive(sent, text);
  });
  json graph = loop(json::array({tf("plant", "1", "1 3 3 1")}), {}, "plant.u", "plant.y", {{"kp", {{"var", "k"}}}});
  json request = {{"type", "tune.request"},
                  {"id", "a"},
                  {"pid", "pid"},
                  {"graph", graph},
                  {"variables", {{{"name", "k"}, {"type", "number"}, {"value", 9}}}}};
  session.on_message(request.dump());
  const json answer = sent.back();
  INFO(answer.dump());
  CHECK(answer["type"] == "tune.result");
  CHECK(answer["id"] == "a");
  CHECK(answer["pid"] == "pid");
  CHECK(answer["kind"] == "PI");
  CHECK(answer["now"]["gains"]["kp"] == 9.0);
  CHECK(answer["now"]["stable"] == false);
  CHECK(answer["now"]["settling_time"].is_null());
  CHECK(answer["now"]["y"].size() == answer["now"]["u"].size());
  CHECK(answer["new"]["stable"] == true);
  CHECK(answer["new"]["y"].size() == answer["t"].size());
  // the sliders: faster, and sharper
  request["crossover"] = 0.8, request["phase_margin"] = 45, request["kind"] = "PID";
  session.on_message(request.dump());
  CHECK_THAT(sent.back()["new"]["crossover"].get<double>(), WithinRel(0.8, 1e-6));
  CHECK_THAT(sent.back()["new"]["phase_margin"].get<double>(), WithinAbs(45, 1e-6));
  CHECK(sent.back()["new"]["gains"]["kd"].get<double>() > 0);
}

TEST_CASE("Tune takes the values the run takes: Julix's variables too, under the flow's own") {
  std::vector<json> sent;
  std::mutex mutex;
  core::Session session(
      station(),
      [&](const std::string& text) {
        std::lock_guard lock(mutex);
        receive(sent, text);
      },
      {},
      [] {
        return json::array(
            {{{"name", "stiff"}, {"type", "number"}, {"value", 2}}, {{"name", "k"}, {"type", "number"}, {"value", 9}}});
      });
  const json graph = loop(json::array({tf("plant", "1", "1 3 3 1")}), {}, "plant.u", "plant.y",
                          {{"kp", {{"var", "stiff"}}}, {"ki", {{"var", "k"}}}});
  const json request = {{"type", "tune.request"},
                        {"id", "a"},
                        {"pid", "pid"},
                        {"graph", graph},
                        {"variables", {{{"name", "k"}, {"type", "number"}, {"value", 0.5}}}}};
  session.on_message(request.dump());
  const json answer = sent.back();
  INFO(answer.dump());
  REQUIRE(answer.contains("now"));
  CHECK(answer["now"]["gains"]["kp"] == 2.0);  // Julix's
  CHECK(answer["now"]["gains"]["ki"] == 0.5);  // the flow's own k hides Julix's
}
