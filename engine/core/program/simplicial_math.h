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

// A float of seconds gets coarse as the run goes on: 0.25 ms after an hour, 0.25 s after a month. What must stay fine
// counts whole steps instead, in the classes below; each is moved on once a step, by step(), before the step's blocks.
// Whether q is a whole number but for float's rounding, and that number in n.
inline bool whole(float q, float& n) {
  n = floorf(q + 0.5f);
  return fabsf(q - n) <= 2.4e-7f * q;
}
// a × b mod m, for m up to 2^31, without a 64-bit product.
inline uint32_t times_mod(uint32_t a, uint32_t b, uint32_t m) {
  uint32_t sum = 0;
  for (a %= m; b != 0; b >>= 1) {
    if ((b & 1) != 0 && (sum += a) >= m) sum -= m;
    if ((a += a) >= m) a -= m;
  }
  return sum;
}
// The `n` whole steps of dt in `seconds`, 0 or more, and the part `rest` of the next one. In whole ms where the step
// is, as a board's is: exact for any time a float holds, which a float's seconds / dt is not after days.
inline void steps_to(float seconds, float dt, uint32_t& n, float& rest) {
  float ms, nearest;
  if (whole(dt * 1000.0f, ms) && ms >= 1.0f && seconds < 4e6f) {
    const float s = floorf(seconds);
    float part = (seconds - s) * 1000.0f;
    if (fabsf(part - (nearest = floorf(part + 0.5f))) < 0.001f) part = nearest;
    const uint32_t all = static_cast<uint32_t>(s) * 1000 + static_cast<uint32_t>(part);
    const uint32_t every = static_cast<uint32_t>(ms);
    n = all / every;
    rest = (static_cast<float>(all % every) + (part - floorf(part))) / ms;
    return;
  }
  const float q = seconds / dt;
  rest = 0.0f;
  if (!whole(q, nearest)) {
    nearest = floorf(q);
    rest = q - nearest;
  }
  n = nearest < 4e9f ? static_cast<uint32_t>(nearest) : 0xFFFFFFFFUL;
}

// A wave's place in its period: `at_` of `of_` equal parts of it, moved by `by_` parts a step. Exact for a period of
// whole steps, a frequency to a thousandth of a Hz or a period to the microsecond; else as close as a float has it.
class Wave {
 public:
  explicit Wave(float dt) : dt_(dt) {}

  // Moves on by the step that ends here, for a wave `hz` times a second: the first is where the run starts.
  void step(float hz) {
    move();
    if (hz != given_) {  // a setting that a computer changed: the wave goes on from where it is
      given_ = hz_ = hz;
      const float cycles = fabsf(hz) * dt_;  // in one step
      float n, ms;
      if (whole(dt_ * 1000.0f, ms) && whole(fabsf(hz) * 1000.0f, n) && n <= 4e9f)
        parts(1000000, times_mod(static_cast<uint32_t>(n), static_cast<uint32_t>(ms), 1000000));
      else if (whole(1.0f / cycles, n) && n >= 1.0f && n <= 1e9f) parts(static_cast<uint32_t>(n), 1);
      else parts(1UL << 30, static_cast<uint32_t>(frac(cycles) * 1073741824.0f));
      if (hz < 0.0f && by_ != 0) by_ = of_ - by_;
    }
    place_ = static_cast<float>(at_) * scale_;
  }
  // The same for a wave that takes `period` s.
  void step_period(float period) {
    move();
    if (period != given_) {
      given_ = period;
      hz_ = 1.0f / period;
      float n, ms;
      const bool in_ms = whole(dt_ * 1000.0f, ms);  // a board's step is
      if (!(period > 0.0f)) parts(1, 0);
      else if (in_ms && whole(period * 1000.0f, n) && n >= 1.0f && n <= 1e9f)
        parts(static_cast<uint32_t>(n), static_cast<uint32_t>(ms));
      else if (whole(period / dt_, n) && n >= 1.0f && n <= 1e9f) parts(static_cast<uint32_t>(n), 1);
      else if (in_ms && whole(period * 1e6f, n) && n >= 1.0f && n <= 1e9f)
        parts(static_cast<uint32_t>(n), static_cast<uint32_t>(ms) * 1000);
      else parts(1UL << 30, static_cast<uint32_t>(frac(dt_ / period) * 1073741824.0f));
    }
    place_ = static_cast<float>(at_) * scale_;
  }
  // The place, from 0 to 1 and past it for a time `into` s after the step, where a solver asks in between.
  float at(float into = 0.0f) const { return place_ + hz_ * into; }
  // Where the wave was `seconds` into the run, to compare with at().
  float where(float seconds) const {
    uint32_t n;
    float rest;
    steps_to(fabsf(seconds), dt_, n, rest);
    const float place = static_cast<float>(times_mod(n, by_, of_)) * scale_ + rest * dt_ * hz_;
    return seconds < 0.0f ? -place : place;
  }

