#include "measuring.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>

#include <paperboat/toolkit/descriptor.hpp>
#include <paperboat/toolkit/number.hpp>

namespace paperboat::core {

namespace {

using toolkit::LoopError;
using toolkit::SwingTest;

// Fits on another thread, so a run in real time doesn't wait for it; a station's module has only one.
std::future<std::optional<toolkit::PlantFit>> fitted(toolkit::PlantRecord record, double period) {
  auto fit = [record = std::move(record), period] { return toolkit::fit_plant(record, period); };
#if defined(__wasm__)
  std::promise<std::optional<toolkit::PlantFit>> done;
  done.set_value(fit());
  return done.get_future();
#else
  return std::async(std::launch::async, std::move(fit));
#endif
}

Node& pid_of(Graph& graph, const std::string& id) {
  const auto found = graph.nodes.find(id);
  if (found == graph.nodes.end() || !is_pid(found->second))
    throw LoopError(id, "There is no PID \"" + id + "\" in the flow that runs");
  return found->second;
}

}  // namespace

Measuring::Measuring(Graph& graph, json ask, double from)
    : ask_(std::move(ask)), id_(ask_.value("pid", "")), pid_(pid_of(graph, id_)), from_(from) {
  name_ = name_of(pid_);
  if (pid_.commented) throw LoopError(id_, name_ + " is commented out");
  if (pid_.lanes) throw LoopError(id_, name_ + " works on several errors at once, and a PID is tuned on one");
  if (graph.has_steps || !graph.stories.empty())
    throw LoopError(id_, "This is a Step flow, and a PID is measured in a Signal flow");
  holds_ = dynamic_cast<toolkit::HoldsOutput*>(pid_.block.get());
  if (!holds_) throw LoopError(id_, name_ + " can't hold its output");
  std::set<PortRef> wired;
  for (const auto& [to, source] : graph.wires) wired.insert(to);
  compared_ = comparison_of(graph, wired, pid_, false);
  for (const auto& [input, gain] : compared_.set_points) set_points_.emplace_back(graph.wires.at(input), gain);
}

Measuring::~Measuring() {
  if (holds_ && !over_) holds_->hold(std::nullopt);
}

void Measuring::start(double t, double u, double feedback, double measured, const Read& read) {
  const auto set = [&](const char* name) { return toolkit::get_or(pid_.params, name); };
  const double u_min = set("u_min"), u_max = set("u_max"), scale = compared_.scale;
  const double gain = std::abs(set("kp")) > 0 ? std::abs(set("kp")) : std::abs(set("ki"));
  double set_point = 0.0;
  for (const auto& [from, by] : set_points_) set_point += by * read(from);
  const double size = std::max(std::abs(set_point), std::abs(feedback));  // what e is made of
  // A tenth of what the limits leave; without limits a fifth of what the PID gives, or what a twentieth of the set point
  // makes it give.
  push_ = u_min < u_max ? 0.1 * (u_max - u_min) : std::max(0.2 * std::abs(u), 0.05 * gain * size);
  if (!(push_ > 0) || !std::isfinite(push_)) push_ = 1.0;
  push_ *= ask_.value("strength", 1.0);
  // A quarter of what is measured, or of its set point; around 0 what the PID would answer with five pushes.
  double band = 0.25 * size;
  if (band * std::max(gain, 1e-300) < 0.0025 * push_) band = 5.0 * push_ / (gain > 0 ? gain : 1.0);
  if (ask_.contains("band")) band = ask_.at("band").get<double>() * scale;
  band_ = band / scale;
  // by its gains the PID says which way its plant goes
  const double sign = set("kp") != 0 ? set("kp") : set("ki");
  try {
    test_.emplace(SwingTest::Settings{
        .held = u, .push = push_, .band = band, .sign = sign < 0 ? -1.0 : 1.0, .u_min = u_min, .u_max = u_max});
  } catch (const std::invalid_argument& err) {
    return stop(name_ + " can't be measured now: " + err.what());
  }
  held_ = u, around_ = high_ = low_ = measured, started_ = t;
}

void Measuring::stop(const std::string& why) {
  if (over_) return;
  over_ = true, why_ = why;
  holds_->hold(std::nullopt);
}

void Measuring::sample(double t, const Read& read) {
  constexpr std::size_t kMost = 2'000'000;  // samples: something that slow isn't swinging
  if (over_ || t < from_) return;
  const double u = read({id_, "u"}), y = read(compared_.measured);
  double feedback = -read(compared_.error);
  for (const auto& [from, by] : set_points_) feedback += by * read(from);
  if (!std::isfinite(u) || !std::isfinite(y) || !std::isfinite(feedback))
    return stop("What " + name_ + " measures isn't a number, so its plant can't be measured");
  if (!test_) {
    start(t, u, feedback, y, read);
    if (over_) return;
  }
  const double gives = test_->step(t, feedback, u);
  moves_ = moves_ || !next_ || *next_ != gives;
  next_ = gives;
  high_ = std::max(high_, y), low_ = std::min(low_, y);
  // the picture's: every sample at first, then as many as it has room for, and each jump of the output
  if (t_.empty() || t - t_.back() >= (t - started_) / 500.0 || u != u_.back())
    t_.push_back(t), y_.push_back(y), u_.push_back(u);
  if (test_->periods() > periods_) {
    periods_ = test_->periods();
    swing_ = 0.5 * (high_ - low_), high_ = low_ = y;
  }
  const auto number = [](double v) { return toolkit::number_text(v, 3); };
  if (test_->state() == SwingTest::State::LeftBand || std::abs(y - around_) > band_)
    return stop("What is measured went more than " + number(band_) + " from where it stood (" + number(around_) +
                "), so the measuring stopped. Push less, or wait until the loop stands still.");
  if (test_->state() == SwingTest::State::Done) {
    stop("");
    fit_ = fitted(test_->record(), test_->period());
    return;
  }
  if (test_->record().t.size() >= kMost)
    stop(periods_ == 0 ? "What is measured didn't answer when " + name_ + " moved its output"
                       : "What is measured swings too slowly to be measured");
}

bool Measuring::move() {
  if (over_ || !next_ || !moves_) return false;
  holds_->hold(*next_);
  moves_ = false;
  return true;
}

json Measuring::said(const char* type) const {
  json out = {{"type", type}, {"id", ask_.value("id", "")}, {"pid", id_}};
  out["measured"] = {compared_.measured.first, compared_.measured.second};
  if (!test_) return out;
  out.update({{"around", around_}, {"held", held_}, {"push", push_}, {"band", band_}});
  if (periods_ > 0) out.update({{"swing", swing_}, {"period", test_->period()}});
  return out;
}

json Measuring::points() {
  const auto rest = [&](const std::vector<double>& all) {
    return std::vector<double>(all.begin() + static_cast<std::ptrdiff_t>(sent_), all.end());
  };
  json out = {{"t", rest(t_)}, {"y", rest(y_)}, {"u", rest(u_)}};
  sent_ = t_.size();
  return out;
}

std::optional<json> Measuring::news() {
  const auto now = std::chrono::steady_clock::now();
  if (told_) return std::nullopt;
  if (sent_ < t_.size() && (over_ || now - last_news_ >= std::chrono::milliseconds(50))) {
    last_news_ = now;
    json out = said("tune.measuring");
    out.update(points());
    out.update({{"done", periods_}, {"of", SwingTest::kPeriods}});
    return out;
  }
  if (!over_ || (fit_.valid() && fit_.wait_for(std::chrono::seconds(0)) != std::future_status::ready))
    return std::nullopt;
  return end("");
}

std::optional<json> Measuring::end(const std::string& why) {
  if (told_) return std::nullopt;
  stop(why);
  told_ = true;
  json out = said("tune.measured");
  if (fit_.valid()) {
    const auto fit = fit_.get();
    if (fit) {
      out["fit"] = fit->fit;
      out["plant"] = {{"num", fit->plant.num},     {"den", fit->plant.den},
                      {"delay", fit->plant.delay}, {"speed", 2.0 * std::numbers::pi / test_->period()},
                      {"around", around_},         {"held", held_}};
    }
    if (!fit || fit->fit < 50.0) {
      out.erase("plant");
      why_ = "What was measured doesn't follow what " + name_ +
             " did: something else moves it more. Push harder, or wait "
             "until the loop stands still.";
    }
  }
  if (!out.contains("plant")) out["error"] = why_;
  return out;
}

}  // namespace paperboat::core
