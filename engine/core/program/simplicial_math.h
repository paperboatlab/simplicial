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

// The PID block. n: the derivative filter's bandwidth (0: none). lo < hi: the output's limits.
class Pid {
 public:
  Pid(float n, float lo, float hi, Windup windup, float kt) : n_(n), lo_(lo), hi_(hi), kt_(kt), windup_(windup) {}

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

  // kd with no filter has no continuous form: it samples, and holds its output until the next sample.
  float step(float e, float kp, float ki, float kd, float dt) {
    if (started_) d_ = kd * (e - previous_) / dt;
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

 private:
  float raw(float e, const float* x, float kp, float kd) const {
    return kp * e + x[0] + (n_ > 0.0f ? kd * n_ * (e - x[1]) : 0.0f);
  }
  float limited(float u) const { return lo_ >= hi_ ? u : u < lo_ ? lo_ : hi_ < u ? hi_ : u; }
  // ki e, less what the anti-windup takes while the limits hold u at other than wanted.
  float rate(float ki_e, float wanted, float u) const {
    if (u == wanted) return ki_e;
    if (windup_ == CLAMP && (wanted - u) * ki_e > 0.0f) return 0.0f;  // e drives it further in
    return windup_ == BACK_CALC ? ki_e + kt_ * (u - wanted) : ki_e;
  }

  float n_, lo_, hi_, kt_;
  Windup windup_;
  bool started_ = false;
  float i_ = 0.0f, d_ = 0.0f, previous_ = 0.0f, u_ = 0.0f;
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

}  // namespace detail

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
