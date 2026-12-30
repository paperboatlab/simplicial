// math/arithmetic.

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

#include "common.hpp"
#include "math/arithmetic_shared.hpp"

namespace paperboat::toolkit::math {

void add_arithmetic(Registry& registry) {
  // math/arithmetic
  add_pointwise(
      registry,
      make_template(
          "math", "arithmetic", "Arithmetic", {"a", "b"}, {"y"},
          {{.id = "op", .type = "enum", .default_text = "+", .options = {"+", "-", "*", "/", "%", "^"}}},
          [](const Values& p, const Config&) {
            int op = static_cast<int>(get_or(p, "op", 0.0));
            return std::make_unique<NumericStateless>(
                [op](const Context&, std::span<const double> in, std::span<double> out) {
                  double a = in[0], b = in[1];
                  double y = 0.0;
                  switch (op) {
                    case 0: y = a + b; break;
                    case 1: y = a - b; break;
                    case 2: y = a * b; break;
                    case 3: y = a / b; break;
                    case 4: y = std::fmod(a, b); break;
                    case 5: y = std::pow(a, b); break;
                    default: y = a + b; break;
                  }
                  out[0] = y;
                },
                0, NumericStateless::Crossings{}, 2);  // a, b
          },
          "Applies an arithmetic operator to a and b. 1 / 0 is Inf, 0 / 0 and a % 0 are NaN: a Clamp on b or an If "
          "avoids them.",
          {.compact = true, .glyph = "{op}", .value = "{op}"}),
      [](Code& c) {
        static constexpr const char* kOperators[] = {" + ", " - ", " * ", " / "};
        const std::string a = c.in("a"), b = c.in("b");
        const std::size_t op = c.choice("op");
        if (op < 4) c.out("y", a + kOperators[op] + b);
        else c.out("y", (op == 4 ? "fmodf(" : "powf(") + a + ", " + b + ")");
      });
}

}  // namespace paperboat::toolkit::math
