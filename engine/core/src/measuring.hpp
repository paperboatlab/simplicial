#pragma once

// tune.measure: a PID of a run swings its output a little around where it stands, and the plant it drives is read off
// what its loop does then (toolkit/plant_test.hpp). Nothing else of the run changes.

#include <chrono>
#include <cstddef>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include <paperboat/toolkit/plant_test.hpp>

#include "pid_loop.hpp"

namespace paperboat::core {

using json = nlohmann::json;

class Measuring {
 public:
  // The value a block gave at the last pass; NaN: none, or not one number.
  using Read = std::function<double(const PortRef&)>;

  // `ask`: the message tune.measure. The swing starts at the first pass from `from` on. Throws toolkit::LoopError when
  // this PID can't be measured.
  Measuring(Graph& graph, json ask, double from);
  ~Measuring();
  Measuring(const Measuring&) = delete;
  Measuring& operator=(const Measuring&) = delete;

  // After the pass at `t`.
  void sample(double t, const Read& read);
  // Before the next pass: the PID takes what it is to give. True when that is a jump.
  bool move();
  // The swing is over, and the PID goes by itself again.
  bool over() const { return over_; }

  // What the page hears next: tune.measuring with what is new, at most about 20 a second, or the end, tune.measured, once.
  std::optional<json> news();
  // The same end now, whatever is missing: `why` the swing was cut short, if it was.
  std::optional<json> end(const std::string& why);

 private:
  void start(double t, double u, double feedback, double measured, const Read& read);
  void stop(const std::string& why);
  json said(const char* type) const;
  json points();

  json ask_;
  std::string id_, name_;  // the PID's, and as it is called in words
  Node& pid_;
  toolkit::HoldsOutput* holds_ = nullptr;
  Comparison compared_;
  std::vector<std::pair<PortRef, double>> set_points_ = {};  // the outputs that give the set point, by their gains on e
  double from_ = 0.0;

  std::optional<toolkit::SwingTest> test_;
  std::optional<double> next_ = {};  // what the PID is to give from the next pass on
  bool moves_ = false, over_ = false, told_ = false;
  std::string why_;  // no plant: why not
  double push_ = 0.0, band_ = 0.0, held_ = 0.0;
  // what is measured, in its own units
  double around_ = 0.0, high_ = 0.0, low_ = 0.0, swing_ = 0.0;
  int periods_ = 0;
  std::future<std::optional<toolkit::PlantFit>> fit_;

  std::vector<double> t_, y_, u_;  // for the picture: not every sample of a long swing
  std::size_t sent_ = 0;
  double started_ = 0.0;
  std::chrono::steady_clock::time_point last_news_{};
};

}  // namespace paperboat::core
