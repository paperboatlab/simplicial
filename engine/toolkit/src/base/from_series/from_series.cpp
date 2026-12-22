// base/from_series: plays one signal of a results file (.pbr): a series saved from Julix, a run saved from any app.
// The block reads no file. Its host does, and gives it the samples before the first step (series_data.hpp), so a
// station's module computes the same doubles in both apps.

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "base/from_series/icon.hpp"
#include "base/series_shared.hpp"
#include "common.hpp"
#include "paperboat/toolkit/bases.hpp"
#include "paperboat/toolkit/number.hpp"
#include "paperboat/toolkit/series_data.hpp"

namespace paperboat::toolkit::base {
namespace {

constexpr double kNever = std::numeric_limits<double>::infinity();

SeriesOutside outside(const std::string& mode, const char* param) {
  if (mode == "hold") return SeriesOutside::Hold;
  if (mode == "zero") return SeriesOutside::Zero;
  if (mode == "extrapolate") return SeriesOutside::Extrapolate;
  if (mode == "repeat" && std::string(param) == "after") return SeriesOutside::Repeat;
  throw std::invalid_argument(std::string(param) + ": no mode \"" + mode + "\"");
}

std::string text_of(const Config& text, const std::string& id, const char* fallback = "") {
  const auto it = text.find(id);
  return it == text.end() ? fallback : it->second;
}

class FromSeries final : public Block, public SeriesSource {
 public:
  FromSeries(const Values& params, const Config& text)
      : file_(text_of(text, "file")),
        signal_(text_of(text, "signal")),
        per_column_(text_of(text, "form") == "columns"),
        columns_(parse_series_columns(text_of(text, "columns"))),
        interpolation_(text_of(text, "interpolation", "series")),
        before_(outside(text_of(text, "before", "hold"), "before")),
        after_(outside(text_of(text, "after", "hold"), "after")),
        offset_(get_or(params, "offset", 0.0)),
        breakpoints_(get_or(params, "breakpoints", 1.0) != 0.0) {
    if (interpolation_ != "series" && interpolation_ != "linear" && interpolation_ != "hold")
      throw std::invalid_argument("interpolation: no mode \"" + interpolation_ + "\"");
    if (!std::isfinite(offset_)) throw std::invalid_argument("offset must be finite");
  }

  std::size_t data_columns() const override { return columns_.width(); }
  std::string data_file() const override { return file_; }
  std::string data_signal() const override { return signal_; }

  void set_data(SeriesData data) override {
    const std::size_t width = columns_.width();
    if (data.times.empty() || data.values.size() != data.times.size() * width)
      throw std::invalid_argument("a series needs a time and " + integer_text(width) + " values in each row");
    for (std::size_t i = 0; i < data.times.size(); ++i) {
      // times on the run clock, so the table is read at the very time a sample's breakpoint is
      data.times[i] += offset_;
      if (std::isnan(data.times[i]) || (i > 0 && data.times[i] < data.times[i - 1]))  // nan-ok: refused here
        throw std::invalid_argument("a series' times must not decrease");
    }
    hold_ = interpolation_ == "series" ? data.hold : interpolation_ == "hold";
    values_.assign(width, std::vector<double>(data.times.size()));
    for (std::size_t row = 0; row < data.times.size(); ++row)
      for (std::size_t c = 0; c < width; ++c) values_[c][row] = data.values[row * width + c];
    times_ = std::move(data.times);
  }

  Values step(const Context& ctx, const Values&) override {
    if (times_.empty()) {
      if (file_.empty() || signal_.empty()) throw std::runtime_error("pick a results file (.pbr) and a signal");
      throw std::runtime_error("no samples of signal '" + signal_ + "': this run's host gave none");
    }
    const double t = read_at(ctx.t, ctx.minor);
    const auto value = [&](std::size_t c) { return table_at(times_, values_[c], hold_, t, before_, after_); };
    Values out;
    if (per_column_ && !columns_.names.empty()) {
      for (std::size_t c = 0; c < columns_.width(); ++c) out[columns_.names[c]] = value(c);
    } else if (columns_.width() == 1) {
      out["y"] = value(0);
    } else if (columns_.rows == 1) {
      Vector y(columns_.width());
      for (std::size_t c = 0; c < y.size(); ++c) y[c] = value(c);
      out["y"] = std::move(y);
    } else {
      const std::size_t across = columns_.width() / columns_.rows;
      Table y(columns_.rows, std::vector<double>(across));
      for (std::size_t c = 0; c < columns_.width(); ++c) y[c / across][c % across] = value(c);
      out["y"] = std::move(y);
    }
    return out;
  }

