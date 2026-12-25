// math/bessel.

#include <algorithm>
#include <boost/math/special_functions/bessel.hpp>
#include <limits>
#include <string>

#include "common.hpp"
#include "math/arithmetic_shared.hpp"
#include "math/special.hpp"

namespace paperboat::toolkit::math {

namespace {

double bessel(int kind, double order, double u) {
  constexpr double inf = std::numeric_limits<double>::infinity();
  const bool from_0 = kind == 1 || kind == 3;  // Y and K: from u = 0, where they are infinite, up
  if (from_0 && u == 0.0) return kind == 1 ? -inf : inf;
  double y = 0.0;
  switch (kind) {
    case 1: y = boost::math::cyl_neumann(order, u, Quiet{}); break;
    case 2: y = boost::math::cyl_bessel_i(order, u, Quiet{}); break;
    case 3: y = boost::math::cyl_bessel_k(order, u, Quiet{}); break;
    default: y = boost::math::cyl_bessel_j(order, u, Quiet{}); break;
  }
  if (no_value(u, y))
    throw no_value_at(u,
                      "bessel: " + std::string(1, "JYIK"[std::clamp(kind, 0, 3)]) + " of order " + number_text(order),
                      from_0 ? "it needs u of 0 or more" : "below 0 it needs a whole order");
  return y;
}

}  // namespace

void add_bessel(Registry& registry) {
  add_pointwise(registry,
                make_template("math", "bessel", "Bessel", {"u"}, {"y"},
                              {{.id = "order", .default_value = 0.0, .type = "number"},
                               {.id = "kind", .type = "enum", .default_text = "J", .options = {"J", "Y", "I", "K"}}},
                              [](const Values& p, const Config&) {
                                const double order = std::max(0.0, get_or(p, "order", 0.0));
                                const int kind = static_cast<int>(get_or(p, "kind", 0.0));
                                return std::make_unique<Stateless>([order, kind](const Context&, const Values& in) {
                                  const double u = get_or(in, "u");
                                  return Values{{"y", bessel(kind, order, u)}};
                                });
                              },
                              "The Bessel function of u, of the chosen kind and order (Boost.Math).",
                              {.compact = true, .glyph = "{kind}ν", .value = "{kind}{order}"}));
}

}  // namespace paperboat::toolkit::math
