// board/slider.

#include "board/dial.hpp"

namespace paperboat::toolkit::board {

void add_slider(Registry& registry) {
  registry.add(dial(
      "slider", "Slider", "A number you set on the Board during a run, on a slider.",
      nlohmann::json::parse(
          R"({"w":1,"h":1,"g":[{"t":"line","p":[[20,50],[80,50]],"stroke":"muted"},{"t":"line","p":[[20,50],[50,50]]},{"t":"rect","x":50,"y":35,"w":10,"h":30,"corner":"sm","fill":"raised"}]})")));
}

}  // namespace paperboat::toolkit::board
