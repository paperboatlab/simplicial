#pragma once

// Private to the toolkit: linear time-invariant SISO blocks from a numerator and a
// denominator, and the helpers that read them.
//
// Lti runs coefficients: s integrated by the run's solver (controllable canonical form), z as
// direct form II transposed (every step, or every sample_time with a hold between).
//
// Polynomials are in descending powers, as MATLAB's tf() writes them.

#include "continuous/compact.hpp"
#include <algorithm>
#include <cmath>
#include <complex>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "common.hpp"
#include "continuous/matrix.hpp"
#include "continuous/sampler.hpp"
#include "paperboat/toolkit/solve.hpp"
#include "paperboat/toolkit/number.hpp"

namespace paperboat::toolkit::continuous {

using Complex = std::complex<double>;

// The monic real polynomial with these roots. Complex roots must come in conjugate pairs.
inline Coefficients poly_from_roots(const std::vector<Complex>& roots, std::string_view param) {
  std::vector<Complex> p{1.0};
  for (const Complex& r : roots) {
    std::vector<Complex> next(p.size() + 1, 0.0);
    for (std::size_t i = 0; i < p.size(); ++i) {
      next[i] += p[i];
      next[i + 1] -= r * p[i];
    }
    p = std::move(next);
  }
  double scale = 1.0;
  for (const Complex& c : p) scale = std::max(scale, std::abs(c));
  Coefficients out;
  for (const Complex& c : p) {
    if (std::abs(c.imag()) > 1e-9 * scale)
      throw std::invalid_argument(std::string(param) + ": complex roots must come in conjugate pairs");
    out.push_back(c.real());
  }
  return out;
}

// Roots as text, "-1 -2+3j -2-3j" (i works for j), as zpk and place take them.
inline Complex parse_root(std::string token, std::string_view param) {
  const auto bad = [&] {
    return std::invalid_argument(std::string(param) + ": \"" + token + "\" is not a number like -2 or -2+3j");
  };
  if (token.back() != 'j' && token.back() != 'i') {
    std::size_t i = 0;
    double re = 0;
    if (!read_number(token, i, re) || i != token.size()) throw bad();
    return re;
  }
  std::string body = token.substr(0, token.size() - 1);
  // The sign that starts the imaginary part: the last + or - not at the start and not in an exponent.
  std::size_t split = std::string::npos;
  for (std::size_t i = body.size(); i-- > 1;)
    if ((body[i] == '+' || body[i] == '-') && body[i - 1] != 'e' && body[i - 1] != 'E') {
      split = i;
      break;
    }
  const std::string re_text = split == std::string::npos ? "" : body.substr(0, split);
  std::string im_text = split == std::string::npos ? body : body.substr(split);
  if (im_text.empty() || im_text == "+" || im_text == "-") im_text += "1";
  double re = 0, im = 0;
  std::size_t i = 0;
  if (!re_text.empty() && (!read_number(re_text, i, re) || i != re_text.size())) throw bad();
  i = 0;
  if (!read_number(im_text, i, im) || i != im_text.size()) throw bad();
  return {re, im};
}

inline std::vector<Complex> parse_roots(const std::string& text, std::string_view param) {
  std::vector<Complex> out;
  std::string token;
  for (char ch : text + " ") {
    if (ch == ' ' || ch == ',' || ch == '[' || ch == ']' || ch == '\t' || ch == '\n') {
      if (!token.empty()) out.push_back(parse_root(token, param));
      token.clear();
    } else {
      token += ch;
    }
  }
  return out;
}

inline Coefficients trim_leading_zeros(const Coefficients& coefficients) {
  std::size_t first = 0;
  while (first + 1 < coefficients.size() && coefficients[first] == 0.0) ++first;
  return Coefficients(coefficients.begin() + static_cast<std::ptrdiff_t>(first), coefficients.end());
}

struct ProperTransfer {
  Coefficients num;  // padded to order + 1, descending powers
  Coefficients den;  // padded to order + 1, descending powers, den[0] = 1
  std::size_t order = 0;
};

inline ProperTransfer proper_transfer(const Coefficients& num, const Coefficients& den) {
  if (den.empty()) throw std::invalid_argument("den: expected at least one coefficient");
  Coefficients denominator = den;
  if (denominator[0] == 0.0) throw std::invalid_argument("den: the leading coefficient must be nonzero");
  Coefficients numerator = trim_leading_zeros(num);
  if (numerator.size() > denominator.size())
    throw std::invalid_argument(
        "num: the numerator's degree must not exceed the denominator's for a proper transfer function");
  const double leading = denominator[0];
  for (double& value : numerator) value /= leading;
  for (double& value : denominator) value /= leading;
  numerator.insert(numerator.begin(), denominator.size() - numerator.size(), 0.0);
  const std::size_t order = denominator.size() - 1;
  return {std::move(numerator), std::move(denominator), order};
}

// What a block's params give: coefficients, what they mean, and how they start.
struct Design {
  Coefficients num, den;
  std::string domain = "s";
  double sample_time = 0.0;  // z: a sample every so many s, held between; 0 every step
  bool from_input = false;   // s: start in the steady state of the first input, not at rest (a derivative: no spike)
};

// One realization of (num, den) in s or z.
class Lti : public NumericBlock {
 public:
  explicit Lti(const Design& d) : s_domain_(d.domain == "s"), from_input_(d.from_input) {
    const ProperTransfer tf = proper_transfer(d.num, d.den);
    order_ = tf.order;
    num_ = tf.num;
    den_ = tf.den;
    sampler_.period = d.sample_time;
    if (s_domain_) {
      // Controllable canonical form: A's first row is -a1 ... -an, B is e1, C is the
      // numerator's remainder after the direct term, D is its leading coefficient.
      A_ = Matrix::zeros(order_, order_);
      B_.assign(order_, 0.0);
      C_.assign(order_, 0.0);
      D_ = num_[0];
      if (order_ > 0) {
        for (std::size_t i = 0; i < order_; ++i) A_(0, i) = -den_[i + 1];
        for (std::size_t i = 1; i < order_; ++i) A_(i, i - 1) = 1.0;
        B_[0] = 1.0;
        for (std::size_t i = 0; i < order_; ++i) C_[i] = num_[i + 1] - D_ * den_[i + 1];
      }
      x_.assign(order_, 0.0);
      solver_ = solve::make();
    } else {
      s_.assign(order_, 0.0);
    }
  }

