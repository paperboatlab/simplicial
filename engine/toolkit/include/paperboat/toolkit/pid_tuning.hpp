#pragma once

// The gains of a PID for the plant it drives (the request tune.request, core/src/tuning.cpp): the plant from the linear
// models of the loop's blocks, then the gains by loop shaping, and how the loop answers a step with them.

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "paperboat/toolkit/analysis.hpp"
#include "paperboat/toolkit/block.hpp"

namespace paperboat::toolkit {

// What keeps a loop from being tuned, and the block that does.
struct LoopError : std::invalid_argument {
  LoopError(std::string at, const std::string& why) : std::invalid_argument(why), block(std::move(at)) {}
  std::string block;
};

// A block of the loop: its linear model in s, and a dead time on all its outputs (s).
struct LoopBlock {
  std::string id;
  LinearModel model;
  double delay = 0.0;
};

// num/den e^(−s delay), in descending powers of s, den[0] = 1. As a PID sees it: from its output to what its error falls by.
struct LoopPlant {
  std::vector<double> num = {}, den = {};
  double delay = 0.0;
};

// The same for any num and den. Throws std::invalid_argument for what isn't one.
LoopPlant made_plant(std::vector<double> num, std::vector<double> den, double delay);

// The plant between the inputs `driven`, all fed by the PID, and the output `error`, wired into the PID's e. `wires`: an
// input → the output feeding it, both among `blocks`. Throws LoopError: an algebraic loop; a dead time that is not on
// every way from the PID back to its error, once.
LoopPlant loop_plant(const std::vector<LoopBlock>& blocks, const std::map<PortRef, PortRef>& wires,
                     const std::vector<PortRef>& driven, const PortRef& error);

enum class PidKind { PI, PID, PD };

struct PidGains {
  double kp = 0.0, ki = 0.0, kd = 0.0;
};

// The rest of a PID's settings, as its block has them (continuous/pid).
struct PidSettings {
  double n = 0.0;                   // the filter of its derivative, rad/s; 0: none
  double u_min = 0.0, u_max = 0.0;  // its limits; none when u_min >= u_max
  std::string anti_windup = "clamp";
  double kt = 1.0;
  bool limited() const { return u_min < u_max; }
};

// What a loop is asked to be: it crosses 1 at `crossover` with `phase_margin`. No crossover: one is found.
struct PidAsk {
  PidKind kind = PidKind::PI;
  std::optional<double> crossover = {};  // rad/s
  std::optional<double> otherwise =
      {};  // rad/s, for a plant without a speed of its own (an integrator) in a loop without
  double phase_margin = 60.0;            // degrees
  std::optional<double> step = {};       // the jump of the set point; none, or 0: one the PID's limits have room for
  double about = 0.0;  // about how far, for a jump that is picked; 0: half of what the limits can hold
};

// How good a loop is. A number it doesn't have (no −180° to have a gain margin at, never at 90 %, a loop that isn't
// stable) is not finite. The first three are the linear loop's, the others are read off its answer.
struct LoopNumbers {
  bool stable = false;
  double crossover = 0.0, gain_margin = 0.0, phase_margin = 0.0;  // rad/s, dB, degrees
  double rise_time = 0.0;      // from the jump to 90 % of it, s
  double overshoot = 0.0;      // % of the jump
  double settling_time = 0.0;  // from the jump until it stays within 2 % of it, s
  double drop = 0.0;           // how far the load takes it off
};

struct PidLoop {
  PidGains gains = {};
  LoopNumbers numbers = {};
  // What it measures and what the PID gives, at PidTuning::t; they end early where the loop runs away.
  std::vector<double> y = {}, u = {};
};

// The answers are those of the loop from rest: its set point jumps by `step`, and at `load_at` a `load` comes on top of
// what the PID gives.
struct PidTuning {
  std::optional<PidLoop> now = {};  // with the gains the PID has, when they are known
  std::optional<PidLoop> tuned = {};
  std::string why = {};  // no `tuned`: why not
  double step = 0.0, load = 0.0, load_at = 0.0;
  std::vector<double> t = {};
};

// A PID that has all three gains in a stable loop keeps how its integral and its derivative stand to each other, so the
// gains for the crossover and the phase margin it has are the ones it has. Any other: Ti = 4 Td.
// Throws std::invalid_argument for a question that makes no sense (a phase margin of 120°).
PidTuning tune_pid(const LoopPlant& plant, const std::optional<PidGains>& now, const PidSettings& pid,
                   const PidAsk& ask);

}  // namespace paperboat::toolkit
