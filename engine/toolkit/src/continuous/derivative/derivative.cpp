// continuous/derivative: a filtered derivative, s / (tau s + 1).

#include "common.hpp"
#include "continuous/lti.hpp"

namespace paperboat::toolkit::continuous {

void add_derivative(Registry& registry) {
  add_lti(
      registry, "derivative", "Derivative", {{.id = "tau", .default_value = 0.01, .unit = "s"}},
      [](const Values& p, const Config&) {
        const double tau = get_or(p, "tau", 0.01);
        if (tau <= 0) throw std::invalid_argument("tau: expected more than 0 (a derivative needs a filter)");
        return Design{.num = {1.0, 0.0}, .den = {tau, 1.0}, .from_input = true};
      },
      "The rate of change of its input, filtered: s / (tau s + 1).", false);
}

}  // namespace paperboat::toolkit::continuous