  // Its (A, B, C, D): the controllable canonical form in s, direct form II transposed in z.
  std::optional<LinearModel> linearize(const Values&) const override {
    LinearModel m{.inputs = {"u"}, .outputs = {"y"}, .states = order_};
    const std::size_t n = order_;
    m.A.assign(n * n, 0.0), m.B.assign(n, 0.0), m.C.assign(n, 0.0), m.D = {num_[0]};
    if (s_domain_) {
      m.A = A_.values, m.B = B_, m.C = C_, m.D = {D_};
      return m;
    }
    // y = b0 u + s0;  s_i ← b_{i+1} u + s_{i+1} − a_{i+1} y
    for (std::size_t i = 0; i < n; ++i) {
      m.A[i * n] = -den_[i + 1];
      if (i + 1 < n) m.A[i * n + i + 1] = 1.0;
      m.B[i] = num_[i + 1] - den_[i + 1] * num_[0];
    }
    if (n > 0) m.C[0] = 1.0;
    m.discrete = true;
    m.sample_time = sampler_.period;
    return m;
  }

  // Strictly proper (no direct term) and updated every step: y comes from the state alone, so a feedback loop
  // through it is not an algebraic loop. A sampled z block holds its output between samples: that keeps it.
  bool feedthrough() const override { return s_domain_ ? D_ != 0.0 : num_[0] != 0.0 || sampler_.period > 0; }
  // Without feedthrough: what step() is about to return, from the state before it advances.
  double held() const {
    double y = 0.0;
    if (s_domain_)
      for (std::size_t i = 0; i < order_; ++i) y += C_[i] * x_[i];
    else if (order_ > 0) y = s_[0];
    return y;
  }
  std::size_t inputs_read() const override { return 1; }
  std::size_t outputs_written() const override { return 1; }
  void outputs_into(std::span<double> out) const override { out[0] = held(); }

  // y = D u + C x without advancing x (an algebraic loop's solver). Not for a sampled z block: that needs the step
  // itself. A Derivative starts in the steady state of its first input: before it has one, y is 0 whatever comes in.
  bool outputs_for_into(const Context&, Ports ports) const override {
    if (sampler_.period > 0) return false;
    ports.out[0] = from_input_ && !last_ ? 0.0 : held() + (s_domain_ ? D_ : num_[0]) * ports.in[0];
    return true;
  }

  // Continuous form (simplicial#108): the run integrates an s block's x with the Models, evaluating u
  // at its minor steps; step() then gives y = C x + D u only.
  std::size_t states() const override { return s_domain_ ? order_ : 0; }
  std::vector<double> state() const override { return x_; }
  void set_state(const std::vector<double>& x) override { x_.assign(x.begin(), x.end()); }
  void state_into(std::span<double> x) const override { std::ranges::copy(x_, x.begin()); }
  void set_state_from(std::span<const double> x) override { x_.assign(x.begin(), x.end()); }
  void derivatives_into(const Context&, std::span<const double> in, std::span<double> dx) const override {
    const double u = in[0];
    for (std::size_t i = 0; i < order_ && i < dx.size(); ++i) {
      dx[i] = B_[i] * u;
      for (std::size_t j = 0; j < order_; ++j) dx[i] += A_(i, j) * x_[j];
    }
  }
  void integrated() override { by_run_ = true; }

