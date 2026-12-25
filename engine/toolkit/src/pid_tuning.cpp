// A PID's gains by loop shaping: at the crossover w the loop has |L| = 1 with its phase `phase_margin` above −180°.
//
// That is two equations. A PI and a PD have two gains; a PID's third is fixed by ki kd / kp², which is Td / Ti: 1/4 unless
// the PID has another. With no filter and no dead time those are ControlSystemsBase.jl's loopshapingPI and loopshapingPD
// (rl = 1, form = :parallel); the filter of the PID's derivative and the dead time are counted exactly. The loop is
// L(s) = C(s) P(s) e^(−s delay), with C = kp + ki/s + kd s, or kd n s/(s + n) for the last with a filter.
// The answers in time are the PID's block's (continuous/pid): its limits, its anti-windup and its filter.

#include "paperboat/toolkit/pid_tuning.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <limits>
#include <numbers>
#include <set>

#include <Eigen/Core>
#include <Eigen/LU>

#include "paperboat/toolkit/number.hpp"

namespace paperboat::toolkit {
namespace {

using Complex = std::complex<double>;
using Coefficients = std::vector<double>;  // descending powers
constexpr double kNone = std::numeric_limits<double>::infinity();

double radians(double degrees) { return degrees * std::numbers::pi / 180.0; }
double degrees(double radians) { return radians * 180.0 / std::numbers::pi; }

// ---- the plant ----

// Σ of the terms added; 0 when they cancel but for rounding.
class Sum {
 public:
  void add(double term) { sum_ += term, size_ += std::abs(term); }
  double value() const { return std::abs(sum_) <= 1e-13 * size_ ? 0.0 : sum_; }

