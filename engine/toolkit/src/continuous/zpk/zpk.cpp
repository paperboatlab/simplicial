// continuous/zpk: a transfer function from its zeros, poles and gain, k Π(s − z) / Π(s − p).
// Roots are written "-1 -2+3j -2-3j" (i works for j); complex ones come in conjugate pairs.

#include "common.hpp"
#include "continuous/lti.hpp"

namespace paperboat::toolkit::continuous {

void add_zpk(Registry& registry) {
  add_lti(
      registry, "zpk", "Zero-pole-gain",
      domain_params({{.id = "zeros", .type = "text", .default_text = ""},
                     {.id = "poles", .type = "text", .default_text = "-1"},
                     {.id = "gain", .default_value = 1.0}}),
      [](const Values& p, const Config& c) {
        Coefficients num = poly_from_roots(parse_roots(param_text(p, c, "zeros", ""), "zeros"), "zeros");
        for (double& v : num) v *= get_or(p, "gain", 1.0);
        return in_domain(std::move(num),
                         poly_from_roots(parse_roots(param_text(p, c, "poles", "-1"), "poles"), "poles"), p, c);
      },
      "A transfer function from its zeros, poles and gain: k Π(s − z) / Π(s − p). Roots like -1 or -2+3j.");
}

}  // namespace paperboat::toolkit::continuous
