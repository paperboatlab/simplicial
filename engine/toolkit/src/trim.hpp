#pragma once

#include <string>
#include <string_view>

namespace paperboat::toolkit {

// `s` without the whitespace at either end: the toolkit host's one trim.
inline std::string trimmed(std::string_view s) {
  constexpr std::string_view space = " \t\r\n\f\v";
  const auto first = s.find_first_not_of(space);
  if (first == std::string_view::npos) return {};
  return std::string(s.substr(first, s.find_last_not_of(space) - first + 1));
}

}  // namespace paperboat::toolkit