 private:
  double sum_ = 0.0, size_ = 0.0;
};

Eigen::MatrixXd product(const Eigen::MatrixXd& a, const Eigen::MatrixXd& b) {
  Eigen::MatrixXd out(a.rows(), b.cols());
  for (Eigen::Index r = 0; r < a.rows(); ++r)
    for (Eigen::Index c = 0; c < b.cols(); ++c) {
      Sum s;
      for (Eigen::Index k = 0; k < a.cols(); ++k) s.add(a(r, k) * b(k, c));
      out(r, c) = s.value();
    }
  return out;
}

// A model's channel: "u" is (u, 0), "u#2" is (u, 2).
std::pair<std::string, std::size_t> channel(const std::string& name) {
  const auto at = name.find('#');
  if (at == std::string::npos) return {name, 0};
  return {name.substr(0, at), std::stoul(name.substr(at + 1))};
}

// The blocks a signal reaches from `from`, wire by wire, without going through `cut`.
std::set<std::string> reached(const std::map<PortRef, PortRef>& wires, const std::vector<PortRef>& from,
                              const std::string& cut) {
  std::set<std::string> seen;
  std::vector<std::string> next;
  const auto visit = [&](const std::string& id) {
    if (id != cut && seen.insert(id).second) next.push_back(id);
  };
  for (const auto& [id, port] : from) visit(id);
  while (!next.empty()) {
    const std::string at = next.back();
    next.pop_back();
    for (const auto& [to, source] : wires)
      if (source.first == at) visit(to.first);
  }
  return seen;
}

// The dead time of the plant as one: each on every way from the PID to the error, once.
double dead_time(const std::vector<LoopBlock>& blocks, const std::map<PortRef, PortRef>& wires,
                 const std::vector<PortRef>& driven, const PortRef& error) {
  double sum = 0.0;
  for (const auto& b : blocks) {
    if (b.delay <= 0) continue;
    const bool around = error.first != b.id && reached(wires, driven, b.id).contains(error.first);
    std::vector<PortRef> after;
    for (const auto& [to, source] : wires)
      if (source.first == b.id) after.push_back(to);
    if (around || reached(wires, after, "").contains(b.id))
      throw LoopError(b.id, around ? "its dead time is only on one of the ways from the PID back to its error"
                                   : "its dead time is in a loop inside the PID's");
    sum += b.delay;
  }
  return sum;
}

Coefficients multiply(const Coefficients& a, const Coefficients& b) {
  Coefficients out(a.size() + b.size() - 1, 0.0);
  for (std::size_t i = 0; i < a.size(); ++i)
    for (std::size_t j = 0; j < b.size(); ++j) out[i + j] += a[i] * b[j];
  return out;
}

Coefficients without_leading_zeros(const Coefficients& p) {
  auto first = std::ranges::find_if(p, [](double c) { return c != 0.0; });
  if (first == p.end()) return {0.0};
  return {first, p.end()};
}

// num/den with den[0] = 1 and no root at 0 in both.
LoopPlant fraction(Coefficients num, Coefficients den, double delay) {
  num = without_leading_zeros(num), den = without_leading_zeros(den);
  while (num.size() > 1 && den.size() > 1 && num.back() == 0.0 && den.back() == 0.0) num.pop_back(), den.pop_back();
  const double lead = den[0];
  for (double& c : num) c /= lead;
  for (double& c : den) c /= lead;
  return {std::move(num), std::move(den), delay};
}

// ---- the loop ----

Complex evaluate(const Coefficients& p, Complex s) {
  Complex v = 0.0;
  for (double c : p) v = v * s + c;
  return v;
}

// The value at s = jw.
Complex response(const LoopPlant& p, double w) {
  const Complex s(0, w);
  return evaluate(p.num, s) / evaluate(p.den, s) * std::exp(-s * p.delay);
}

// The loop as one fraction, its dead time apart. Without a filter the plant must have more poles than zeros for kd.
LoopPlant loop_of(const LoopPlant& p, const PidGains& g, double n) {
  Coefficients num, den;
  if (g.kd != 0.0 && n > 0) {
    num = {g.kp + g.kd * n, g.kp * n + g.ki, g.ki * n}, den = {1.0, n, 0.0};
  } else {
    num = {g.kd, g.kp, g.ki}, den = {1.0, 0.0};
  }
  return fraction(multiply(num, p.num), multiply(den, p.den), p.delay);
}

// The frequencies (rad/s) with every corner of the fraction inside, by Cauchy's bound on its roots.
std::pair<double, double> corners(const Coefficients& p) {
  std::size_t last = p.size();
  while (last > 1 && p[last - 1] == 0.0) --last;  // roots at 0 have no corner
  double high = 0.0, low = 0.0;
  for (std::size_t i = 1; i < last; ++i)
    high = std::max(high, std::pow(std::abs(p[i] / p[0]), 1.0 / static_cast<double>(i)));
  for (std::size_t i = 0; i + 1 < last; ++i)
    low = std::max(low, std::pow(std::abs(p[i] / p[last - 1]), 1.0 / static_cast<double>(last - 1 - i)));
  return {low > 0 ? 0.5 / low : 1.0, high > 0 ? 2.0 * high : 1.0};
}
std::pair<double, double> corners(const LoopPlant& p) {
  const auto [a, b] = corners(p.den);
  const auto [c, d] = p.num.size() > 1 ? corners(p.num) : std::pair{a, b};
  return {std::min(a, c), std::max(b, d)};
}

// Mikhailov's criterion: all roots of den + num e^(−s delay) are in the left half plane when its angle turns by a quarter
// for each of its degrees as s goes up the imaginary axis.
bool stable(const LoopPlant& loop) {
  // a loop that doesn't fall off at high frequency, with a dead time: each echo must be smaller than the last
  const bool echoes = loop.delay > 0 && loop.num.size() == loop.den.size();
  if (echoes && std::abs(loop.num[0]) >= std::abs(loop.den[0])) return false;
  Coefficients sum = loop.den;
  const std::size_t shift = sum.size() - loop.num.size();
  for (std::size_t i = 0; i < loop.num.size(); ++i) sum[shift + i] += loop.num[i];
  if (sum.back() == 0.0 || sum[0] == 0.0) return false;  // a root at 0, or one that ran off to infinity
  const auto at = [&](double w) {
    const Complex s(0, w);
    return evaluate(loop.den, s) + evaluate(loop.num, s) * std::exp(-s * loop.delay);
  };
  // each step is cut in half until the angle turns by less than a radian in it
  const auto turned = [&](auto&& self, double a, Complex fa, double b, Complex fb, int deep) -> double {
    const double turn = std::arg(fb / fa);
    if (std::abs(turn) < 1.0 || deep == 0) return turn;
    const double m = std::sqrt(a * b);
    const Complex fm = at(m);
    return self(self, a, fa, m, fm, deep - 1) + self(self, m, fm, b, fb, deep - 1);
  };
  const auto [low, high] = corners(loop);
  const auto [low2, high2] = corners(sum);
  const double from = std::min(low, low2) * 1e-3, to = std::max(high, high2) * 1e3;
  const double ratio = std::pow(10.0, 1.0 / 60.0);
  double w = from;
  Complex f = at(w);
  double angle = std::arg(f / Complex(sum.back(), 0.0));
  while (w < to) {
    const double next = w * ratio;
    const Complex g = at(next);
    angle += turned(turned, w, f, next, g, 30);
    w = next, f = g;
  }
  const double want = static_cast<double>(loop.den.size() - 1) * std::numbers::pi / 2.0;
  // a root on the right takes π off; an echo sways it by less than π/2
  return std::abs(angle - want) < std::numbers::pi / 2.0;
}

struct Margins {
  double crossover = 0.0;  // rad/s; 0: none
  double gain = kNone;  // dB; below 0 a gain that may fall
  double phase = kNone;  // degrees
};

// The smallest margins over all the loop's crossings.
Margins margins(const LoopPlant& loop) {
  const auto at = [&](double w) { return response(loop, w); };
  const auto root = [](auto&& f, double a, double b) {  // f changes sign between a and b
    const bool up = f(b) > 0;
    for (int i = 0; i < 60; ++i) {
      const double m = std::sqrt(a * b);
      ((f(m) > 0) == up ? b : a) = m;
    }
    return std::sqrt(a * b);
  };
  Margins out;
  const auto [low, high] = corners(loop);
  // a dead time goes on turning the phase: far enough for its first turns
  const double from = low * 1e-3, to = std::max(high * 1e2, loop.delay > 0 ? 20.0 / loop.delay : 0.0);
  const double ratio = std::pow(10.0, 1.0 / 200.0);
  double w = from;
  Complex v = at(w);
  while (w < to) {
    const double next = w * ratio;
    const Complex u = at(next);
    if ((std::abs(v) > 1) != (std::abs(u) > 1)) {
      const double wc = root([&](double x) { return std::abs(at(x)) - 1; }, w, next);
      const double phase = degrees(std::arg(-at(wc)));  // from −180°
      if (std::abs(phase) < std::abs(out.phase)) out.phase = phase, out.crossover = wc;
    }
    if (v.imag() * u.imag() < 0 && v.real() < 0 && u.real() < 0) {
      const double wp = root([&](double x) { return at(x).imag(); }, w, next);
      const double gain = -20.0 * std::log10(std::abs(at(wp)));
      if (std::abs(gain) < std::abs(out.gain)) out.gain = gain;
    }
    w = next, v = u;
  }
  // a loop that doesn't fall off at high frequency: its last crossing of −180° is out there
  if (loop.num.size() == loop.den.size() && (loop.delay > 0 || loop.num[0] / loop.den[0] < 0)) {
    const double gain = -20.0 * std::log10(std::abs(loop.num[0] / loop.den[0]));
    if (std::abs(gain) < std::abs(out.gain)) out.gain = gain;
  }
  return out;
}

// M's rows and columns scaled against each other by powers of 2, so one of a fast and a slow part keeps its digits:
// M becomes T⁻¹ M T, and T's diagonal is returned.
Eigen::VectorXd balance(Eigen::MatrixXd& m) {
  Eigen::VectorXd t = Eigen::VectorXd::Ones(m.rows());
  bool again = true;
  for (int pass = 0; again && pass < 100; ++pass) {
    again = false;
    for (Eigen::Index i = 0; i < m.rows(); ++i) {
      const double diagonal = std::abs(m(i, i));
      const double column = m.col(i).cwiseAbs().sum() - diagonal, row = m.row(i).cwiseAbs().sum() - diagonal;
      if (column == 0.0 && row == 0.0) continue;
      // one that nothing drives, or that drives nothing, can have any unit: the other side becomes 1
      const double by = std::exp2(std::round(column == 0.0 ? std::log2(row)
                                             : row == 0.0  ? -std::log2(column)
                                                           : 0.5 * std::log2(row / column)));
      if (by == 1.0) continue;
      m.col(i) *= by, m.row(i) /= by, t(i) *= by, again = true;
    }
  }
  return t;
}

// e^M by scaling and a Padé approximant.
Eigen::MatrixXd exponential(Eigen::MatrixXd m) {
  const Eigen::VectorXd t = balance(m);
  const double norm = m.cwiseAbs().colwise().sum().maxCoeff();
  const int squarings = norm > 0.5 ? static_cast<int>(std::ceil(std::log2(norm / 0.5))) : 0;
  const Eigen::MatrixXd x = m * std::exp2(-squarings), one = Eigen::MatrixXd::Identity(m.rows(), m.cols());
  const double c[] = {1.0, 0.5, 5.0 / 44, 1.0 / 66, 1.0 / 792, 1.0 / 15840, 1.0 / 665280};
  Eigen::MatrixXd power = one, num = one, den = one;
  for (int k = 1; k <= 6; ++k) {
    power = power * x;
    num += c[k] * power, den += (k % 2 ? -c[k] : c[k]) * power;
  }
  Eigen::MatrixXd out = den.partialPivLu().solve(num);
  for (int i = 0; i < squarings; ++i) out = out * out;
  return t.asDiagonal() * out * t.cwiseInverse().asDiagonal();
}

// ---- the loop in time ----

// The loop from rest, a sample every `h`: the set point jumps by `step` at once, and `load` comes on top of what the PID
// gives from sample `load_from` on. Between two samples the loop is linear (the PID within its limits, at one, or at one
// with its integral stopped), and taken exactly; with a dead time, what is measured is a straight line between samples.
class Simulation {
 public:
  // `w`: the loop's speed, the unit its time is counted in.
  Simulation(const LoopPlant& p, const PidGains& g, const PidSettings& pid, double w, double h, double step)
      : pid_(pid), w_(w), step_(step), pushes_(g.ki), clamps_(pid.anti_windup == "clamp") {
    h_ = h * w;
    if (p.delay > 0)
      lag_ = static_cast<std::size_t>(std::ceil(p.delay * w / h_ - 1e-9)), h_ = p.delay * w / static_cast<double>(lag_);
    n_ = static_cast<Eigen::Index>(p.den.size() - 1);
    // the plant in controllable canonical form, D its direct part
    Eigen::MatrixXd A = Eigen::MatrixXd::Zero(n_, n_);
    Eigen::VectorXd B = Eigen::VectorXd::Zero(n_);
    Eigen::RowVectorXd C = Eigen::RowVectorXd::Zero(n_);
    const auto scaled = [&](const Coefficients& c, Eigen::Index back) {  // the coefficient of s^back, by w^(back − n)
      const auto i = static_cast<Eigen::Index>(c.size()) - 1 - back;
      return i >= 0 ? c[static_cast<std::size_t>(i)] * std::pow(w, static_cast<double>(back - n_)) : 0.0;
    };
    const double D = scaled(p.num, n_);
    for (Eigen::Index i = 0; i < n_; ++i) {
      A(0, i) = -scaled(p.den, n_ - 1 - i), C(i) = scaled(p.num, n_ - 1 - i) + D * A(0, i);
      if (i > 0) A(i, i - 1) = 1.0;
    }
    if (n_ > 0) B(0) = 1.0;
    // z: the plant's states, the PID's integral and its filter's state, then what stays between two samples: the set
    // point, the load, the limit it is at, and what is measured with its slope
    const Eigen::Index integral = n_, filter = n_ + 1, set = n_ + 2, size = n_ + 7;
    load_ = n_ + 3, limit_ = n_ + 4, late_ = n_ + 5, slope_ = n_ + 6;
    z_ = Eigen::VectorXd::Zero(size), z_(set) = step;
    direct_ = D, y_ = Eigen::RowVectorXd::Zero(size);
    y_.head(n_) = C, y_(load_) = D;  // and D u
    const double n = g.kd == 0.0 ? 0.0 : pid.n > 0 ? pid.n : 100.0 * w;  // no filter: one that is not felt
    const double K = g.kp + g.kd * n;
    Eigen::RowVectorXd rest = Eigen::RowVectorXd::Zero(size);
    rest(integral) = 1.0, rest(filter) = -g.kd * n;
    for (std::size_t mode = 0; mode < 3; ++mode) {
      Eigen::RowVectorXd e = Eigen::RowVectorXd::Zero(size), u = e;
      e(set) = 1.0;
      if (lag_ > 0) e(late_) = -1.0;
      else e -= y_;
      const double through = lag_ > 0 ? 0.0 : D;  // of u in e, at once
      if (mode == kFree) u = (K * e + rest) / (1.0 + K * through);
      else u(limit_) = 1.0;
      e -= through * u;
      const Eigen::RowVectorXd raw = K * e + rest;
      Eigen::MatrixXd M = Eigen::MatrixXd::Zero(size, size);
      M.topLeftCorner(n_, n_) = A;
      M.topRows(n_) += B * u, M.col(load_).head(n_) += B;
      if (mode != kStopped) M.row(integral) = g.ki / w * e;
      if (mode == kAtLimit && pid.anti_windup == "back_calc") M.row(integral) += pid.kt / w * (u - raw);
      if (n > 0) M.row(filter) = n / w * e, M(filter, filter) -= n / w;
      M(late_, slope_) = 1.0;
      e_[mode] = e, u_[mode] = u, raw_[mode] = raw, move_[mode] = exponential(M * h_);
    }
  }

