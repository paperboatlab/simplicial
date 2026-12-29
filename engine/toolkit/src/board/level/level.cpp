// board/level.

#include "common.hpp"
#include "board/instruments_shared.hpp"

namespace paperboat::toolkit::board {

void add_level(Registry& registry) {
  auto level = monitor("level", "Level", "level", "Shows a number on the Board, as a bar that fills.");
  level.def.inputs = {{"in", "signal"}};
  level.def.params = {
      {.id = "from", .default_value = 0.0},
      {.id = "to", .default_value = 10.0},
  };
  level.def.view = {
      .compact = true,
      .icon = nlohmann::json::parse(
          R"({"w":1,"h":1,"g":[{"t":"rect","x":40,"y":20,"w":20,"h":60,"corner":"sm","stroke":"muted"},{"t":"rect","x":45,"y":45,"w":10,"h":30,"fill":"ink"}]})")};
  level.make = [](const Values& p, const Config&) {
    check_range(get_or(p, "from", 0.0), get_or(p, "to", 10.0));
    return std::make_unique<Passive>();
  };
  registry.add(std::move(level));
}

}  // namespace paperboat::toolkit::board
