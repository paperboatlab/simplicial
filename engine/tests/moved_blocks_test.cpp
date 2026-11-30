// The continuous and discrete blocks that moved here from the control toolkit (#126): their tests came with
// them, run on the blocks by themselves (stepped directly, each on its own solver), as the toolkit ran them.

#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "paperboat/toolkit/registry.hpp"

using namespace paperboat::toolkit;
using Catch::Matchers::WithinAbs;

namespace {

std::unique_ptr<Block> make(const std::string& name, const Values& params) {
  const Template* t = builtins().find(name);
  REQUIRE(t != nullptr);
  return t->make(params, t->config);
}

double out(Block& block, double t, const Values& in = {}, const std::string& port = "y", double dt = 0.01) {
  return get_or(block.step(Context{.t = t, .dt = dt}, in), port);
}

// The block's `port` for the inputs u(t, k) at steps of dt.
template <class U>
std::vector<double> run(Block& block, int steps, double dt, U u, const std::string& port = "y") {
  std::vector<double> ys;
  for (int k = 0; k < steps; ++k) ys.push_back(get_or(block.step(Context{.t = k * dt, .dt = dt}, u(k * dt, k)), port));
  return ys;
}

Values u_is(double v) { return {{"u", v}}; }

void check_series(const std::vector<double>& got, const std::vector<double>& want, double tol = 1e-12) {
  REQUIRE(got.size() == want.size());
  for (std::size_t i = 0; i < want.size(); ++i) CHECK_THAT(got[i], WithinAbs(want[i], tol));
}

template <class Fn>
std::string error_of(Fn fn) {
  try {
    fn();
  } catch (const std::invalid_argument& error) {
    return error.what();
  }
  return {};
}

// A PI loop on an integrator plant x' = u, the output limited to ±1, chasing r = 10 for 20 s,
// then r = 0. Returns x's peak after r drops: wind-up makes it overshoot far below 0. `sign` -1: a
// reverse-acting loop (x' = −u, negative gains), the same response.
double windup_undershoot(const std::string& anti_windup, double sign = 1) {
  auto pid = make("continuous/pid", {{"kp", sign}, {"ki", sign}, {"u_min", -1.0}, {"u_max", 1.0}, {"anti_windup", anti_windup}});
  const double dt = 0.01;
  double x = 0, low = 0;
  for (int k = 0; k < 6000; ++k) {
    const double t = k * dt, r = t < 20 ? 10.0 : 0.0;
    const double u = get_or(pid->step(Context{.t = t, .dt = dt}, {{"e", r - x}}), "u");
    x += sign * u * dt;
    if (t > 20) low = std::min(low, x);
  }
  return low;
}

}  // namespace

TEST_CASE("PID limits its output and keeps its integral from winding up") {
  auto limited = make("continuous/pid", {{"kp", 10.0}, {"u_min", -2.0}, {"u_max", 2.0}});
  CHECK(get_or(limited->step(Context{.t = 0, .dt = 0.1}, {{"e", 1.0}}), "u") == 2.0);
  CHECK(windup_undershoot("none") < -5.0);
  CHECK(windup_undershoot("clamp") > -1.0);
  CHECK(windup_undershoot("back_calc") > -1.0);
  CHECK(windup_undershoot("none", -1) < -5.0);
  CHECK(windup_undershoot("clamp", -1) > -1.0);  // ki < 0: it stops integrating when ki·e drives u further in
}

TEST_CASE("PID n filters the derivative") {
  // kd s / (s / n + 1) on a unit step in e: the kick decays with time constant 1/n.
  auto pid = make("continuous/pid", {{"kp", 0.0}, {"kd", 1.0}, {"n", 10.0}});
  const auto us = run(*pid, 40, 0.01, [](double, int k) { return Values{{"e", k == 0 ? 0.0 : 1.0}}; }, "u");
  CHECK(us[1] < 10.0);                                       // unfiltered it would be 1 / dt = 100
  CHECK_THAT(us[1], WithinAbs(1.0 / (0.1 + 0.01), 1e-12));  // backward Euler: kd / (1/n + dt)
  CHECK(us.back() < 0.1 * us[1]);                            // decays
  CHECK_THROWS(make("continuous/pid", {{"n", -1.0}}));
}

