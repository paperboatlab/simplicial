#include "paperboat/toolkit/code.hpp"

#include <charconv>
#include <cmath>

namespace paperboat::toolkit {

std::string literal(double x) {
  const auto f = static_cast<float>(x);
  if (std::isnan(f)) return "NAN";
  if (std::isinf(f)) return f < 0 ? "-INFINITY" : "INFINITY";
  char text[32];  // the shortest that reads back as f, never a locale's
  std::string out(text, std::to_chars(text, text + sizeof text, f).ptr);
  if (out.find_first_of(".e") == std::string::npos) out += ".0";
  return out + "f";
}

}  // namespace paperboat::toolkit
