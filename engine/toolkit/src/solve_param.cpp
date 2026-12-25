#include "paperboat/toolkit/block.hpp"
#include "paperboat/toolkit/solve.hpp"

#include <utility>
#include <vector>

namespace paperboat::toolkit::solve {

ParamDef param(std::string fallback) {
  std::vector<std::string> options = {"auto"};
  for (auto& name : integrating()) options.push_back(std::move(name));
  return {.id = "solver", .type = "enum", .default_text = std::move(fallback), .options = std::move(options)};
}

}  // namespace paperboat::toolkit::solve