TEST_CASE("Transfer function in z runs direct form II transposed") {
  // H(z) = 1/(z - 0.5): y[0] = 0, y[1] = 1, y[2] = 1.5, ...
  auto transfer = make("continuous/transfer_fn", {{"num", "1"}, {"den", "1 -0.5"}, {"domain", "z"}});
  CHECK_THAT(out(*transfer, 0.0, {{"u", 1.0}}), WithinAbs(0.0, 1e-12));
  CHECK_THAT(out(*transfer, 1.0, {{"u", 1.0}}), WithinAbs(1.0, 1e-12));
  CHECK_THAT(out(*transfer, 2.0, {{"u", 1.0}}), WithinAbs(1.5, 1e-12));
  CHECK_THAT(out(*transfer, 3.0, {{"u", 1.0}}), WithinAbs(1.75, 1e-12));
}

TEST_CASE("State space in z updates x[k+1] = A x[k] + B u[k]") {
  auto model = make("continuous/state_space", {{"A", "1"}, {"B", "1"}, {"C", "1"}, {"D", "0"}, {"domain", "z"}});
  for (int k = 0; k < 4; ++k) {
    const Values values = model->step(Context{.t = 0.0, .dt = 1.0}, {{"u", Vector{1.0}}});
    const Vector* y = get_vector(values, "y");
    const Vector* x = get_vector(values, "x");
    REQUIRE(y != nullptr);
    REQUIRE(x != nullptr);
    CHECK_THAT((*y)[0], WithinAbs(k, 1e-12));
    CHECK_THAT((*x)[0], WithinAbs(k, 1e-12));
  }
}

TEST_CASE("State space takes a 2x2 model and a zero D") {
  auto model = make("continuous/state_space",
                    {{"A", "[[0, 1], [0, 0]]"}, {"B", "[[0], [1]]"}, {"C", "1 0"}, {"D", "0"}, {"domain", "s"}, {"solver", "rk4"}});
  const Values values = model->step(Context{.t = 0.0, .dt = 0.1}, {{"u", Vector{1.0}}});
  const Vector* y = get_vector(values, "y");
  const Vector* x = get_vector(values, "x");
  REQUIRE(y != nullptr);
  REQUIRE(x != nullptr);
  REQUIRE(y->size() == 1);
  REQUIRE(x->size() == 2);
  CHECK_THAT((*x)[0], WithinAbs(0.005, 1e-9));
  CHECK_THAT((*x)[1], WithinAbs(0.1, 1e-9));
  CHECK_THAT((*y)[0], WithinAbs(0.005, 1e-9));
}

TEST_CASE("State space starts from x0") {
  // Mass-spring-damper free decay from x0 = [1; 0]: x1' = x2, x2' = -4 x1 - 0.6 x2, against its closed form
  auto ss = make("continuous/state_space",
                 {{"A", "0 1; -4 -0.6"}, {"B", "0; 1"}, {"C", "1 0"}, {"D", "0"}, {"x0", "1; 0"}, {"domain", "s"}, {"solver", "rk4"}});
  const double dt = 0.02;
  Values last;
  for (int k = 0; k < 50; ++k) last = ss->step(Context{.t = k * dt, .dt = dt}, {});
  const Vector* x = get_vector(last, "x");
  REQUIRE(x != nullptr);
  REQUIRE(x->size() == 2);
  // x1 = e^(−0.3 t) (cos ωt + 0.3/ω sin ωt), ω = √(4 − 0.09), at t = 1
  const double w = std::sqrt(4 - 0.09);
  CHECK_THAT((*x)[0], WithinAbs(std::exp(-0.3) * (std::cos(w) + 0.3 / w * std::sin(w)), 1e-6));
  CHECK_THROWS(make("continuous/state_space", {{"A", "1 0; 0 1"}, {"B", "1; 0"}, {"C", "1 0"}, {"x0", "1 2 3"}}));
}

