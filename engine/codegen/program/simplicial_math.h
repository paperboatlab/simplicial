// GPL-3.0-only, as Simplicial. Additional permission under section 7 of the GNU GPL version 3: what Simplicial writes
// for a board, this file included, may be used, changed and passed on under the terms of that board's package.
// What a program Simplicial writes from a flow calls: its blocks' math and the solvers with fixed steps, on float,
// C++11 and no standard library. Nothing here knows a board. Each works as its block in Simplicial does, so that the
// program gives what the simulation gives.
#pragma once

#include <math.h>
#include <stdint.h>

namespace simplicial {

inline float smaller(float a, float b) { return b < a ? b : a; }
inline float larger(float a, float b) { return a < b ? b : a; }
inline float limit(float x, float lo, float hi) { return smaller(larger(x, lo), hi); }
inline float sign(float x) { return x > 0.0f ? 1.0f : x < 0.0f ? -1.0f : 0.0f; }
inline float frac(float x) { return x - floorf(x); }
// The Clamp block: between a and b, whichever way round they are.
inline float clamp(float x, float a, float b) { return a > b ? limit(x, b, a) : limit(x, a, b); }
inline float deadband(float x, float width) { return fabsf(x) > width ? (x > 0.0f ? x - width : x + width) : 0.0f; }
// The Map Range block: x from [in_lo, in_hi] to [out_lo, out_hi], out_lo for an empty range; `clamped` keeps it inside.
inline float map_range(float x, float in_lo, float in_hi, float out_lo, float out_hi, bool clamped) {
  if (in_lo == in_hi) return out_lo;
  const float t = (x - in_lo) / (in_hi - in_lo);
  return out_lo + (clamped ? limit(t, 0.0f, 1.0f) : t) * (out_hi - out_lo);
}
inline float wrap_angle(float a) { return atan2f(sinf(a), cosf(a)); }  // into [-pi, pi]
// The step's time, a rounding past it: a jump that falls on a step is past at that step, as the run ends a step on
// it and reads the far side.
inline float past(float seconds) { return seconds + 4e-7f * larger(1.0f, fabsf(seconds)); }
// Whether the Pulse block is on: `width` % of each `period` from `delay` on.
inline bool pulse(float t, float delay, float period, float width) {
  return t >= delay && frac((t - delay) / period) < width / 100.0f;
}

// A choice made where a step starts (`sample`) and held while the solver asks inside it.
class Held {
 public:
  explicit Held(bool at_start) : on_(at_start) {}
  bool operator()(bool sample, bool now) {
    if (sample) on_ = now;
    return on_;
  }

 private:
  bool on_;
};

enum Windup { NO_WINDUP, CLAMP, BACK_CALC };

// The PID block. n: the derivative filter's bandwidth (0: none). *lo < *hi: the output's limits; kt: back_calc's, else
// nullptr. The limits and kt are read where they stand, as a computer may change them between two steps.
class Pid {
 public:
  Pid(float n, const float* lo, const float* hi, Windup windup, const float* kt)
      : n_(n), lo_(lo), hi_(hi), kt_(kt), windup_(windup) {}

  // Integrated by the solver: x[0] is the integral of ki e, x[1] the derivative filter's state.
  float out(float e, float* x, float kp, float kd) {
    if (!started_) x[1] = e;  // no derivative kick at the start
    started_ = true;
    return limited(raw(e, x, kp, kd));
  }
  void rates(float e, const float* x, float kp, float ki, float kd, float* dx) const {
    const float wanted = raw(e, x, kp, kd);
    dx[0] = rate(ki * e, wanted, limited(wanted));
    dx[1] = n_ > 0.0f ? n_ * (e - x[1]) : 0.0f;
  }

  // Sampled, where it has no continuous form (kd with no filter) or follows a list: it holds its output until the next
  // sample. The derivative's filter is backward Euler.
  float step(float e, float kp, float ki, float kd, float dt) {
    if (started_) {
      const float tf = n_ > 0.0f ? 1.0f / n_ : 0.0f;
      d_ = (tf * d_ + kd * (e - previous_)) / (tf + dt);
    }
    started_ = true;
    previous_ = e;
    const float wanted = kp * e + i_ + d_, u = limited(wanted);
    i_ += rate(ki * e, wanted, u) * dt;
    return u;
  }
  float step(bool sample, float e, float kp, float ki, float kd, float dt) {
    if (sample) u_ = step(e, kp, ki, kd, dt);
    return u_;
  }

  float own[2] = {0.0f, 0.0f};  // x of out() and rates(), for one fed by samples (euler(), rk2(), rk4() below)

