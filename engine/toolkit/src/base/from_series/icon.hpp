#pragma once

// The block's look on its plate: a held series over the time axis (tokenized primitives on a 5-grid).
#include <nlohmann/json.hpp>

namespace paperboat::toolkit::base {

inline nlohmann::json from_series_icon() {
  return {{"w", 1},
          {"h", 1},
          {"g",
           {{{"t", "line"}, {"p", {{10, 80}, {90, 80}}}, {"stroke", "muted"}},
            {{"t", "line"},
             {"p", {{15, 65}, {35, 65}, {35, 30}, {55, 30}, {55, 50}, {75, 50}, {75, 20}, {85, 20}}},
             {"stroke", "ink"},
             {"weight", "normal"}}}}};
}

}  // namespace paperboat::toolkit::base
