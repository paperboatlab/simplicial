// base/to_series: records its input as a series of the run's results under its name. The run does the recording
// (series_data.hpp), so a station's module keeps the same samples in both apps.

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>

#include "base/to_series/icon.hpp"
#include "common.hpp"
#include "paperboat/toolkit/number.hpp"
#include "paperboat/toolkit/series_data.hpp"

namespace paperboat::toolkit::base {
namespace {

// A count param: a whole number from `least`
std::size_t count_of(const Values& params, const char* id, double fallback, double least) {
  const double x = get_or(params, id, fallback);
  if (!(x >= least && x <= 1e9 && x == std::floor(x)))
    throw std::invalid_argument(std::string(id) + " must be a whole number of at least " +
                                integer_text(static_cast<std::size_t>(least)));
  return static_cast<std::size_t>(x);
}

class ToSeries final : public Block, public SeriesRecorder {
 public:
  ToSeries(const Values& params, const Config& text) {
    const auto text_of = [&](const char* id, const char* fallback) {
      const auto it = text.find(id);
      return it == text.end() ? std::string(fallback) : it->second;
    };
    what_ = {.name = text_of("name", ""),
             .unit = text_of("unit", ""),
             .interpolation = text_of("interpolation", "auto"),
             .file = text_of("file", ""),
             .every = count_of(params, "every", 1.0, 1.0),
             .limit = count_of(params, "limit", 0.0, 0.0)};
    // a signal's id holds no bracket (its elements are named with them)
    if (what_.name.find_first_of("[]\n\r,\"") != std::string::npos)
      throw std::invalid_argument("name: no brackets, commas, quotes or line breaks");
    if (what_.interpolation != "auto" && what_.interpolation != "linear" && what_.interpolation != "hold")
      throw std::invalid_argument("interpolation: no mode \"" + what_.interpolation + "\"");
  }

  SeriesRecording recording() const override { return what_; }

  Values step(const Context&, const Values&) override { return {}; }

 private:
  SeriesRecording what_;
};

}  // namespace

void add_to_series(Registry& registry) {
  Template t;
  t.name = "base/to_series";
  t.def = {
      .type = "to_series",
      .label = "To series",
      .kind = Kind::Monitor,
      .inputs = {{"u", "any"}},
      .outputs = {},
      .params = {{.id = "name", .type = "text"},
                 {.id = "unit", .type = "text"},
                 {.id = "every", .default_value = 1.0},
                 {.id = "limit", .default_value = 0.0},
                 {.id = "sample_time", .default_value = 0.0, .unit = "s"},
                 {.id = "sample_offset", .default_value = 0.0, .unit = "s"},
                 {.id = "interpolation", .type = "enum", .default_text = "auto", .options = {"auto", "linear", "hold"}},
                 {.id = "file", .type = "text"}},
      .instrument = "series",
      .description = "Records its input as a series in the run's results."};
  t.def.whole_vector = true;  // a vector is one sample
  t.def.view = {.compact = true, .value = "{name}", .icon = to_series_icon()};
  t.make = [](const Values& params, const Config& text) { return std::make_unique<ToSeries>(params, text); };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::base
