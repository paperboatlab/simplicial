// continuous/transfer_fn: a transfer function H(s) or H(z) from a numerator and a denominator.
//
// The coefficients are in descending powers, as MATLAB's tf() writes them:
//
//   H(s) = (b0 s^m + ... + bm) / (a0 s^n + ... + an)
//   H(z) = (b0 z^m + ... + bm) / (a0 z^n + ... + an)
//
// It is the shared Lti block (continuous/lti.hpp) with its coefficients typed in.

#include "common.hpp"
#include "continuous/lti.hpp"

namespace paperboat::toolkit::continuous {

void add_transfer_fn(Registry& registry) {
  add_lti(
      registry, "transfer_fn", "Transfer function",
      domain_params(
          {{.id = "num", .type = "text", .default_text = "1"}, {.id = "den", .type = "text", .default_text = "1 1"}}),
      [](const Values& p, const Config& c) {
        return in_domain(parse_coefficients(param_text(p, c, "num", "1"), "num"),
                         parse_coefficients(param_text(p, c, "den", "1 1"), "den"), p, c);
      },
      "A transfer function H(s) or H(z) from its numerator and denominator coefficients (descending powers). "
      "s: integrated by the run's solver; z: direct form II transposed.");
}

}  // namespace paperboat::toolkit::continuous
