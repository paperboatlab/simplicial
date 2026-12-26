#pragma once

// The plant a PID drives, measured (the message tune.measure, core/src/measuring.cpp): the PID's output swings a little
// around where it stands, and a linear model is fitted to what its loop does then.

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "paperboat/toolkit/pid_tuning.hpp"

namespace paperboat::toolkit {

// What was measured at the times `t`, and what went in: each value from its time on, until the next.
struct PlantRecord {
  std::vector<double> t = {}, y = {};
  std::vector<std::pair<double, double>> u = {};
};

struct PlantFit {
  LoopPlant plant = {};
  double fit = 0.0;  // % of y's movement that the model gives back
};

// The simplest model that gives the record back: one to three lags, one of them maybe an integrator, and a dead time.
// `period`: that of the swing, s. The record need not start at rest, and what the plant needs to stand still need not be
// known. None: too little moved.
std::optional<PlantFit> fit_plant(const PlantRecord& record, double period);

// A block whose output a run can hold and move, its limits kept: a PID while its plant is measured.
class HoldsOutput {
 public:
  virtual ~HoldsOutput() = default;
  // From the next step on it gives `u`; none: it goes on by itself, from what it had before.
  virtual void hold(std::optional<double> u) = 0;
};

// The swing: a relay with hysteresis (Åström and Hägglund's test). The first push lasts until the plant has clearly
// answered it, and how far it came by then is where the output turns from there on. So the swing is as slow as the plant,
// and noise or a plant without a dead time don't make it chatter.
class SwingTest {
 public:
  struct Settings {
    double held = 0.0;   // the PID's output where it stands
    double push = 0.0;   // how far it goes from there, more than 0
    double band = 0.0;   // how far what is measured may go from where it was: the test ends there
    double sign = 1.0;   // −1: what is measured is expected to fall when the output rises
    double u_min = 0.0, u_max = 0.0;  // the PID's limits; none when u_min >= u_max
  };
  static constexpr int kPeriods = 4;  // the first of them from the first push on

  // Throws std::invalid_argument when the limits leave no room to swing.
  explicit SwingTest(const Settings& settings);

  // The loop at `t`, later each time: what is measured, and the PID's output from then on. Returns what the output is to
  // be from the next time on.
  double step(double t, double measured, double given);

  enum class State { Running, Done, LeftBand };
  State state() const { return state_; }
  int periods() const { return periods_; }  // over by now
  double around() const { return around_; }  // where it stood
  double swing() const { return swing_; }    // how far to each side, in the last whole period; 0 before
  double period() const { return period_; }  // how long that was, s; 0 before
  double output() const { return u_; }
  const PlantRecord& record() const { return record_; }

 private:
  bool answered(double t, double away);

  Settings set_;
  State state_ = State::Running;
  PlantRecord record_ = {};
  double u_, up_, down_;
  double around_ = 0.0, noise_ = 0.0;
  double turn_at_ = 0.0;  // how far it comes for a push of 1 before that turns; 0: not known yet
  bool first_up_ = true;  // which way the first push went
  bool rising_ = true;                        // the output is above where it stood
  std::optional<double> pushed_ = {};         // when the first push came
  std::vector<double> moved_ = {};  // Σ over the samples since then, to have its slope at any time (answered)
  double steepest_ = 0.0;
  int periods_ = 0;
  std::optional<double> last_turn_ = {};
  double high_ = 0.0, low_ = 0.0, swing_ = 0.0, period_ = 0.0;
};

}  // namespace paperboat::toolkit