 private:
  void move() {
    if (started_ && (at_ += by_) >= of_) at_ -= of_;
    started_ = true;
  }
  // The period in `of` parts, `by` of them a step, at the place it is at.
  void parts(uint32_t of, uint32_t by) {
    if (of != of_) {
      at_ = static_cast<uint32_t>(static_cast<float>(at_) * scale_ * static_cast<float>(of));
      if (at_ >= of) at_ = 0;
      of_ = of;
      scale_ = 1.0f / static_cast<float>(of);
    }
    by_ = by % of;
  }

  float dt_, given_ = NAN, hz_ = 0.0f, scale_ = 1.0f, place_ = 0.0f;
  uint32_t at_ = 0, of_ = 1, by_ = 0;
  bool started_ = false;
};

// Whether the run is at `at` s or past it, by the count of its steps: a jump that falls on a step is at that step,
// however long the run.
class Reached {
 public:
  explicit Reached(float dt) : dt_(dt) {}
  void step(float at) {
    if (started_ && steps_ != 0xFFFFFFFFUL) ++steps_;
    started_ = true;
    if (at != given_) {
      given_ = at;
      first_ = 0;  // the first step at `at` or past it
      if (at > 0.0f) {
        float rest;
        steps_to(at, dt_, first_, rest);
        if (rest > 0.0f && first_ != 0xFFFFFFFFUL) ++first_;
      }
    }
  }
  bool on() const { return steps_ >= first_; }

 private:
  float dt_, given_ = NAN;
  uint32_t steps_ = 0, first_ = 0;
  bool started_ = false;
};

// The Pulse block on the run's clock: on for `width` % of each `period` from `delay` on.
class Pulses {
 public:
  explicit Pulses(float dt) : wave_(dt), from_(dt) {}
  void step(float delay, float period, float width) {
    wave_.step_period(period);
    from_.step(delay);
    if (delay != delay_ || period != period_) {
      delay_ = delay;
      period_ = period;
      start_ = wave_.where(delay);
    }
    on_ = from_.on() && frac(past(wave_.at() - start_)) < width / 100.0f;
  }
  bool on() const { return on_; }

 private:
  Wave wave_;
  Reached from_;
  float delay_ = NAN, period_ = NAN, start_ = 0.0f;
  bool on_ = false;
};

// The run's time for a program that reads it. timer.seconds() starts again at 0 after 49.7 days (2^32 ms): this counts
// on from there.
class RunTime {
 public:
  float operator()(float seconds) {
    if (seconds < last_) before_ += 4294967.296f;
    last_ = seconds;
    return before_ + seconds;
  }

 private:
  float last_ = 0.0f, before_ = 0.0f;
};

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
// The same for a program that reads between two steps: `into` is how far into the step the solver asks, s. It is
// handed over rather than the time there, which after days is too coarse to tell the points of a step apart.
typedef void (*TimedBlocks)(float seconds, float into, float* x, float* dx, bool sample);

// The solvers, over one step of dt in `sub_steps` parts, as Simplicial's of the same name.
namespace detail {

// Either kind of blocks, asked `into` the step: for one that doesn't read it, the compiler drops the sums for it.
inline void ask(Blocks blocks, float seconds, float, float* x, float* dx, bool sample) {
  blocks(seconds, x, dx, sample);
}
inline void ask(TimedBlocks blocks, float seconds, float into, float* x, float* dx, bool sample) {
  blocks(seconds, into, x, dx, sample);
}

template <int N, class F>
void euler(F blocks, float seconds, float dt, float* x, int sub_steps) {
  const float h = dt / static_cast<float>(sub_steps);
  float k1[N];
  for (int j = 0; j < sub_steps; ++j) {
    const float into = static_cast<float>(j) * h;
    ask(blocks, seconds, into, x, k1, j == 0);
    for (int i = 0; i < N; ++i) x[i] += h * k1[i];
  }
}

template <int N, class F>
void rk2(F blocks, float seconds, float dt, float* x, int sub_steps) {
  const float h = dt / static_cast<float>(sub_steps);
  float k1[N], k2[N], at[N];
  for (int j = 0; j < sub_steps; ++j) {
    const float into = static_cast<float>(j) * h;
    ask(blocks, seconds, into, x, k1, j == 0);
    for (int i = 0; i < N; ++i) at[i] = x[i] + h * k1[i];
    ask(blocks, seconds, into + h, at, k2, false);
    for (int i = 0; i < N; ++i) x[i] += h / 2 * (k1[i] + k2[i]);
  }
}

template <int N, class F>
void rk4(F blocks, float seconds, float dt, float* x, int sub_steps) {
  const float h = dt / static_cast<float>(sub_steps);
  float k1[N], k2[N], k3[N], k4[N], at[N];
  for (int j = 0; j < sub_steps; ++j) {
    const float into = static_cast<float>(j) * h;
    ask(blocks, seconds, into, x, k1, j == 0);
    for (int i = 0; i < N; ++i) at[i] = x[i] + h / 2 * k1[i];
    ask(blocks, seconds, into + h / 2, at, k2, false);
    for (int i = 0; i < N; ++i) at[i] = x[i] + h / 2 * k2[i];
    ask(blocks, seconds, into + h / 2, at, k3, false);
    for (int i = 0; i < N; ++i) at[i] = x[i] + h * k3[i];
    ask(blocks, seconds, into + h, at, k4, false);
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
