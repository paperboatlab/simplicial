// board/knob.

#include "board/dial.hpp"

namespace paperboat::toolkit::board {

void add_knob(Registry& registry) {
  registry.add(dial(
      "knob", "Knob", "A number you set on the Board during a run, on a knob.",
      nlohmann::json::parse(
          R"({"w":1,"h":1,"g":[{"t":"arc","x":25,"y":25,"w":50,"h":50,"a0":-45,"a1":225,"stroke":"muted"},{"t":"ellipse","x":35,"y":35,"w":30,"h":30},{"t":"line","p":[[50,50],[60,35]]}]})")));
}

}  // namespace paperboat::toolkit::board
