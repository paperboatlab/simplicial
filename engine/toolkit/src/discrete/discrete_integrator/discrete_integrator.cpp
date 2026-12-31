// discrete/discrete_integrator: an accumulator at its hits (every sample_time s, or every clock step), forward,
// backward or trapezoidal Euler, with optional limits and a reset input that returns it to initial, as
// Simulink's Discrete-Time Integrator. Moved from the control toolkit (0.2.0), its type and params kept.

#include <algorithm>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "continuous/matrix.hpp"
#include "discrete/rate.hpp"
#include "paperboat/toolkit/code.hpp"

namespace paperboat::toolkit::discrete {
namespace {

class DiscreteIntegrator final : public NumericBlock {  // inputs u, reset; output y
 public:
  DiscreteIntegrator(std::string method, double period, double lower, double upper, double initial)
      : method_(std::move(method)),
        sampler_{period},
        lower_(lower),
        upper_(upper),
        initial_(initial),
        y_(initial),
        out_(initial) {}
  std::size_t inputs_read() const override { return 2; }
  std::size_t outputs_written() const override { return 1; }
  void outputs_into(std::span<double> out) const override {  // before its first hit
    out[0] = limited(out_);
  }
  // forward gives the sum before this sample's input: a loop through u is no algebraic loop
  std::optional<std::vector<std::string>> feedthrough_from() const override {
    return forward_ ? std::optional<std::vector<std::string>>({"reset"}) : std::nullopt;
  }
  bool outputs_for_into(const Context& ctx, Ports ports) const override {
    ports.out[0] = gives(ctx, ports.in[0], ports.in[1]);
    return true;
  }
  void step_into(const Context& ctx, Ports ports) override {
    const double u = ports.in[0], given = gives(ctx, u, ports.in[1]);
    if (ports.in[1] > 0.5) {
      y_ = initial_, prev_u_ = u;
    } else if (sampler_.due(ctx.t)) {
      y_ = limited(sum(ctx, u)), prev_u_ = u;
    }
    ports.out[0] = out_ = given;
  }

 private:
  double limited(double y) const { return lower_ < upper_ ? std::clamp(y, lower_, upper_) : y; }
  // the sum with this sample's input
  double sum(const Context& ctx, double u) const {
    const double T = sampler_.period > 0 ? sampler_.period : ctx.dt;
    return forward_ || backward_ ? y_ + T * u : y_ + T * (u + prev_u_) / 2;
  }
  double gives(const Context& ctx, double u, double reset) const {
    if (reset > 0.5) return initial_;
    if (!sampler_.comes(ctx.t)) return out_;  // hold between samples
    return limited(forward_ ? y_ : sum(ctx, u));
  }

  std::string method_;
  bool forward_ = method_ == "forward", backward_ = method_ == "backward";  // its method, read once
  continuous::Sampler sampler_;
  double lower_, upper_, initial_, y_, out_, prev_u_ = 0.0;
};

}  // namespace

void add_discrete_integrator(Registry& registry) {
  auto t = make_template(
      "discrete", "discrete_integrator", "Discrete integrator", {"u", "reset"}, {"y"},
      {{.id = "method", .type = "enum", .default_text = "forward", .options = {"forward", "backward", "trapezoid"}},
       {.id = "sample_time", .default_value = 0.0, .unit = "s"},
       {.id = "lower", .default_value = 0.0},
       {.id = "upper", .default_value = 0.0},
       {.id = "initial", .default_value = 0.0},
       {.id = "sample_offset", .default_value = 0.0, .unit = "s"}},
      [](const Values& p, const Config& c) -> std::unique_ptr<Block> {
        period_of(p, 0.0);
        return std::make_unique<DiscreteIntegrator>(
            continuous::enum_text(p, c, "method", {"forward", "backward", "trapezoid"}, "forward"),
            get_or(p, "sample_time"), get_or(p, "lower"), get_or(p, "upper"), get_or(p, "initial"));
      },
      "Sums its input times the step (or sample_time): forward, backward or trapezoid. lower < upper "
      "limits it (equal: none); reset > 0.5 returns it to initial.");
  t.def.elementwise = true;
  t.def.view = {.compact = true, .glyph = "Σ", .value = "T {sample_time}"};
  t.code = [](Code& c) {
    const std::size_t method = c.choice("method");  // forward, backward, trapezoid
    const bool reset = c.wired("reset");
    // it matters after the start only where a reset puts it back
    const std::string initial = reset ? c.value("initial") : literal(get_or(c.params(), "initial"));
    const std::string lower = c.value("lower"), upper = c.value("upper");
    const std::string sum = c.object("simplicial::Accumulator", initial);
    const double period = get_or(c.params(), "sample_time");
    const std::string T = period > 0 ? literal(period) : "DT";  // what it sums over at a time
    const auto bounded = [&](const std::string& x) {
      return "simplicial::bounded(" + x + ", " + lower + ", " + upper + ")";
    };
    const std::string high = c.in("reset") + " > 0.5f";
    const auto unless_reset = [&](const std::string& x) { return reset ? high + " ? " + initial + " : " + x : x; };
    // forward gives the sum before this step's input, which it reads only afterwards
    std::string next;
    if (method == 0) next = sum + ".sum() + " + T + " * " + c.in("u");
    else next = sum + (method == 1 ? ".backward(" : ".trapezoid(") + c.in("u") + ", " + T + ")";
    c.out("y", unless_reset(bounded(method == 0 ? sum + ".sum()" : next)));
    const std::string when = c.sampling();
    c.after((when.empty() ? "" : "if (" + when + ") ") + sum + ".keep(" + unless_reset(bounded(next)) + ", " +
            c.in("u") + ");");
  };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::discrete
