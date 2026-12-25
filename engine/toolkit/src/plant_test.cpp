// The model is b(s)/a(s) e^(−s L), of at most three lags. For given a and L the record is linear in all the rest: b, where
// the plant stood at the start, and what it takes to stand still. So those come from least squares, and only a and L are
// searched (variable projection), by Levenberg and Marquardt's method from a few starts.

#include "paperboat/toolkit/plant_test.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <ranges>
#include <stdexcept>

#include <Eigen/Core>
#include <Eigen/QR>

#include "exponential.hpp"

namespace paperboat::toolkit {
namespace {

// Values over time and their integral, so a mean over any stretch is exact: `lines`, straight between them; otherwise each
// holds until the next.
struct Curve {
  std::vector<double> t = {}, v = {}, sums = {};
  bool lines = false;

  void add(double at, double value) {
    if (t.empty()) sums.push_back(0.0);
    else sums.push_back(sums.back() + (at - t.back()) * (lines ? 0.5 * (v.back() + value) : v.back()));
    t.push_back(at), v.push_back(value);
  }
  // From the first time to `at`; as the first value before it, as the last one after the end.
  double integral(double at) const {
    if (at <= t.front()) return (at - t.front()) * v.front();
    const auto i = static_cast<std::size_t>(std::ranges::upper_bound(t, at) - t.begin()) - 1;
    const double by = at - t[i];
    const double slope = lines && i + 1 < t.size() ? (v[i + 1] - v[i]) / (t[i + 1] - t[i]) : 0.0;
    return sums[i] + by * (v[i] + 0.5 * slope * by);
  }
};

// The record on a grid of equal steps h, time in units of the swing's 1/w.
struct Grid {
  double h = 0.0;
  Eigen::VectorXd y;  // at the ends of the steps, from the start on
  const Curve* u = nullptr;
};

Grid grid_of(const Curve& y, const Curve& u, Eigen::Index cells) {
  Grid g{.h = y.t.back() / static_cast<double>(cells), .y = Eigen::VectorXd(cells + 1), .u = &u};
  for (Eigen::Index k = 0; k <= cells; ++k) {
    const double at = static_cast<double>(k) * g.h, by = std::min({0.5 * g.h, at, y.t.back() - at});
    // a mean around it, for less noise; at the two ends there is nothing on the other side
    g.y(k) = by > 1e-6 * g.h ? (y.integral(at + by) - y.integral(at - by)) / (2.0 * by)
             : k == 0        ? y.v.front()
                             : y.v.back();
  }
  return g;
}

struct Shape {
  std::size_t lags = 1;
  bool integrates = false, zero = false;
};

struct Model {
  Shape shape;
  Eigen::VectorXd a;  // s^n + a[0] s^(n−1) + … (without the last when it integrates), then the dead time
  Eigen::VectorXd linear;  // b's coefficients first
  double error = std::numeric_limits<double>::infinity();  // rms, of y's own
};

// What is left of y when the linear part fits it best.
Eigen::VectorXd left_over(const Grid& g, const Shape& shape, const Eigen::VectorXd& at, Eigen::VectorXd* linear) {
  const auto n = static_cast<Eigen::Index>(shape.lags);
  Eigen::MatrixXd A = Eigen::MatrixXd::Zero(n, n);
  for (Eigen::Index i = 0; i < n - (shape.integrates ? 1 : 0); ++i) A(0, i) = -at(i);
  for (Eigen::Index i = 1; i < n; ++i) A(i, i - 1) = 1.0;
  Eigen::MatrixXd M = Eigen::MatrixXd::Zero(n + 1, n + 1);
  M.topLeftCorner(n, n) = A * g.h, M(0, n) = g.h;
  const Eigen::MatrixXd E = exponential(M);
  const Eigen::MatrixXd F = E.topLeftCorner(n, n);
  const Eigen::VectorXd G = E.col(n).head(n);
  // columns: the answer to u (and its slope), to a constant, and to each state at the start
  const Eigen::Index zeros = shape.zero ? 1 : 0, columns = 1 + zeros + 1 + n, cells = g.y.size() - 1;
  Eigen::MatrixXd X = Eigen::MatrixXd::Zero(cells + 1, columns);
  Eigen::VectorXd x = Eigen::VectorXd::Zero(n), one = x;
  Eigen::MatrixXd free = Eigen::MatrixXd::Identity(n, n);
  const double late = at(at.size() - 1);
  double before = g.u->integral(-late);
  for (Eigen::Index k = 0; k <= cells; ++k) {
    X(k, 0) = x(n - 1);
    if (shape.zero) X(k, 1) = x(n - 2);
    X(k, 1 + zeros) = shape.integrates ? one(n - 1) : 1.0;
    X.row(k).tail(n) = free.row(n - 1);
    const double after = g.u->integral(static_cast<double>(k + 1) * g.h - late), u = (after - before) / g.h;
    before = after;
    x = (F * x + G * u).eval(), one = (F * one + G).eval(), free = (F * free).eval();
  }
  // each column to the size 1, so none is lost to the others
  Eigen::VectorXd size = X.colwise().norm();
  for (double& s : size) s = s > 0 && std::isfinite(s) ? s : 1.0;
  const Eigen::MatrixXd scaled = X * size.cwiseInverse().asDiagonal();
  if (!scaled.allFinite()) return Eigen::VectorXd::Constant(cells + 1, 1e6);
  const Eigen::VectorXd fitted = scaled.colPivHouseholderQr().solve(g.y);
  if (linear) *linear = fitted.cwiseQuotient(size);
  return g.y - scaled * fitted;
}

double rms(const Eigen::VectorXd& v) { return std::sqrt(v.squaredNorm() / static_cast<double>(v.size())); }

// Up to `rounds` steps, or until one makes the error less than `enough` smaller.
Model searched(const Grid& g, const Shape& shape, Eigen::VectorXd at, int rounds, double enough) {
  const Eigen::Index m = at.size();
  const auto allowed = [&](Eigen::VectorXd v) {
    v(m - 1) = std::max(v(m - 1), 0.0);
    return v;
  };
  at = allowed(at);
  Eigen::VectorXd r = left_over(g, shape, at, nullptr);
  double error = r.squaredNorm(), lambda = 1e-2;
  for (int round = 0; round < rounds; ++round) {
    Eigen::MatrixXd J(r.size(), m);
    for (Eigen::Index i = 0; i < m; ++i) {
      Eigen::VectorXd moved = at;
      const double by = 1e-4 * std::max(0.1, std::abs(at(i)));
      moved(i) += by;
      J.col(i) = (left_over(g, shape, moved, nullptr) - r) / by;
    }
    const Eigen::MatrixXd H = J.transpose() * J;
    const Eigen::VectorXd slope = J.transpose() * r;
    bool better = false;
    for (int attempt = 0; attempt < 8 && !better; ++attempt) {
      Eigen::MatrixXd damped = H;
      damped.diagonal() += lambda * H.diagonal() + Eigen::VectorXd::Constant(m, 1e-12);
      const Eigen::VectorXd next = allowed(at - damped.ldlt().solve(slope));
      const Eigen::VectorXd rest = left_over(g, shape, next, nullptr);
      if (const double e = rest.squaredNorm(); e < error) {
        better = true;
        const bool done = error - e < enough * error;
        at = next, r = rest, error = e, lambda = std::max(lambda * 0.2, 1e-9);
        if (done) round = rounds;
      } else {
        lambda *= 5;
      }
    }
    if (!better) break;
  }
  Model out{.shape = shape, .a = at, .linear = {}};
  out.error = rms(left_over(g, shape, at, &out.linear)) / std::sqrt((g.y.array() - g.y.mean()).square().mean());
  return out;
}

Eigen::VectorXd start(std::initializer_list<double> v) {
  Eigen::VectorXd out(static_cast<Eigen::Index>(v.size()));
  std::ranges::copy(v, out.begin());
  return out;
}

}  // namespace

std::optional<PlantFit> fit_plant(const PlantRecord& record, double period) {
  if (record.t.size() < 20 || record.u.empty() || !(period > 0)) return std::nullopt;
  const auto number = [](double v) { return std::isfinite(v); };
  if (!std::ranges::all_of(record.y, number) || !std::ranges::all_of(std::views::values(record.u), number))
    return std::nullopt;
  const double w = 2.0 * 3.14159265358979323846 / period, from = record.t.front();
  Curve y{.lines = true}, u;
  for (std::size_t i = 0; i < record.t.size(); ++i) y.add((record.t[i] - from) * w, record.y[i]);
  double most = 0.0;
  for (const auto& [t, v] : record.u) {
    u.add((t - from) * w, v - record.u.front().second);
    most = std::max(most, std::abs(u.v.back()));
  }
  if (!(most > 0)) return std::nullopt;
  const Grid coarse = grid_of(y, u, 300), fine = grid_of(y, u, 1000);
  // it has to move by more than its last digits, and its squares have to be numbers
  const double moved = (fine.y.array() - fine.y.mean()).matrix().squaredNorm();
  if (!(std::sqrt(moved) > 1e-9 * fine.y.cwiseAbs().maxCoeff()) || !std::isfinite(moved)) return std::nullopt;

  // The simplest that is as good as the best: a more complicated one always takes a little more of the noise away. One
  // that leaves `kNothing` is as good as any.
  constexpr double kNothing = 3e-3;
  std::vector<Model> best;  // of each shape, the simple ones first
  bool more = true;
  const auto keep = [&](const Shape& shape, const std::vector<Eigen::VectorXd>& starts) {
    Model out;
    for (const auto& start : starts)
      if (Model m = searched(coarse, shape, start, 4, 1e-2); m.error < out.error) out = std::move(m);
    more = out.a.size() > 0;  // else no start gives numbers: the shapes after it would start from this one
    if (more) best.push_back(searched(coarse, shape, out.a, 40, 1e-4));
  };
  // One more lag, a fast or a slow one, takes the place of some of the dead time: (s + pole) times what was found.
  const auto with_another = [&](std::size_t simpler) {
    std::vector<Eigen::VectorXd> out;
    const Eigen::VectorXd& was = best[simpler].a;
    const Eigen::Index k = was.size() - 1;  // the coefficients; the dead time comes after them
    for (const double pole : {0.5, 2.0, 8.0})
      for (const double rest : {1.0, 0.3}) {
        Eigen::VectorXd a = Eigen::VectorXd::Zero(k + 2);
        a.head(k) = was.head(k), a(0) += pole;
        for (Eigen::Index i = 0; i < k; ++i) a(i + 1) += pole * was(i);
        a(k + 1) = rest * was(k);
        out.push_back(a);
      }
    return out;
  };
  // times are in 1/w: a quarter of a period is 1.6
  const std::vector<std::function<void()>> shapes = {
      [&] { keep({.lags = 1, .integrates = true}, {start({0.0}), start({0.5}), start({1.5})}); },
      [&] { keep({.lags = 1}, {start({0.3, 0.0}), start({0.3, 0.5}), start({0.3, 1.5}), start({3.0, 1.0})}); },
      [&] { keep({.lags = 2, .integrates = true}, with_another(0)); },
      [&] { keep({.lags = 2}, with_another(1)); },
      [&] { keep({.lags = 2, .zero = true}, with_another(1)); },
      [&] { keep({.lags = 3, .integrates = true}, with_another(2)); },
      [&] { keep({.lags = 3}, with_another(3)); },
  };
  for (const auto& next : shapes)
    if (more && (best.empty() || best.back().error > kNothing)) next();
  if (best.empty()) return std::nullopt;
  double least = std::numeric_limits<double>::infinity();
  for (const Model& m : best) least = std::min(least, m.error);
  const Model& simple =
      *std::ranges::find_if(best, [&](const Model& m) { return m.error <= std::hypot(1.1 * least, kNothing); });
  const Model found = searched(fine, simple.shape, simple.a, 20, 1e-5);

  // back to seconds; a dead time that is shorter than the steps it was measured in is none
  double late = found.a(found.a.size() - 1) / w;
  if (late < (record.t.back() - from) / static_cast<double>(std::min<std::size_t>(record.t.size() - 1, 1000)))
    late = 0.0;
  PlantFit out{.plant = {.num = {}, .den = {1.0}, .delay = late}, .fit = 100.0 * std::max(0.0, 1.0 - found.error)};
  double scale = 1.0;
  for (std::size_t k = 0; k < found.shape.lags; ++k) {
    scale *= w;
    const bool last = found.shape.integrates && k + 1 == found.shape.lags;
    out.plant.den.push_back(last ? 0.0 : found.a(static_cast<Eigen::Index>(k)) * scale);
  }
  if (found.shape.zero) out.plant.num.push_back(found.linear(1) * scale / w);
  out.plant.num.push_back(found.linear(0) * scale);
  return out;
}

// ---- the swing ----

SwingTest::SwingTest(const Settings& settings) : set_(settings), u_(settings.held) {
  up_ = down_ = settings.push;
  if (settings.u_min < settings.u_max) {
    up_ = std::min(up_, settings.u_max - settings.held), down_ = std::min(down_, settings.held - settings.u_min);
    if (!(std::min(up_, down_) >= 0.2 * settings.push))
      throw std::invalid_argument("its output is at its limit, so it has no room to swing");
  }
}

// The first push has done enough: the plant moves clearly slower than it did at its fastest, or it has come far.
bool SwingTest::answered(double t, double away) {
  moved_.push_back((moved_.empty() ? 0.0 : moved_.back()) + away);
  const std::size_t n = moved_.size(), sixth = n / 6;
  if (sixth < 2) return false;
  const auto mean = [&](std::size_t from) {  // of the sixth from there on
    return (moved_[from + sixth] - moved_[from]) / static_cast<double>(sixth);
  };
  const double long_ago = t - *pushed_, speed = (mean(n - 1 - sixth) - mean(n - 1 - 2 * sixth)) * 6.0 / long_ago;
  if (away <= -0.4 * set_.band) return set_.sign = -set_.sign, true;  // it goes the other way
  if (away >= 0.4 * set_.band) return true;
  // what the noise alone would make of `speed`: a tenth of it or less, or it says nothing yet
  const double doubt =
      std::max(noise_, 1e-9 * set_.band) * std::sqrt(2.0 / static_cast<double>(sixth)) * 6.0 / long_ago;
  if (speed > 10.0 * doubt) steepest_ = std::max(steepest_, speed);
  return steepest_ > 10.0 * doubt && speed < 0.6 * steepest_;
}

double SwingTest::step(double t, double measured, double given) {
  constexpr std::size_t kQuiet = 20;  // samples before the first push, for the noise and where it stands
  if (state_ != State::Running) return u_;
  record_.t.push_back(t), record_.y.push_back(measured);
  if (record_.u.empty() || record_.u.back().second != given) record_.u.emplace_back(t, given);
  const auto push = [&](bool rising) { return rising_ = rising, u_ = set_.held + (rising ? up_ : -down_); };
  if (!pushed_) {
    if (record_.t.size() < kQuiet) return u_;
    double squares = 0.0;
    for (std::size_t i = 0; i < kQuiet; ++i) {
      around_ += record_.y[i] / static_cast<double>(kQuiet);
      if (i < 2) continue;
      const double bend = record_.y[i] - 2.0 * record_.y[i - 1] + record_.y[i - 2];
      squares += bend * bend;
    }
    noise_ = std::sqrt(squares / (6.0 * static_cast<double>(kQuiet - 2)));
    pushed_ = last_turn_ = t, high_ = low_ = measured, first_up_ = up_ >= down_;
    return push(first_up_);
  }
  high_ = std::max(high_, measured), low_ = std::min(low_, measured);
  if (!(std::abs(measured - around_) <= set_.band)) return state_ = State::LeftBand, u_ = set_.held;
  const double away = (rising_ ? set_.sign : -set_.sign) * (measured - around_);
  const double pushed = rising_ ? up_ : down_;
  if (turn_at_ == 0.0) {
    if (!answered(t, away)) return u_;
    turn_at_ = std::abs(away) / pushed;
  } else if (away < turn_at_ * pushed) {
    return u_;
  }
  if (rising_ != first_up_) {  // it goes the way of the first push again: a period is over
    ++periods_, period_ = t - *last_turn_, last_turn_ = t;
    swing_ = 0.5 * (high_ - low_), high_ = low_ = measured;
    if (periods_ == kPeriods) return state_ = State::Done, u_ = set_.held;
    // it comes close to the end of its band: a smaller push from here on
    if (const double most = 0.6 * set_.band; swing_ > most) up_ *= most / swing_, down_ *= most / swing_;
  }
  return push(!rising_);
}

}  // namespace paperboat::toolkit
