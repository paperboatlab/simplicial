#pragma once

// Constant's signs, one per type, where its value can't be read (a search row): declarative view.icons (tokenized
// primitives on a 5-grid). On the plate the value itself is drawn.
#include <nlohmann/json.hpp>

namespace paperboat::toolkit::base {

inline nlohmann::json constant_icon() {
  return {{"w", 1},
          {"h", 1},
          {"g",
           {{{"t", "line"}, {"p", {{10, 80}, {90, 80}}}, {"stroke", "muted"}},
            {{"t", "line"}, {"p", {{15, 40}, {85, 40}}}, {"stroke", "ink"}, {"weight", "normal"}}}}};
}

// A few letters, as literal text has them.
inline nlohmann::json letters_icon(const char* letters) {
  return {{"w", 1},
          {"h", 1},
          {"g",
           nlohmann::json::array(
               {{{"t", "text"}, {"x", 50}, {"y", 50}, {"s", letters}, {"size", 15}, {"font", "mono"}}})}};
}

inline nlohmann::json toggle_icon() {
  return {{"w", 1},
          {"h", 1},
          {"g",
           {{{"t", "rect"}, {"x", 25}, {"y", 35}, {"w", 50}, {"h", 30}, {"corner", "md"}},
            {{"t", "ellipse"}, {"x", 50}, {"y", 40}, {"w", 20}, {"h", 20}, {"fill", "ink"}}}}};
}

}  // namespace paperboat::toolkit::base