  // Goes on until sample `k`, or until the loop runs away.
  void run_to(std::size_t k, double load = 0.0, std::size_t load_from = std::numeric_limits<std::size_t>::max()) {
    if (after_.empty()) before_.push_back(0.0), sample(0);
    while (after_.size() <= k && !gone_) {
      const std::size_t at = after_.size() - 1;
      if (at == load_from) z_(load_) = load, after_.pop_back(), given_.pop_back(), sample(at);
      const std::size_t next = at + 1;
      if (lag_ > 0) z_(slope_) = ((next >= lag_ ? before_[next - lag_] : 0.0) - z_(late_)) / h_;
      z_ = (move_[mode_] * z_).eval();
      const std::size_t mode = pick();
      before_.push_back(y_.dot(z_) + direct_ * u_[mode].dot(z_));
      sample(next);
      gone_ = !(std::abs(after_.back()) < 1e3 * std::abs(step_));
    }
  }

  double h() const { return h_ / w_; }
  std::size_t samples() const { return after_.size(); }
  bool gone() const { return gone_; }
  // What is measured just before sample k and at it, and what the PID gives from there on.
  double before(std::size_t k) const { return k < lag_ ? 0.0 : before_[k - lag_]; }
  double at(std::size_t k) const { return k < lag_ ? 0.0 : after_[k - lag_]; }
  double given(std::size_t k) const { return given_[k]; }