  // The solver steps onto each sample, so it never steps over a corner of the series
  double next_breakpoint(double t) const override { return breakpoints_ ? next_sample(t) : kNever; }

 private:
  // The next sample's time after `t` on the run clock; a repeating series gives its samples again every span
  double next_sample(double t) const {
    if (times_.empty()) return kNever;
    if (t < times_.back()) return *std::upper_bound(times_.begin(), times_.end(), t);
    const double first = times_.front(), span = times_.back() - first;
    if (after_ != SeriesOutside::Repeat || !(span > 0) || !std::isfinite(span)) return kNever;
    for (double k = std::floor((t - first) / span);; k += 1) {
      const auto it = std::upper_bound(times_.begin(), times_.end(), t - k * span);
      if (it != times_.end() && *it + k * span > t) return *it + k * span;
      if (k * span > t - first + span) return kNever;  // beyond the doubles' precision
    }
  }

  // The time the table is read at (#158, as signal/pulse's edges). A step that lands on a sample reads that sample;
  // the points a solver tries at a step's start and end read just past the one and just before the other, so a held
  // series' jump stays on its sample.
  double read_at(double t, bool minor) {
    const double eps = 1e-9 * std::max(1.0, std::abs(t));
    // a held sample that repeats is reached through a remainder, so it is read past its rounding
    const auto margin = [&](double b) {
      const bool repeated = after_ == SeriesOutside::Repeat && b > times_.back();
      return hold_ && repeated ? 1e-12 * std::max(1.0, std::abs(b)) : 0.0;
    };
    if (!minor) {
      const double b = next_sample(t - 2 * eps);
      at_ = b <= t + eps ? b : -kNever;
      next_ = next_sample(std::max(t, at_));
      return std::isfinite(at_) ? at_ + margin(at_) : t;
    }
    if (breakpoints_) {
      if (t <= at_ + eps) return std::nextafter(at_ + margin(at_), kNever);
      if (t >= next_ - eps) return std::nextafter(next_ - margin(next_), -kNever);
    }
    return t;
  }

  std::string file_, signal_;
  bool per_column_;
  SeriesColumns columns_;
  std::string interpolation_;
  SeriesOutside before_, after_;
  double offset_;
  bool breakpoints_, hold_ = false;
  std::vector<double> times_;
  std::vector<std::vector<double>> values_;  // a column each
  double at_ = -kNever, next_ = kNever;      // the major step's sample and the one after it
};

}  // namespace

void add_from_series(Registry& registry) {
  Template t;
  t.name = "base/from_series";
  t.def = magic_def(
      "from_series", "From series", {{.name = "port", .outputs = {{"y"}}}, {.name = "columns"}},
      {{.id = "file", .type = "file"},
       {.id = "signal", .type = "text"},
       {.id = "columns", .type = "text"},
       {.id = "unit", .type = "text"},
       {.id = "interpolation", .type = "enum", .default_text = "series", .options = {"series", "linear", "hold"}},
       {.id = "before", .type = "enum", .default_text = "hold", .options = {"hold", "zero", "extrapolate"}},
       {.id = "after", .type = "enum", .default_text = "hold", .options = {"hold", "zero", "extrapolate", "repeat"}},
       {.id = "offset", .default_value = 0.0, .unit = "s"},
       {.id = "sample_time", .default_value = 0.0, .unit = "s"},
       {.id = "sample_offset", .default_value = 0.0, .unit = "s"},
       {.id = "breakpoints", .default_value = 1.0, .type = "boolean"}});
  t.def.kind = Kind::Source;
  t.def.series_from = "columns";
  t.def.sample_time = "continuous";
  t.def.cacheable = false;  // what it plays is a file's samples
  t.def.description = "Plays a signal saved in a results file (.pbr).";
  t.def.view = {.compact = true, .value = "{signal}", .icon = from_series_icon()};
  t.make = [](const Values& params, const Config& text) { return std::make_unique<FromSeries>(params, text); };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::base
