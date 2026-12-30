// PID controller. Each instance keeps its own integral and previous error.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "common.hpp"
#include "continuous/compact.hpp"
#include "continuous/matrix.hpp"
#include "paperboat/toolkit/plant_test.hpp"

namespace paperboat::toolkit::continuous {
namespace {

// u = kp e + I + D, with I = Σ ki e dt (forward, so a ki change is bumpless) and D the
// derivative through a first-order filter of bandwidth n rad/s (n = 0: none, a plain backward
// difference). With limits (u_min < u_max), u is clamped and the integral is kept from winding
// up: `clamp` stops integrating while ki·e drives u further into the limit; `back_calc` bleeds I by
// kt (u − u_raw). A vector error runs one PID per element, as lanes.
// With external_gains the inputs kp, ki and kd come after e, for a gain schedule; one with no wire keeps its setting. The
// integral holds Σ ki e dt, so a gain that changes during the run leaves it as it is: only its slope changes.
// While its plant is measured (HoldsOutput) it gives what it is told, and its integral stays where it was.
class Pid : public NumericBlock, public HoldsOutput {  // input e (and kp, ki, kd), output u
 public:
  struct Gains {
    double kp = 0.0, ki = 0.0, kd = 0.0;
  };
  struct Options {
    double n = 0.0, u_min = 0.0, u_max = 0.0, kt = 1.0;
    std::string anti_windup = "clamp";
    bool external_gains = false;
  };
  Pid(Gains set, Options o)
      : set_(set), o_(std::move(o)), clamp_(o_.anti_windup == "clamp"), back_calc_(o_.anti_windup == "back_calc") {}

  // Continuous form (simplicial#108): I' = ki e, the derivative's filter w' = n (e − w), d = kd n (e − w),
  // the run integrating them with the Models and evaluating e at its minor steps. A derivative
  // with no filter (kd ≠ 0, n = 0) has no continuous form: that PID stays discrete.
  std::size_t states() const override { return set_.kd == 0 || o_.n > 0 ? 2 : 0; }
  std::vector<double> state() const override { return {i_, w_}; }
  void set_state(const std::vector<double>& x) override { i_ = x.at(0), w_ = x.at(1); }
  void state_into(std::span<double> x) const override { x[0] = i_, x[1] = w_; }
  void set_state_from(std::span<const double> x) override { i_ = x[0], w_ = x[1]; }
  void derivatives_into(const Context&, std::span<const double> in, std::span<double> dx) const override {
    const double e = in[0];
    const Gains g = gains(in, wired_);  // the wires of the pass before: step_into comes first
    const double raw = continuous_raw(g, e);
    dx[0] = held_ ? 0.0 : integral_rate(g.ki * e, raw, limited(raw));
    dx[1] = o_.n > 0 ? o_.n * (e - w_) : 0.0;
  }
  void integrated() override { integrated_ = true; }
  void hold(std::optional<double> u) override { held_ = u; }

  std::size_t inputs_read() const override { return 1; }  // the gains by wire only where wired
  std::size_t outputs_written() const override { return 1; }
  void step_into(const Context& ctx, Ports ports) override {
    wired_ = ports.wired_mask;
    const Gains g = gains(ports.in, wired_);
    if (o_.external_gains && ports.wired(3) && o_.n <= 0)
      throw std::invalid_argument("kd by wire needs a derivative filter: set n above 0");
    ports.out[0] = step_e(ctx, g, ports.in[0]);
  }

  double step_e(const Context& ctx, const Gains& g, double e) {
    if (integrated_) {
      if (!prev_) w_ = e;  // no derivative kick on the first step, as the discrete form
      prev_ = e;
      return held_ ? limited(*held_) : limited(continuous_raw(g, e));
    }
    // No previous error on the first step, so no derivative kick.
    if (prev_ && ctx.dt > 0) {
      const double tf = o_.n > 0 ? 1.0 / o_.n : 0.0;  // backward Euler of kd s / (tf s + 1)
      d_ = (tf * d_ + g.kd * (e - *prev_)) / (tf + ctx.dt);
    }
    prev_ = e;
    if (held_) return limited(*held_);
    const double raw = g.kp * e + i_ + d_, u = limited(raw);
    i_ += integral_rate(g.ki * e, raw, u) * ctx.dt;  // forward Euler: this step's error counts from the next one
    return u;
  }

  // What step() would give, from a copy (an algebraic loop's solver calls it many times).
  bool outputs_for_into(const Context& ctx, Ports ports) const override {
    Pid(*this).step_into(ctx, ports);
    return true;
  }

  // kp + ki/s + kd n s / (s + n), unsaturated: x1 = ∫e, x2' = −n x2 + e (the derivative filter).
  std::optional<LinearModel> linearize(const Values&) const override {
    if (o_.external_gains) throw std::invalid_argument("external_gains: gains by wire have no fixed linear model");
    const auto [kp, ki, kd] = set_;
    if (kd != 0 && o_.n <= 0)
      throw std::invalid_argument(
          "kd needs a derivative filter (n > 0) to be analysed: kd·s alone has no finite gain at high frequency");
    LinearModel m{.inputs = {"e"}, .outputs = {"u"}};
    if (kd == 0) {
      m.states = 1, m.A = {0}, m.B = {1}, m.C = {ki}, m.D = {kp};
    } else {
      m.states = 2, m.A = {0, 0, 0, -o_.n}, m.B = {1, 1}, m.C = {ki, -kd * o_.n * o_.n}, m.D = {kp + kd * o_.n};
    }
    return m;
  }

  // Tunable gains (#75): the integral and the previous error carry on.
  bool set_param(std::string_view id, double value) override {
    double* gain = id == "kp" ? &set_.kp : id == "ki" ? &set_.ki : id == "kd" ? &set_.kd : nullptr;
    if (gain) *gain = value;
    return gain != nullptr;
  }