 private:
  float raw(float e, const float* x, float kp, float kd) const {
    return kp * e + x[0] + (n_ > 0.0f ? kd * n_ * (e - x[1]) : 0.0f);
  }
  float limited(float u) const { return *lo_ >= *hi_ ? u : u < *lo_ ? *lo_ : *hi_ < u ? *hi_ : u; }
  // ki e, less what the anti-windup takes while the limits hold u at other than wanted.
  float rate(float ki_e, float wanted, float u) const {
    if (u == wanted) return ki_e;
    if (windup_ == CLAMP && (wanted - u) * ki_e > 0.0f) return 0.0f;  // e drives it further in
    return windup_ == BACK_CALC ? ki_e + *kt_ * (u - wanted) : ki_e;
  }

  float n_;
  const float *lo_, *hi_, *kt_;
  Windup windup_;
  bool started_ = false;
  float i_ = 0.0f, d_ = 0.0f, previous_ = 0.0f, u_ = 0.0f;
};

// The Integrator's rate: its input, but 0 at a limit the input pushes against. A solver's trial point past the limit
// goes on at the input.
inline float limited_rate(float x, float u, float a, float b) {
  return (x == larger(a, b) && u > 0.0f) || (x == smaller(a, b) && u < 0.0f) ? 0.0f : u;
}
// The Discrete integrator's limits: from lo to hi where lo < hi, else none.
inline float bounded(float x, float lo, float hi) { return lo < hi ? limit(x, lo, hi) : x; }

// An Integrator's reset: true where it turns on.
class Rising {
 public:
  explicit Rising(bool high) : was_(high) {}
  bool operator()(bool high) {
    const bool rose = high && !was_;
    was_ = high;
    return rose;
  }

 private:
  bool was_;
};

// The Derivative's state: at the first step where its first input leaves it at rest, so that the output doesn't jump.
class FromInput {
 public:
  explicit FromInput(bool started) : started_(started) {}
  float operator()(float& x, float steady) {
    if (!started_) x = steady;
    started_ = true;
    return x;
  }

 private:
  bool started_;
};

// The Discrete integrator's sum: what it has, what it would have with this step's input (backward takes it whole,
// trapezoidal the mean of it and the one before), and what it keeps.
class Accumulator {
 public:
  explicit Accumulator(float initial) : y_(initial), before_(0.0f) {}
  float sum() const { return y_; }
  float backward(float u, float dt) const { return y_ + dt * u; }
  float trapezoid(float u, float dt) const { return y_ + dt * (u + before_) / 2; }
  void keep(float y, float u) {
    y_ = y;
    before_ = u;
  }

 private:
  float y_, before_;
};

// The Relay block: on once u reaches on_at, off once it falls to off_at, off at the start. It switches where a step
// starts (`sample`).
class Relay {
 public:
  explicit Relay(bool on) : on_(on) {}
  bool operator()(bool sample, float u, float on_at, float off_at) {
    if (sample) {
      if (u >= on_at) on_ = true;
      else if (u <= off_at) on_ = false;
    }
    return on_;
  }

 private:
  bool on_;
};

// A block with a sample time of its own, a whole number of steps: step() once a step, and `now` is true at the steps
// the block is run at, the step `first` and every `every` steps after it.
class Every {
 public:
  bool now;
  Every(uint32_t every, uint32_t first) : now(false), every_(every), left_(first) {}
  void step() {
    now = left_ == 0;
    left_ = now ? every_ - 1 : left_ - 1;
  }

