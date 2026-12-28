// math/gain.

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

#include "common.hpp"
#include "math/gain/icon.hpp"
#include "math/arithmetic_shared.hpp"

namespace paperboat::toolkit::math {

void add_gain(Registry& registry) {
  auto gain = make_template(
      "math", "gain", "Gain", {"u"}, {"y"}, {{"k", 1.0}},
      [](const Values& p, const Config&) {
        const double k = get_or(p, "k");
        return std::make_unique<NumericStateless>(
            [=](const Context&, std::span<const double> in, std::span<double> out) { out[0] = k * in[0]; });
      },
      "Multiplies its input by k.", {.compact = true, .glyph = "gain", .value = "{k}", .icon = gain_icon()});
  gain.code = [](Code& c) { c.out("y", c.value("k") + " * " + c.in("u")); };
  add_pointwise(registry, std::move(gain));
}

}  // namespace paperboat::toolkit::math
