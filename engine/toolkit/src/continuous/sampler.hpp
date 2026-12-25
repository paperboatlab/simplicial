#pragma once

// Private to the toolkit: when a block with a sample_time takes its next sample, and how the
// small Signal blocks register.

#include "continuous/compact.hpp"
#include <utility>

#include "common.hpp"

namespace paperboat::toolkit::continuous {

// due(t) is true at the first call and then once every `period` s of run time (every call
// when period <= 0); between, the block holds what it last gave.
struct Sampler {
  double period = 0.0;
  bool started = false;
  double next = 0.0;

  // What due(t) would say.
  bool comes(double t) const { return period <= 0 || !started || t + 1e-9 * period >= next; }

  bool due(double t) {
    if (!comes(t)) return false;
    if (period <= 0) return true;
    if (!started) started = true, next = t;
    while (next <= t + 1e-9 * period) next += period;
    return true;
  }
};

// A Signal-flow block with feedthrough; a vector input gets one block per element.
inline void add_signal(Registry& registry, Template t, bool elementwise = true) {
  t.def.flows = {"signal"};
  t.def.elementwise = elementwise;
  apply_compact_view(t);
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::continuous