  void step_into(const Context& ctx, Ports ports) override {
    const double u = ports.in[0];
    if (from_input_ && !last_) x_.back() = u / den_.back(), last_ = u;
    if (by_run_) {
      ports.out[0] = held() + D_ * u;
      return;
    }
    if (sampler_.due(ctx.t)) y_ = s_domain_ ? step_solver(ctx, u) : step_discrete(u);  // else held between samples
    ports.out[0] = y_;
  }

 private:
  // Where nothing integrates it (a vector whose length only the run knows, or a host that steps it itself): the
  // run's solver, over the step, its input held. The Derivative is instead brought up to each sample along the line
  // from the one before, so that a ramp's slope comes out right.
  double step_solver(const Context& ctx, double u) {
    if (from_input_) {
      advance(ctx.t - ctx.dt, ctx.dt, *last_, u);
      last_ = u;
      return held() + D_ * u;
    }
    const double y = held() + D_ * u;  // from this step's input and the state before it is advanced
    advance(ctx.t, ctx.dt, u, u);
    return y;
  }
  // x over the step of dt from t, the input going from a to b.
  void advance(double t, double dt, double a, double b) {
    if (order_ == 0) return;
    if (a != b || b != held_) solver_->restart();  // what it carries is for the input it had
    held_ = b;
    solve::State state = x_;
    solver_->step(state, t, dt, [&](double at, const solve::State& x) {
      const double u = a + (b - a) * (at - t) / dt;
      solve::State dx(order_, 0.0);
      for (std::size_t i = 0; i < order_; ++i) {
        dx[i] = B_[i] * u;
        for (std::size_t j = 0; j < order_; ++j) dx[i] += A_(i, j) * x[j];
      }
      return dx;
    });
    x_ = std::move(state);
  }

  // Direct form II transposed.
  // ponytail: one section of the whole order; cascade biquads (SOS) if high orders ring.
  double step_discrete(double u) {
    const double y = num_[0] * u + (order_ > 0 ? s_[0] : 0.0);
    for (std::size_t i = 0; i + 1 < order_; ++i) s_[i] = num_[i + 1] * u + s_[i + 1] - den_[i + 1] * y;
    if (order_ > 0) s_[order_ - 1] = num_[order_] * u - den_[order_] * y;
    return y;
  }

