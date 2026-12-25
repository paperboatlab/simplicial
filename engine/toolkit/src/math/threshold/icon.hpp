#pragma once

// The block's look on its plate: a declarative view.icon (tokenized primitives on a 5-grid).
#include <nlohmann/json.hpp>

namespace paperboat::toolkit::math {

inline nlohmann::json step_icon() {
  return {{"w", 1},
          {"h", 1},
          {"g",
           {{{"t", "line"}, {"p", {{10, 80}, {90, 80}}}, {"stroke", "muted"}},
            {{"t", "line"}, {"p", {{10, 45}, {90, 45}}}, {"stroke", "muted"}, {"dash", "dash"}},  // the level
            {{"t", "line"}, {"p", {{15, 75}, {50, 75}, {50, 20}, {85, 20}}}}}}};
}

}  // namespace paperboat::toolkit::math
