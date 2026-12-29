#pragma once

// Shared by several board blocks.

#include <cstdlib>
#include <optional>

#include "common.hpp"

namespace paperboat::toolkit::board {

struct Passive final : Block {
  Values step(const Context&, const Values&) override { return {}; }
};

inline Template monitor(std::string type, std::string label, std::string instrument, std::string description) {
  Template t;
  t.name = "board/" + type;
  t.def = {.type = std::move(type),
           .label = std::move(label),
           .kind = Kind::Monitor,
           .inputs = {{"in", "any"}},
           .outputs = {},
           .params = {},
           .instrument = std::move(instrument),
           .description = std::move(description)};
  t.make = [](const Values&, const Config&) { return std::make_unique<Passive>(); };
  return t;
}

// A text setting that holds a number or nothing (a Slider's step, a Gauge's red_from).
inline std::optional<double> number_or_none(const Config& config, const char* id) {
  const auto at = config.find(id);
  if (at == config.end() || at->second.find_first_not_of(' ') == std::string::npos) return std::nullopt;
  const char* text = at->second.c_str();
  char* end = nullptr;
  const double value = std::strtod(text, &end);
  const bool read = end != text && std::string_view(end).find_first_not_of(' ') == std::string_view::npos;
  if (!read || !std::isfinite(value))
    throw std::invalid_argument(std::string(id) + ": \"" + at->second + "\" is not a number");
  return value;
}

// From and To of a control or a reader: a range that goes up.
inline void check_range(double from, double to) {
  if (!(from < to)) throw std::invalid_argument("from must be below to");
}

}  // namespace paperboat::toolkit::board