 private:
  uint32_t every_, left_;
};

// The blocks of a program that integrates: x is what they keep, dx gets how fast it moves. `sample` is true once a
// step, where it starts, and false where the solver asks in between; `seconds` is the step's time all through it.
typedef void (*Blocks)(float seconds, float* x, float* dx, bool sample);
// The same for a program that reads the time between two steps: `time` is where the solver asks.
typedef void (*TimedBlocks)(float seconds, float time, float* x, float* dx, bool sample);

// The solvers, over one step of dt in `sub_steps` parts, as Simplicial's of the same name.
namespace detail {

// Either kind of blocks, asked at `time`: for one that doesn't read it, the compiler drops the sums for it.
inline void ask(Blocks blocks, float seconds, float, float* x, float* dx, bool sample) {
  blocks(seconds, x, dx, sample);
}
inline void ask(TimedBlocks blocks, float seconds, float time, float* x, float* dx, bool sample) {
  blocks(seconds, time, x, dx, sample);
}

template <int N, class F>
void euler(F blocks, float seconds, float dt, float* x, int sub_steps) {
  const float h = dt / static_cast<float>(sub_steps);
  float k1[N];
  for (int j = 0; j < sub_steps; ++j) {
    const float t = seconds + static_cast<float>(j) * h;
    ask(blocks, seconds, t, x, k1, j == 0);
    for (int i = 0; i < N; ++i) x[i] += h * k1[i];
  }
}

template <int N, class F>
void rk2(F blocks, float seconds, float dt, float* x, int sub_steps) {
  const float h = dt / static_cast<float>(sub_steps);
  float k1[N], k2[N], at[N];
  for (int j = 0; j < sub_steps; ++j) {
    const float t = seconds + static_cast<float>(j) * h;
    ask(blocks, seconds, t, x, k1, j == 0);
    for (int i = 0; i < N; ++i) at[i] = x[i] + h * k1[i];
    ask(blocks, seconds, t + h, at, k2, false);
    for (int i = 0; i < N; ++i) x[i] += h / 2 * (k1[i] + k2[i]);
  }
}

template <int N, class F>
void rk4(F blocks, float seconds, float dt, float* x, int sub_steps) {
  const float h = dt / static_cast<float>(sub_steps);
  float k1[N], k2[N], k3[N], k4[N], at[N];
  for (int j = 0; j < sub_steps; ++j) {
    const float t = seconds + static_cast<float>(j) * h;
    ask(blocks, seconds, t, x, k1, j == 0);
    for (int i = 0; i < N; ++i) at[i] = x[i] + h / 2 * k1[i];
    ask(blocks, seconds, t + h / 2, at, k2, false);
    for (int i = 0; i < N; ++i) at[i] = x[i] + h / 2 * k2[i];
    ask(blocks, seconds, t + h / 2, at, k3, false);
    for (int i = 0; i < N; ++i) at[i] = x[i] + h * k3[i];
    ask(blocks, seconds, t + h, at, k4, false);
    for (int i = 0; i < N; ++i) x[i] += h / 6 * (k1[i] + 2 * k2[i] + 2 * k3[i] + k4[i]);
  }
}

// One PID fed by samples: its two numbers move over the step with its inputs held.
struct Own {
  const Pid* law;
  float e, kp, ki, kd;
};
inline void ask(const Own& pid, float, float, float* x, float* dx, bool) {
  pid.law->rates(pid.e, x, pid.kp, pid.ki, pid.kd, dx);
}

}  // namespace detail

// A PID fed by samples, in one line: what it gives now, its numbers then moved over the step by the solver.
inline float euler(Pid& law, float e, float kp, float ki, float kd, float dt, int sub_steps = 1) {
  const float u = law.out(e, law.own, kp, kd);
  const detail::Own own = {&law, e, kp, ki, kd};
  detail::euler<2>(own, 0.0f, dt, law.own, sub_steps);
  return u;
}
inline float rk2(Pid& law, float e, float kp, float ki, float kd, float dt, int sub_steps = 1) {
  const float u = law.out(e, law.own, kp, kd);
  const detail::Own own = {&law, e, kp, ki, kd};
  detail::rk2<2>(own, 0.0f, dt, law.own, sub_steps);
  return u;
}
inline float rk4(Pid& law, float e, float kp, float ki, float kd, float dt, int sub_steps = 1) {
  const float u = law.out(e, law.own, kp, kd);
  const detail::Own own = {&law, e, kp, ki, kd};
  detail::rk4<2>(own, 0.0f, dt, law.own, sub_steps);
  return u;
}

template <int N>
void euler(Blocks blocks, float seconds, float dt, float* x, int sub_steps = 1) {
  detail::euler<N>(blocks, seconds, dt, x, sub_steps);
}
template <int N>
void euler(TimedBlocks blocks, float seconds, float dt, float* x, int sub_steps = 1) {
  detail::euler<N>(blocks, seconds, dt, x, sub_steps);
}

template <int N>
void rk2(Blocks blocks, float seconds, float dt, float* x, int sub_steps = 1) {
  detail::rk2<N>(blocks, seconds, dt, x, sub_steps);
}
template <int N>
void rk2(TimedBlocks blocks, float seconds, float dt, float* x, int sub_steps = 1) {
  detail::rk2<N>(blocks, seconds, dt, x, sub_steps);
}

template <int N>
void rk4(Blocks blocks, float seconds, float dt, float* x, int sub_steps = 1) {
  detail::rk4<N>(blocks, seconds, dt, x, sub_steps);
}
template <int N>
void rk4(TimedBlocks blocks, float seconds, float dt, float* x, int sub_steps = 1) {
  detail::rk4<N>(blocks, seconds, dt, x, sub_steps);
}

}  // namespace simplicial