TEST_CASE("Zero-pole-gain builds k (s - z) / (s - p) from real and complex roots, and refuses an unpaired one") {
  const auto unit_step = [](double, int) { return u_is(1.0); };
  auto real = make("continuous/zpk", {{"poles", "-1 -2"}, {"gain", 2.0}, {"solver", "rk4"}});
  CHECK_THAT(run(*real, 3000, 0.01, unit_step).back(), WithinAbs(1.0, 1e-6));
  auto pair = make("continuous/zpk", {{"poles", "[-1+2j, -1-2j]"}, {"gain", 5.0}, {"solver", "rk4"}});
  CHECK_THAT(run(*pair, 3000, 0.01, unit_step).back(), WithinAbs(1.0, 1e-6));
  CHECK_THROWS(make("continuous/zpk", {{"poles", "-1+2j"}}));
  CHECK_THROWS(make("continuous/zpk", {{"poles", "-1+x"}}));
}

TEST_CASE("Derivative follows a ramp's slope, and refuses tau 0") {
  auto d = make("continuous/derivative", {{"tau", 0.01}});
  CHECK_THAT(run(*d, 1000, 0.001, [](double t, int) { return u_is(3.0 * t); }).back(), WithinAbs(3.0, 1e-6));
  CHECK_THROWS(make("continuous/derivative", {{"tau", 0.0}}));
}

TEST_CASE("Discrete integrator: methods, limits and reset") {
  auto fwd = make("discrete/discrete_integrator", {{"method", "forward"}});
  check_series(run(*fwd, 3, 0.5, [](double, int) { return u_is(2.0); }), {0, 1, 2});
  auto back = make("discrete/discrete_integrator", {{"method", "backward"}});
  check_series(run(*back, 3, 0.5, [](double, int) { return u_is(2.0); }), {1, 2, 3});
  auto trap = make("discrete/discrete_integrator", {{"method", "trapezoid"}});
  check_series(run(*trap, 3, 1.0, [](double, int k) { return u_is(k); }), {0, 0.5, 2});
  auto held = make("discrete/discrete_integrator", {{"method", "backward"}, {"upper", 1.5}, {"lower", -1.0}});
  check_series(run(*held, 4, 0.5, [](double, int k) { return Values{{"u", 2.0}, {"reset", k == 3 ? 1.0 : 0.0}}; }), {1, 1.5, 1.5, 0});
}

TEST_CASE("Transfer function and state space name the parameter their bad text is in") {
  CHECK(error_of([] { make("continuous/transfer_fn", {{"num", "1 x 2"}}); }).find("num") != std::string::npos);
  CHECK(error_of([] { make("continuous/transfer_fn", {{"den", "[1, 2"}}); }).find("den") != std::string::npos);
  CHECK(error_of([] { make("continuous/transfer_fn", {{"den", "1 2; 3 4"}}); }).find("den") != std::string::npos);
  CHECK(error_of([] { make("continuous/transfer_fn", {{"den", "0 1"}}); }).find("den") != std::string::npos);
  CHECK(error_of([] { make("continuous/transfer_fn", {{"num", "1 0 0"}, {"den", "1 1"}}); }).find("num") != std::string::npos);
  CHECK(error_of([] { make("continuous/state_space", {{"A", "1 0; 0 1"}, {"B", "1 2"}, {"C", "1 0"}}); }).find("B") != std::string::npos);
  CHECK(error_of([] { make("continuous/state_space", {{"A", "1 0; 0 1"}, {"B", "1; 0"}, {"C", "1 2 3"}}); }).find("C") !=
        std::string::npos);
  CHECK(error_of([] { make("continuous/state_space", {{"A", "1 0; 0 1"}, {"B", "1; 0"}, {"C", "1 0"}, {"D", "1 2"}}); }).find("D") !=
        std::string::npos);
  CHECK(error_of([] { make("continuous/state_space", {{"A", "1 2 3; 4 5 6"}, {"B", "1"}, {"C", "1"}}); }).find("A") !=
        std::string::npos);
}
