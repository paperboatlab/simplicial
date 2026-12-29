#pragma once

// What a person set a Board control to (a Slider or a Knob: an `input` message with a `value`). A step finds it among
// the keys held (Context::keys_down) as one entry "<node>=<value>", the way a Choice's button is "<node>:<index>": no
// KeyboardEvent.code has a "=" in it.

#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "paperboat/toolkit/block.hpp"

namespace paperboat::toolkit {

// The node whose control an entry sets; "" for a key that is held.
inline std::string_view control_node(std::string_view entry) {
  const auto at = entry.rfind('=');
  return at == std::string_view::npos ? std::string_view() : entry.substr(0, at);
}

// Sets `node`'s control among `keys`, in place of what it was set to.
inline void set_control(KeySet& keys, std::string_view node, double value) {
  std::erase_if(keys, [&](const std::string& entry) { return control_node(entry) == node; });
  keys.insert(std::string(node) + "=" + nlohmann::json(value).dump());
}

// What `node`'s control is set to among `keys`.
inline std::optional<double> control_value(const KeySet& keys, std::string_view node) {
  const std::string start = std::string(node) + "=";
  for (auto it = keys.lower_bound(start); it != keys.end() && it->starts_with(start); ++it) {
    const auto value = nlohmann::json::parse(std::string_view(*it).substr(start.size()), nullptr, false);
    if (value.is_number()) return value.get<double>();
  }
  return std::nullopt;
}

}  // namespace paperboat::toolkit