 private:
  // The gains now: the settings, or with external_gains what their wires bring.
  Gains gains(std::span<const double> in, std::uint64_t wired) const {
    if (!o_.external_gains) return set_;
    const auto gain = [&](std::size_t i, double set) { return (wired >> i) & 1u ? in[i] : set; };
    return {gain(1, set_.kp), gain(2, set_.ki), gain(3, set_.kd)};
  }
  double continuous_raw(const Gains& g, double e) const {
    return g.kp * e + i_ + (o_.n > 0 ? g.kd * o_.n * (e - w_) : 0.0);
  }
  double limited(double raw) const { return o_.u_min >= o_.u_max ? raw : std::clamp(raw, o_.u_min, o_.u_max); }
  // I' = ki e, less what the anti-windup takes while the limits hold u at other than raw.
  double integral_rate(double ki_e, double raw, double u) const {
    if (u == raw) return ki_e;
    if (clamp_ && (raw - u) * ki_e > 0) return 0;  // e drives it further in
    return back_calc_ ? ki_e + o_.kt * (u - raw) : ki_e;
  }

  Gains set_;  // its settings
  Options o_;
  bool clamp_, back_calc_;  // its anti_windup, read once
  double i_ = 0.0, d_ = 0.0;
  double w_ = 0.0;            // the derivative filter's state, in continuous form
  bool integrated_ = false;   // the run integrates i_ and w_ (integrated())
  std::optional<double> prev_;
  std::optional<double> held_;  // hold()
  std::uint64_t wired_ = 0;  // which inputs are, as the last step said
};

}  // namespace

void add_pid(Registry& registry) {
  auto pid = make_template(
      "continuous", "pid", "PID", {"e"}, {"u"},
      {{.id = "kp", .default_value = 1.0},
       {.id = "ki", .default_value = 0.0},
       {.id = "kd", .default_value = 0.0},
       {.id = "n", .default_value = 0.0, .unit = "rad/s"},
       {.id = "u_min", .default_value = 0.0},
       {.id = "u_max", .default_value = 0.0},
       {.id = "anti_windup", .type = "enum", .default_text = "clamp", .options = {"none", "clamp", "back_calc"}},
       {.id = "kt", .default_value = 1.0},
       {.id = "external_gains", .type = "boolean"}},
      [](const Values& p, const Config& c) {
        Pid::Options o{.n = get_or(p, "n"),
                       .u_min = get_or(p, "u_min"),
                       .u_max = get_or(p, "u_max"),
                       .kt = get_or(p, "kt", 1.0),
                       .anti_windup = enum_text(p, c, "anti_windup", {"none", "clamp", "back_calc"}, "clamp"),
                       .external_gains = get_or(p, "external_gains") != 0};
        if (o.n < 0) throw std::invalid_argument("n: expected 0 (no filter) or more");
        return std::make_unique<Pid>(Pid::Gains{.kp = get_or(p, "kp"), .ki = get_or(p, "ki"), .kd = get_or(p, "kd")},
                                     std::move(o));
      },
      "Drives an error to zero: proportional, integral and derivative terms. n filters the derivative; "
      "u_min < u_max limits the output, with anti-windup (clamp or back_calc with kt). Equal limits: none. "
      "external_gains adds inputs for kp, ki and kd.");
  for (const char* gain : {"kp", "ki", "kd"}) pid.def.inputs.push_back({.id = gain, .if_param = "external_gains"});
  pid.def.elementwise = true;  // a vector error: one controller per element, run as lanes
  // simplicial::Pid (simplicial_math.h) is the class above, in the program's numbers
  pid.code = [](Code& c) {
    static constexpr const char* kWindup[] = {"simplicial::NO_WINDUP", "simplicial::CLAMP", "simplicial::BACK_CALC"};
    const Values& p = c.params();
    const bool external = get_or(p, "external_gains") != 0;
    if (external && c.wired("kd") && get_or(p, "n") <= 0)
      throw std::invalid_argument("kd by wire needs a derivative filter: set n above 0");
    const auto gain = [&](const std::string& id) { return external && c.wired(id) ? c.in(id) : c.value(id); };
    const std::string e = c.in("e"), kp = gain("kp"), ki = gain("ki"), kd = gain("kd");
    // the limits are values a computer may change, and so is kt where back_calc (2) reads it
    const std::size_t windup = c.choice("anti_windup");
    const std::string lo = c.value("u_min"), hi = c.value("u_max");
    const std::string kt = windup == 2 ? "&" + c.value("kt") : "nullptr";
    const std::string law = c.object(
        "simplicial::Pid", literal(get_or(p, "n")) + ", &" + lo + ", &" + hi + ", " + kWindup[windup] + ", " + kt);
    if (c.states() == 0) {  // kd with no filter: it samples, as above
      const std::string when = c.sampling();
      c.out("u", law + ".step(" + (when.empty() ? "" : when + ", ") + e + ", " + kp + ", " + ki + ", " + kd + ", DT)");
      return;
    }
    if (const std::string line = c.by_samples(law + ", " + e + ", " + kp + ", " + ki + ", " + kd); !line.empty()) {
      c.out("u", line);
      return;
    }
    const std::string x = "&" + c.state(0);
    c.out("u", law + ".out(" + e + ", " + x + ", " + kp + ", " + kd + ")");
    c.after(law + ".rates(" + e + ", " + x + ", " + kp + ", " + ki + ", " + kd + ", &" + c.derivative(0) + ");");
  };
  apply_compact_view(pid);
  registry.add(std::move(pid));
}

}  // namespace paperboat::toolkit::continuous