 private:
  enum Mode : std::size_t { kFree, kAtLimit, kStopped };

  std::size_t pick() {
    const double u = u_[kFree].dot(z_);
    if (!pid_.limited() || (u >= pid_.u_min && u <= pid_.u_max)) return kFree;
    const double limit = u > pid_.u_max ? pid_.u_max : pid_.u_min;
    z_(limit_) = limit;
    return clamps_ && (raw_[kAtLimit].dot(z_) - limit) * pushes_ * e_[kAtLimit].dot(z_) > 0 ? kStopped : kAtLimit;
  }
  void sample(std::size_t k) {
    if (lag_ > 0) z_(late_) = k >= lag_ ? after_[k - lag_] : 0.0;
    mode_ = pick();
    given_.push_back(u_[mode_].dot(z_));
    after_.push_back(y_.dot(z_) + direct_ * given_.back());
  }

  PidSettings pid_;
  double w_, h_ = 0.0, step_, pushes_, direct_ = 0.0;
  bool clamps_, gone_ = false;
  std::size_t lag_ = 0, mode_ = kFree;
  Eigen::Index n_ = 0, load_ = 0, limit_ = 0, late_ = 0, slope_ = 0;
  Eigen::VectorXd z_;
  Eigen::RowVectorXd y_, e_[3], u_[3], raw_[3];
  Eigen::MatrixXd move_[3];
  std::vector<double> before_, after_, given_;  // the plant's output, its dead time not in it yet, and its input
};

// The end of the last sample more than 2 % of the step off it, looking at samples below `end`.
std::size_t settled_at(const Simulation& s, double step, std::size_t end) {
  std::size_t out = 0;
  for (std::size_t k = 0; k < end; ++k)
    if (std::max(std::abs(s.before(k) - step), std::abs(s.at(k) - step)) > 0.02 * std::abs(step)) out = k + 1;
  return out;
}

// How long the loop takes to settle; 0 when it doesn't in `most` s.
double settles_in(const LoopPlant& p, const PidGains& g, const PidSettings& pid, double w, double step, double most) {
  Simulation s(p, g, pid, w, std::max(0.01 / w, most / 2e4), step);
  const auto end = static_cast<std::size_t>(most / s.h());
  for (std::size_t k = 1500;; k *= 2) {
    k = std::min(k, end);
    s.run_to(k);
    if (s.gone()) return 0.0;
    const std::size_t last = settled_at(s, step, s.samples());
    if (last < s.samples() && (3 * last <= k || k == end)) return static_cast<double>(last) * s.h();
    if (k == end) return 0.0;
  }
}

// The loop with these gains, its numbers and its answer at the times `out.t`.
PidLoop loop_with(const LoopPlant& p, const PidGains& g, const PidSettings& pid, double w, const PidTuning& out) {
  PidLoop loop{.gains = g};
  LoopNumbers& n = loop.numbers;
  n.crossover = n.gain_margin = n.phase_margin = n.rise_time = n.overshoot = n.settling_time = n.drop = kNone;
  const bool off = g.kp == 0.0 && g.ki == 0.0 && g.kd == 0.0;
  const LoopPlant around = loop_of(p, g, pid.n);
  n.stable = !off && stable(around);
  const double until = out.t.back();
  Simulation s(p, g, pid, w, std::max(0.01 / w, until / 2e4), out.step);
  const auto from = static_cast<std::size_t>(std::llround(out.load_at / s.h()));
  s.run_to(static_cast<std::size_t>(std::ceil(until / s.h())) + 1, out.load, from);
  for (const double t : out.t) {
    const double k = t / s.h();
    const auto i = static_cast<std::size_t>(k);
    if (i + 1 >= s.samples()) break;
    const double part = k - static_cast<double>(i);
    loop.y.push_back(s.at(i) + part * (s.before(i + 1) - s.at(i)));
    loop.u.push_back(s.given(i) + part * (s.given(i + 1) - s.given(i)));
  }
  if (!n.stable) return loop;
  const Margins m = margins(around);
  if (m.crossover > 0) n.crossover = m.crossover;
  n.gain_margin = m.gain, n.phase_margin = m.phase;
  const std::size_t end = std::min(from, s.samples());
  double top = 0.0;
  for (std::size_t k = 0; k < end; ++k) {
    const double before = s.before(k) / out.step, at = s.at(k) / out.step;
    if (n.rise_time == kNone && std::max(before, at) >= 0.9) {
      const double last = k > 0 ? s.at(k - 1) / out.step : 0.0;
      n.rise_time =
          (static_cast<double>(k) - (before >= 0.9 && k > 0 ? (before - 0.9) / (before - last) : 0.0)) * s.h();
    }
    top = std::max({top, before, at});
  }
  n.overshoot = std::max(0.0, top - 1.0) * 100.0;
  if (const std::size_t last = settled_at(s, out.step, end); last < end)
    n.settling_time = static_cast<double>(last) * s.h();
  if (end < s.samples()) {
    n.drop = 0.0;
    for (std::size_t k = end; k < s.samples(); ++k)
      n.drop = std::max(n.drop, (s.before(end) - s.at(k)) * (out.step < 0 ? -1.0 : 1.0));
  }
  return loop;
}

// A number a person would pick, not above `v` (or not below it), of its sign.
double round_number(double v, bool up = false) {
  const double size = std::abs(v), power = std::pow(10.0, std::floor(std::log10(size)));
  double out = up ? 10.0 : 1.0;
  for (const double k : {1.0, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 8.0}) {
    if (up && k * power >= size * (1.0 - 1e-9)) {
      out = k;
      break;
    }
    if (!up && k * power <= size * (1.0 + 1e-9)) out = k;
  }
  // a power below 1 as a division, so 0.3 is 0.3
  const double made = power < 1.0 ? out / std::round(1.0 / power) : out * power;
  return v < 0 ? -made : made;
}

// ---- the gains ----

// Which way the plant answers: its gain at low frequency, or at high for one that runs away.
double sign_of(const LoopPlant& plant) {
  const auto last = [](const Coefficients& p) {
    return *std::find_if(p.rbegin(), p.rend(), [](double c) { return c != 0.0; });
  };
  return (last(plant.den) > 0 ? last(plant.num) : plant.num[0]) < 0 ? -1.0 : 1.0;
}

bool all_of_sign(const PidGains& g, double sign) { return g.kp * sign >= 0 && g.ki * sign >= 0 && g.kd * sign >= 0; }

// The gains that give C(jw) = kp + kd a + j (kd b − ki/w) the size 1/|P(jw)| and the angle `turn` (rad), against the sign
// of the plant; a + j b is what the derivative's filter leaves of jw. `share`: a PID's ki kd / kp².
PidGains gains_turning(const LoopPlant& plant, PidKind kind, double n, double share, double w, double turn) {
  const Complex c = std::polar(sign_of(plant) / std::abs(response(plant, w)), turn);
  const double x = c.real(), y = c.imag();
  if (kind == PidKind::PI) return {x, -y * w, 0.0};
  const double left = n > 0 ? n * n / (n * n + w * w) : 1.0, a = n > 0 ? left * w * w / n : 0.0, b = left * w;
  if (kind == PidKind::PD) return {x - y / b * a, 0.0, y / b};
  // share kp² = ki kd: (w b − share a²) kd² + (2 share x a − w y) kd − share x² = 0, the root of kp's sign
  const double r = std::min(share, 0.9 / (1.0 - left + 1e-12));  // past this the filter leaves no such root
  const double p = w * b - r * a * a, q = 0.5 * w * y - r * x * a, root = std::sqrt(q * q + p * r * x * x);
  const double kd = x > 0 ? (q + root) / p : (q - root) / p;
  return {x - kd * a, w * (kd * b - y), kd};
}

double turn_for(const LoopPlant& plant, double phase_margin, double w) {
  return std::arg(std::polar(sign_of(plant), radians(phase_margin - 180.0)) / response(plant, w));
}
PidGains gains_at(const LoopPlant& plant, const PidAsk& ask, double n, double share, double w) {
  return gains_turning(plant, ask.kind, n, share, w, turn_for(plant, ask.phase_margin, w));
}

// The same for a speed and a margin somebody chose, that such a controller may not reach: a PI can't add phase, a PD
// can't take it. Then the nearest margin that it reaches with no gain against the plant.
PidGains gains_near(const LoopPlant& plant, const PidAsk& ask, double n, double share, double w) {
  const double sign = sign_of(plant), asked = turn_for(plant, ask.phase_margin, w);
  const auto at = [&](double turn) { return gains_turning(plant, ask.kind, n, share, w, turn); };
  if (all_of_sign(at(asked), sign)) return at(asked);
  double in = 0.0, out = asked;  // kp alone turns by nothing
  for (int i = 0; i < 50; ++i) {
    const double m = 0.5 * (in + out);
    (all_of_sign(at(m), sign) ? in : out) = m;
  }
  return at(in);
}

// The first frequency where the plant's phase, followed from its integrators' −90° each, has fallen to `to`; none when it
// never does, or is there from the start.
std::optional<double> phase_falls_to(const LoopPlant& plant, double to) {
  const auto roots_at_0 = [](const Coefficients& p) {
    std::size_t k = 0;
    while (k + 1 < p.size() && p[p.size() - 1 - k] == 0.0) ++k;
    return static_cast<double>(k);
  };
  const auto [low, high] = corners(plant);
  const double last = std::max(high * 1e3, plant.delay > 0 ? 10.0 / plant.delay : 0.0);
  const double ratio = std::pow(10.0, 1.0 / 200.0);
  double w = plant.delay > 0 ? std::min(low * 1e-3, 1e-3 / plant.delay) : low * 1e-3;
  Complex v = response(plant, w);
  const double start = -90.0 * (roots_at_0(plant.den) - roots_at_0(plant.num));
  double phase = start + degrees(std::arg(sign_of(plant) * v / std::polar(1.0, radians(start))));
  if (phase <= to) return std::nullopt;
  while (w < last) {
    const Complex u = response(plant, w * ratio);
    const double next = phase + degrees(std::arg(u / v));
    if (next <= to) {  // between w and w ratio
      double a = w, b = w * ratio;
      for (int i = 0; i < 50; ++i) {
        const double m = std::sqrt(a * b);
        (phase + degrees(std::arg(response(plant, m) / v)) <= to ? b : a) = m;
      }
      return b;
    }
    w *= ratio, phase = next, v = u;
  }
  return std::nullopt;
}

// Stable, the gains of the plant's sign, 6 dB of gain margin, and w its crossover: past a light resonance a loop may
// cross 1 again, with less phase margin.
bool good(const LoopPlant& plant, double n, const PidGains& g, double w) {
  if (!all_of_sign(g, sign_of(plant))) return false;
  const LoopPlant loop = loop_of(plant, g, n);
  if (!stable(loop)) return false;
  const Margins m = margins(loop);
  return std::abs(m.gain) >= 6.0 && std::abs(m.crossover / w - 1.0) < 1e-6;
}

// The crossover when none is asked for: where the plant's phase has fallen to −135° for a PID, to 20° short of the margin
// for a PI and 30° past it for a PD; for a plant that never gets there (one lag), three times that lag's corner, −72°
// (not for a PD); for one without a speed of its own (an integrator), the loop's now. Then lower, 5 % at a time, until the
// loop is good.
std::optional<double> own_crossover(const LoopPlant& plant, const PidAsk& ask, double n, double share, double now) {
  const double margin = ask.phase_margin - 180.0;
  const double falls = ask.kind == PidKind::PID ? -135.0 : ask.kind == PidKind::PI ? margin + 20.0 : margin - 30.0;
  std::optional<double> w = phase_falls_to(plant, falls);
  if (!w && ask.kind != PidKind::PD) w = phase_falls_to(plant, -degrees(std::atan(3.0)));
  if (!w && now > 0 && now < kNone) w = now;
  if (!w) return std::nullopt;
  for (int i = 0; i < 150; ++i, *w *= 0.95)
    if (good(plant, n, gains_at(plant, ask, n, share, *w), *w)) return w;
  return std::nullopt;
}

const char* name_of(PidKind kind) { return kind == PidKind::PI ? "PI" : kind == PidKind::PD ? "PD" : "PID"; }

}  // namespace

LoopPlant loop_plant(const std::vector<LoopBlock>& blocks, const std::map<PortRef, PortRef>& wires,
                     const std::vector<PortRef>& driven, const PortRef& error) {
  // Every block's model in one: x' = A x + B v, w = C x + D v over all channels; the wires and the PID, v = M w + E u,
  // and what goes into its error, y = P w, close it: w = F (C x + D E u), F = (I − D M)⁻¹.
  struct Part {
    const LoopBlock* b;
    Eigen::Index x0, v0, w0;
  };
  std::vector<Part> parts;
  std::map<std::pair<PortRef, std::size_t>, Eigen::Index> output;  // an output's channel → its place in w
  Eigen::Index nx = 0, nv = 0, nw = 0;
  for (const auto& b : blocks) {
    parts.push_back({&b, nx, nv, nw});
    for (const auto& name : b.model.outputs) {
      const auto [port, k] = channel(name);
      output[{{b.id, port}, k}] = nw++;
    }
    nx += static_cast<Eigen::Index>(b.model.states), nv += static_cast<Eigen::Index>(b.model.inputs.size());
  }
  using Eigen::MatrixXd;
  MatrixXd A = MatrixXd::Zero(nx, nx), B = MatrixXd::Zero(nx, nv), C = MatrixXd::Zero(nw, nx);
  MatrixXd D = MatrixXd::Zero(nw, nv), M = MatrixXd::Zero(nv, nw), E = MatrixXd::Zero(nv, 1), P = MatrixXd::Zero(1, nw);
  for (const auto& p : parts) {
    const LinearModel& m = p.b->model;
    const std::size_t n = m.states, mi = m.inputs.size(), mo = m.outputs.size();
    const auto put = [](MatrixXd& to, Eigen::Index r0, Eigen::Index c0, const std::vector<double>& from,
                        std::size_t rows, std::size_t cols) {
      for (std::size_t r = 0; r < rows; ++r)
        for (std::size_t c = 0; c < cols; ++c)
          to(r0 + static_cast<Eigen::Index>(r), c0 + static_cast<Eigen::Index>(c)) = from[r * cols + c];
    };
    put(A, p.x0, p.x0, m.A, n, n), put(B, p.x0, p.v0, m.B, n, mi);
    put(C, p.w0, p.x0, m.C, mo, n), put(D, p.w0, p.v0, m.D, mo, mi);
    for (std::size_t c = 0; c < mi; ++c) {
      const auto [port, k] = channel(m.inputs[c]);
      const Eigen::Index v = p.v0 + static_cast<Eigen::Index>(c);
      if (std::ranges::find(driven, PortRef{p.b->id, port}) != driven.end() && k == 0) E(v, 0) = 1.0;
      const auto wire = wires.find({p.b->id, port});
      if (wire == wires.end()) continue;
      if (const auto from = output.find({wire->second, k}); from != output.end()) M(v, from->second) = 1.0;
    }
  }
  const auto read = output.find({error, 0});
  if (read == output.end()) throw LoopError(error.first, "it gives the PID no number");
  P(0, read->second) = 1.0;
  const double delay = dead_time(blocks, wires, driven, error);
  const Eigen::FullPivLU<MatrixXd> closing(MatrixXd::Identity(nw, nw) - D * M);
  if (nw > 0 && !closing.isInvertible())
    throw LoopError(error.first, "the loop has an algebraic loop in it: one with no lag, integrator or delay");
  const MatrixXd FC = closing.solve(C), FDE = closing.solve(D * E);
  A += B * M * FC;
  const MatrixXd b = B * (M * FDE + E), c = -P * FC;
  const double d = -(P * FDE)(0, 0);
  // num/den by Faddeev and LeVerrier: den = det(sI − A), num = c adj(sI − A) b + d den. Time in units of A's size, so the
  // coefficients stay near 1; a sum that cancels is 0, so an integrator stays one and num keeps its degree.
  const double unit = nx > 0 && A.norm() > 0 ? A.norm() / std::sqrt(static_cast<double>(nx)) : 1.0;
  const MatrixXd scaled = A / unit;
  const auto n = static_cast<std::size_t>(nx);
  Coefficients num(n + 1, 0.0), den(n + 1, 0.0);
  den[0] = 1.0;
  MatrixXd N = MatrixXd::Identity(nx, nx);
  double size = 1.0;
  for (std::size_t k = 0; k < n; ++k) {
    size *= unit;
    num[k + 1] = product(product(c, N), b)(0, 0) * size / unit;  // c N b multiplies s^(n−1−k)
    const MatrixXd AN = product(scaled, N);
    Sum trace;
    for (Eigen::Index i = 0; i < nx; ++i) trace.add(AN(i, i));
    const double coefficient = -trace.value() / static_cast<double>(k + 1);
    den[k + 1] = coefficient * size;
    for (Eigen::Index r = 0; r < nx; ++r)
      for (Eigen::Index j = 0; j < nx; ++j) {
        Sum s;
        s.add(AN(r, j));
        if (r == j) s.add(coefficient);
        N(r, j) = s.value();
      }
  }
  for (std::size_t i = 0; i <= n; ++i) {
    Sum s;
    s.add(num[i]), s.add(d * den[i]);
    num[i] = s.value();
  }
  return fraction(std::move(num), std::move(den), delay);
}

PidTuning tune_pid(const LoopPlant& plant, const std::optional<PidGains>& now, const PidSettings& pid,
                   const PidAsk& ask) {
  if (!(ask.phase_margin > 0 && ask.phase_margin < 180))
    throw std::invalid_argument("the phase margin must be between 0 and 180 degrees");
  if (ask.crossover && !(*ask.crossover > 0 && *ask.crossover < kNone))
    throw std::invalid_argument("the crossover must be more than 0 rad/s");
  if (plant.num.size() == 1 && plant.num[0] == 0.0)
    throw std::invalid_argument("what the PID drives has no effect on its error");
  const bool improper = pid.n <= 0 && plant.num.size() >= plant.den.size();
  if (improper && now && now->kd != 0)
    throw std::invalid_argument("this plant answers at once, so the PID's derivative needs a filter: set n above 0");

  PidTuning out;
  const LoopPlant loop_now = now ? loop_of(plant, *now, pid.n) : LoopPlant{};
  const bool on = now && (now->kp != 0 || now->ki != 0 || now->kd != 0), stable_now = on && stable(loop_now);
  const double speed_now = on ? margins(loop_now).crossover : 0.0;
  double share = 0.25;
  if (stable_now && now->kp != 0 && now->ki * now->kd > 0) share = now->ki / now->kp * (now->kd / now->kp);

  std::optional<double> w = ask.crossover;
  std::optional<PidGains> tuned;
  if (improper && ask.kind != PidKind::PI) {
    out.why = std::string("This plant answers at once, so a ") + name_of(ask.kind) +
              " needs a filter on its derivative: set n above 0, or take a PI.";
  } else if (!w && !(w = own_crossover(plant, ask, pid.n, share, speed_now))) {
    out.why = std::string("No ") + name_of(ask.kind) + " was found that makes a good loop with " +
              number_text(ask.phase_margin, 3) + "° of phase margin. Try " +
              (ask.kind == PidKind::PID ? "less phase margin" : "a PID") + ", or say how fast the loop should be.";
  } else {
    tuned = gains_near(plant, ask, pid.n, share, *w);
  }

  // The jump asked for, else half of what the limits can hold; the load a tenth of the limits' range, and never more than
  // half of what they leave, else half of what the PID gives to hold the jump. All from the plant and the limits, so the
  // picture keeps its scale while the gains change.
  const bool holds = plant.den.back() != 0.0 && plant.num.back() != 0.0;  // a jump takes a steady output
  const double gain = holds ? plant.num.back() / plant.den.back() : 0.0, sign = sign_of(plant);
  out.step = ask.step.value_or(0.0);
  if (out.step == 0.0 || !std::isfinite(out.step)) {
    const double most = !pid.limited() || !holds ? 0.0 : gain * (gain > 0 ? pid.u_max : pid.u_min) / 2.0;
    out.step = most > 0 ? round_number(most) : 1.0;
  }
  const double up = out.step < 0 ? -sign : sign;  // which way the PID goes to answer the jump, and the load
  const double held = holds ? out.step / gain : 0.0;
  const double low = corners(plant).first;
  double load = std::abs(held != 0.0 ? held : out.step / std::abs(response(plant, low))) / 2.0;
  if (pid.limited()) {
    load = (pid.u_max - pid.u_min) / 10.0;
    const double left = up > 0 ? pid.u_max - held : held - pid.u_min;
    if (left > 0) load = std::min(load, left / 2.0);
  }
  out.load = -up * round_number(load);

  // The time: until the new loop has settled, or the one now when it takes up to 4 times as long; then as long again with
  // the load. A round number, so it doesn't change with every little change of the gains.
  const double speed = w ? *w : speed_now > 0 ? speed_now : low, fine_now = std::max(speed_now, speed);
  double settled = tuned ? settles_in(plant, *tuned, pid, speed, out.step, 100.0 / speed) : 0.0;
  if (stable_now) {
    const double most = settled > 0 ? 4.0 * settled : 100.0 / speed;
    settled = std::max(settled, settles_in(plant, *now, pid, fine_now, out.step, most));
  }
  out.load_at = round_number(1.15 * (settled > 0 ? settled : 10.0 / speed), true);
  constexpr int kPoints = 300;
  for (int k = 0; k <= kPoints; ++k) out.t.push_back(2.0 * out.load_at * k / kPoints);
  if (now) out.now = loop_with(plant, *now, pid, fine_now, out);
  if (tuned) out.tuned = loop_with(plant, *tuned, pid, speed, out);
  return out;
}

}  // namespace paperboat::toolkit
