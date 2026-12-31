#pragma once

// Boost.Math's functions as the math blocks give them: at a pole or past the largest number an infinity, as 1 / 0
// is, and where a function has no value a reason in words (Boost's own error names its C++ function).

#include <boost/math/policies/policy.hpp>
#include <cmath>
#include <stdexcept>
#include <string>

#include "paperboat/toolkit/number.hpp"

namespace paperboat::toolkit::math {

// Boost gives NaN or an infinity in place of throwing, and computes in double. Left to itself it takes a double up to
// long double, which in WebAssembly is 128 bits in software: 35 to 170 times slower.
using Quiet =
    boost::math::policies::policy<boost::math::policies::domain_error<boost::math::policies::ignore_error>,
                                  boost::math::policies::pole_error<boost::math::policies::ignore_error>,
                                  boost::math::policies::overflow_error<boost::math::policies::ignore_error>,
                                  boost::math::policies::evaluation_error<boost::math::policies::ignore_error>,
                                  boost::math::policies::promote_double<false>>;

// Whether f(u) = y says that f has no value at u; a NaN that came in goes on as one.
inline bool no_value(double u, double y) { return std::isnan(y) && !std::isnan(u); }

// "bessel: Y of order 0 has no value at u = -1: it needs u of 0 or more"
inline std::invalid_argument no_value_at(double u, const std::string& f, const std::string& needs) {
  return std::invalid_argument(f + " has no value at u = " + number_text(u) + ": " + needs);
}

}  // namespace paperboat::toolkit::math
