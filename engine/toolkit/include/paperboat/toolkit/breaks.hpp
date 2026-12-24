#pragma once

// Reading a block's own jumps from the right side (#126). A block needs this when its output jumps at a time it
// declares with Block::next_breakpoint: the run ends a step there, but the clock can reach that time a rounding
// short, and the last stage of the step before asks for the time itself. A block that reads ctx.t as it is then
// computes the step that starts at the jump with the value before it (the whole step with euler, its first stage
// with rk4), and rk4's last stage of the step before reads the value after it. So it computes its output at the time
// Breaks::at gives instead. A block whose output has no jump (a corner, a zero crossing) doesn't need it.
//
//     Values step(const Context& ctx, const Values&) override {
//       const double t = breaks_.at(ctx.t, ctx.minor, [this](double x) { return next_breakpoint(x); });
//       return {{"y", t < at_ ? 0.0 : 1.0}};
//     }
//     double next_breakpoint(double t) const override {
//       return t < at_ ? at_ : std::numeric_limits<double>::infinity();
//     }
//     Breaks breaks_;

#include <algorithm>
#include <cmath>
#include <limits>

namespace paperboat::toolkit {

// The time to compute a block's output at, for the run's t: just past the break a major step lands on, and at the
// start of the step after it; just before the coming one at the end of a step that ends there; else t. A block holds
// one, and asks it at every evaluation of the output, in the run's order. `next_after(t)`: the block's next
// breakpoint after t (infinity: none).
struct Breaks {
  double prev = -std::numeric_limits<double>::infinity(), next = std::numeric_limits<double>::infinity();
  template <class NextAfter>
  double at(double t, bool minor, NextAfter next_after) {
    const double eps = 1e-9 * std::max(1.0, std::abs(t));
    if (!minor) {
      if (const double b = next_after(t - 2 * eps); b <= t + eps) prev = b;  // on a break
      next = next_after(std::max(t, prev));
    }
    // past a break by 1e-12 relative: more than the rounding in f(t) (a Square's frequency·t), and too little to
    // show in a Ramp's corner
    if (t <= prev + eps) return std::max(t, prev + 1e-12 * std::max(1.0, std::abs(prev)));
    if (t >= next - eps) return next - eps;
    return t;
  }
};

}  // namespace paperboat::toolkit