  bool s_domain_, from_input_;
  std::size_t order_ = 0;
  Coefficients num_, den_;
  Matrix A_;
  Vector B_, C_;
  double D_ = 0.0;
  solve::State x_;
  std::unique_ptr<solve::Solver> solver_;
  double held_ = 0.0;  // the input it last held
  std::optional<double> last_;  // the Derivative's last sample (none before its first)
  solve::State s_;
  Sampler sampler_;
  double y_ = 0.0;
  bool by_run_ = false;  // the run integrates x (integrated())
};

// The settings of a block that works in s or z, after its own: the domain, and for z how often it samples.
inline std::vector<ParamDef> domain_params(std::vector<ParamDef> own) {
  own.push_back({.id = "domain", .type = "enum", .default_text = "s", .options = {"s", "z"}});
  own.push_back({.id = "sample_time", .default_value = 0.0, .unit = "s", .if_param = "domain"});
  return own;
}

inline Design in_domain(Coefficients num, Coefficients den, const Values& p, const Config& c) {
  const std::string domain = enum_text(p, c, "domain", {"s", "z"}, "s");
  const double sample_time = domain == "z" ? get_or(p, "sample_time", 0.0) : 0.0;
  if (sample_time < 0) throw std::invalid_argument("sample_time: expected 0 or more");
  return {std::move(num), std::move(den), domain, sample_time};
}

// `a * x` as a term of a sum in the program, `sum` so far: nothing for a of 0, no `1.0f *` for 1.
inline void add_term(std::string& sum, double a, const std::string& x) {
  if (a == 0) return;
  const std::string term = std::abs(a) == 1 ? x : literal(std::abs(a)) + " * " + x;
  if (sum.empty()) sum = a < 0 ? "-" + term : term;
  else sum += (a < 0 ? " - " : " + ") + term;
}

// x' = A x + B u for the run's solver (A by rows), and y = C x + D u, in the program. `read`: what y reads of each x.
inline void linear_code(Code& c, const std::vector<double>& A, const std::vector<double>& B,
                        const std::vector<double>& C, double D, const std::vector<std::string>& read) {
  const std::size_t n = read.size();
  const std::string u = c.in("u");
  std::string y;
  for (std::size_t i = 0; i < n; ++i) add_term(y, C[i], read[i]);
  add_term(y, D, u);
  c.out("y", y.empty() ? "0.0f" : y);
  for (std::size_t i = 0; i < n; ++i) {
    std::string dx;
    add_term(dx, B[i], u);
    for (std::size_t j = 0; j < n; ++j) add_term(dx, A[i * n + j], c.state(j));
    c.after(c.derivative(i) + " = " + (dx.empty() ? "0.0f" : dx) + ";");
  }
}

// The lines that move a z block's states, as one after(): once a step where the solver asks in between, and in braces
// where they are several there, or `scoped` says they declare something.
inline void after_moves(Code& c, const std::vector<std::string>& lines, bool scoped) {
  if (lines.empty()) return;
  const std::string when = c.sampling();
  const bool braces = scoped || (!when.empty() && lines.size() > 1);
  std::string moves;
  for (const auto& line : lines) moves += (moves.empty() ? "" : braces ? "\n    " : "\n  ") + line;
  if (braces) moves = "{\n    " + moves + "\n  }";
  c.after(when.empty() ? moves : "if (" + when + ") " + moves);
}

// An Lti in z in the program, as step_discrete works it out: y = b0 u + s0, then s_i = b_{i+1} u + s_{i+1} - a_{i+1} y.
// A coefficient of 0 is no term, 1 is no multiplication, and a last state that both its coefficients leave at 0 is none.
inline void z_code(Code& c, const ProperTransfer& tf) {
  std::size_t n = tf.order;
  while (n > 0 && tf.num[n] == 0 && tf.den[n] == 0) --n;
  std::vector<std::string> s;
  for (std::size_t i = 0; i < n; ++i) s.push_back(c.object("float", "0.0f"));
  const std::string u = c.in("u");
  std::string y;
  add_term(y, tf.num[0], u);
  if (n > 0) add_term(y, 1, s[0]);
  const std::string given = c.out("y", y.empty() ? "0.0f" : y);
  std::vector<std::string> moves;
  for (std::size_t i = 0; i < n; ++i) {
    std::string next;
    add_term(next, tf.num[i + 1], u);
    if (i + 1 < n) add_term(next, 1, s[i + 1]);
    add_term(next, -tf.den[i + 1], given);
    moves.push_back(s[i] + " = " + next + ";");
  }
  after_moves(c, moves, false);
}

// An Lti in the program, as Lti works it out.
inline void lti_code(Code& c, const Design& d) {
  if (d.domain == "z") return z_code(c, proper_transfer(d.num, d.den));
  const LinearModel m = *Lti(d).linearize({});
  const std::size_t n = m.states;
  // with no state the run holds it between its samples, which only a program without a solver does by itself
  if (n == 0 && !c.sampling().empty()) throw std::invalid_argument("has no state: use a Gain");
  std::vector<std::string> x;
  for (std::size_t i = 0; i < n; ++i) x.push_back(c.state(i));
  // it starts where its first input leaves it at rest (a Derivative, of one state)
  if (d.from_input && n > 0)
    x.back() = c.object("simplicial::FromInput", "false") + "(" + x.back() + ", " + c.in("u") + " / " +
               literal(-m.A[n - 1]) + ")";
  linear_code(c, m.A, m.B, m.C, m.D[0], x);
}

// Registers a block that is one Lti, made from its params. A vector signal gets one per element. A strictly proper one
// updated each step has no feedthrough (Lti::feedthrough), so a loop may close through it.
inline void add_lti(Registry& registry, std::string type, std::string label, std::vector<ParamDef> params,
                    std::function<Design(const Values&, const Config&)> design, std::string description) {
  auto t = make_template(
      "continuous", std::move(type), std::move(label), {"u"}, {"y"}, std::move(params),
      [design](const Values& p, const Config& c) { return std::make_unique<Lti>(design(p, c)); },
      std::move(description));
  t.def.flows = {"signal"};
  t.def.feedthrough = true;
  t.def.elementwise = true;
  // up to 0.15, a solver of its own, how s was computed and how it started
  t.def.gone_params = {"solver", "realize", "start"};
  if (std::ranges::find(t.def.params, "sample_time", &ParamDef::id) == t.def.params.end())
    t.def.gone_params.push_back("sample_time");  // the Derivative's, which worked in samples
  t.code = [design](Code& c) { lti_code(c, design(c.params(), c.config())); };
  apply_compact_view(t);
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::continuous
