#pragma once

// The block's look on its plate: a record dot and the trace it keeps (tokenized primitives on a 5-grid).
#include <nlohmann/json.hpp>

namespace paperboat::toolkit::base {

inline nlohmann::json to_series_icon() {
  return {
      {"w", 1},
      {"h", 1},
      {"g",
       {{{"t", "ellipse"}, {"x", 10}, {"y", 40}, {"w", 20}, {"h", 20}, {"fill", "ink"}},
        {{"t", "line"}, {"p", {{40, 70}, {55, 40}, {65, 55}, {90, 25}}}, {"stroke", "ink"}, {"weight", "normal"}}}}};
}

}  // namespace paperboat::toolkit::base
