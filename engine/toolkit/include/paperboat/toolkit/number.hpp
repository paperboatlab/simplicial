#pragma once

// The NaN rule (#255): WebAssembly leaves only a NaN's sign and payload free to differ between CPUs, so the run
// core never reads them. Compare doubles with same_number and print them with number_text; scripts/nan_lint.py
// flags the other ways (signbit, copysign, bit casts, hashing a double, printf of a double), each allowed only
// with a `// nan-ok: <why>` beside it.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace paperboat::toolkit {

// Whether two doubles are the same result: any two NaNs are; anything else by its bits (so 0 and -0 differ).
inline bool same_number(double a, double b) {
  if (std::isnan(a) || std::isnan(b)) return std::isnan(a) && std::isnan(b);
  return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);  // nan-ok: NaNs handled above
}

// A double as printf's "%.<precision>g" does, but any NaN is "nan", never "-nan".
inline std::string number_text(double x, int precision = 6) {
  if (std::isnan(x)) return "nan";
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.*g", precision, x);  // nan-ok: NaNs handled above
  return buf;
}

}  // namespace paperboat::toolkit
