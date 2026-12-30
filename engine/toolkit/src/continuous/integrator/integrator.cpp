// continuous/integrator: y' = u, as Simulink's Integrator: an initial value, optional limits, and a reset input.

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <memory>
#include <string>
#include <utility>

#include "common.hpp"
#include "continuous/compact.hpp"
#include "continuous/matrix.hpp"
#include "paperboat/toolkit/code.hpp"
#include "paperboat/toolkit/solve.hpp"

namespace paperboat::toolkit::continuous {
namespace {

// No direct feedthrough: it outputs its state (outputs()), then takes the step's input after the pass
// (step()), so a loop through it is not an algebraic loop.
class Integrator : public NumericBlock {  // inputs u, reset; output y
 public:
  Integrator(double initial, bool limit, double lower, double upper)
      : initial_(initial),
        lower_(limit ? std::min(lower, upper) : -std::numeric_limits<double>::infinity()),
        upper_(limit ? std::max(lower, upper) : std::numeric_limits<double>::infinity()),
        y_(std::clamp(initial, lower_, upper_)),
        solver_(solve::make()) {}
  std::size_t inputs_read() const override { return 2; }
  std::size_t outputs_written() const override { return 1; }
  void outputs_into(std::span<double> out) const override { out[0] = limited(y_); }
  std::optional<LinearModel> linearize(const Values&) const override {
    return LinearModel{.inputs = {"u"}, .outputs = {"y"}, .states = 1, .A = {0}, .B = {1}, .C = {1}, .D = {0}};
  }
  // Continuous form (#108): the run integrates y with the Models, evaluating u at its solver's minor steps;
  // step() then takes the reset and holds y within its limits. Inside the solver's step y may go past a
  // limit: the crossing that says so ends the step at the limit.
  std::size_t states() const override { return 1; }
  std::vector<double> state() const override { return {y_}; }
  void set_state(const std::vector<double>& x) override { y_ = x.at(0); }
  void state_into(std::span<double> x) const override { x[0] = y_; }
  void set_state_from(std::span<const double> x) override { y_ = x[0]; }
  void derivatives_into(const Context&, std::span<const double> in, std::span<double> dx) const override {
    dx[0] = rate(in[0]);
  }
  void integrated() override { integrated_ = true; }
  // its reset (the run ends a step where it rises, so it lands there, #156 review) and its limits, when it has
  // them (a step ends where it reaches one, #114, and where its input turns it back from there)
  std::size_t zero_crossing_count() const override { return std::isfinite(upper_) ? 3 : 1; }
  void zero_crossings_into(const Context&, std::span<const double> in, std::span<double> g) const override {
    g[0] = in[1] > 0 ? 1.0 : -1.0;
    if (!std::isfinite(upper_)) return;
    g[1] = y_ != upper_ ? y_ - upper_ : in[0] > 0 ? 1.0 : -1.0;
    g[2] = y_ != lower_ ? y_ - lower_ : in[0] < 0 ? -1.0 : 1.0;
  }

  void step_into(const Context& ctx, Ports ports) override {
    // a reset's rising edge: back to the initial value (the run then starts its solver afresh)
    const bool high = ports.in[1] > 0;
    const bool reset = high && !was_high_;
    was_high_ = high;
    if (reset) {
      ports.out[0] = y_ = limited(initial_);  // gives its outputs too, as it always has
      return;
    }
    if (integrated_) {
      ports.out[0] = y_ = limited(y_);
      return;
    }
    const double u = ports.in[0];  // nothing integrates it (a host that steps it itself): over the step, its input held
    if (u != held_) solver_->restart();  // what it carries is for the input it had
    held_ = u;
    solve::State s = {y_};
    solver_->step(s, ctx.t, ctx.dt, [&](double, const solve::State&) { return solve::State{rate(u)}; });
    ports.out[0] = y_ = limited(s[0]);
  }

 private:
  double limited(double y) const { return std::clamp(y, lower_, upper_); }
  // y' = u, but 0 at a limit u pushes against (Simulink's limited integrator holds there). A trial point of the solver's
  // past the limit goes on at u: with 0 there the step would end short of the limit, and the next ones ever closer.
  double rate(double u) const { return (y_ == upper_ && u > 0) || (y_ == lower_ && u < 0) ? 0.0 : u; }
  double initial_, lower_, upper_, y_;
  std::unique_ptr<solve::Solver> solver_;
  double held_ = 0.0;  // the input it last held
  bool integrated_ = false;  // the run integrates y (integrated())
  bool was_high_ = false;
};

}  // namespace

void add_integrator(Registry& registry) {
  auto t = make_template(
      "continuous", "integrator", "Integrator", {"u", "reset"}, {"y"},
      {{.id = "initial", .default_value = 0.0},
       {.id = "limit", .default_value = 0, .type = "boolean"},
       {.id = "lower", .default_value = -1.0},
       {.id = "upper", .default_value = 1.0}},
      [](const Values& p, const Config&) {
        return std::make_unique<Integrator>(get_or(p, "initial"), get_or(p, "limit") != 0, get_or(p, "lower", -1.0),
                                            get_or(p, "upper", 1.0));
      },
      "Accumulates its input over time: y' = u from its initial value. Limit holds it between lower and upper; "
      "a rising reset puts it back to its initial value. A feedback loop may pass through it.");
  t.def.feedthrough = false;
  t.def.elementwise = true;
  t.def.gone_params = {"solver"};  // up to 0.15, a solver of its own
  t.code = [](Code& c) {
    const bool limit = get_or(c.params(), "limit") != 0, reset = c.wired("reset");
    // it matters after the start only where a reset puts it back
    const std::string initial = reset ? c.value("initial") : literal(get_or(c.params(), "initial"));
    std::string lower, upper;
    if (limit) {
      lower = c.value("lower");
      upper = c.value("upper");
    }
    const auto limited = [&](const std::string& x) {
      return limit ? "simplicial::clamp(" + x + ", " + lower + ", " + upper + ")" : x;
    };
    const std::string x = c.state(0), dx = c.derivative(0), u = c.in("u");
    if (get_or(c.params(), "initial") != 0 || reset || limit) c.state_starts(0, limited(initial));
    c.out("y", limited(x));
    const std::string when = limit || reset ? c.sampling() : std::string();
    // as the run takes a step's end: within the limits, or back to the initial value where the reset rises
    if (limit) c.after("if (" + when + ") " + x + " = " + limited(x) + ";");
    if (reset) {
      const std::string rose = c.object("simplicial::Rising", "false");
      c.after("if (" + when + " && " + rose + "(" + c.in("reset") + " > 0.0f)) {");
      c.after("  " + x + " = " + limited(initial) + ";");
      c.after("  " + c.again() + " = true;");
      c.after("}");
    }
    c.after(dx + " = " + (limit ? "simplicial::limited_rate(" + x + ", " + u + ", " + lower + ", " + upper + ")" : u) +
            ";");
  };
  apply_compact_view(t);
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::continuous
