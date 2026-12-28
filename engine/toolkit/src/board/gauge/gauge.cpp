// board/gauge.

#include "common.hpp"
#include "board/instruments_shared.hpp"

namespace paperboat::toolkit::board {

void add_gauge(Registry& registry) {
  auto gauge = monitor("gauge", "Gauge", "gauge", "Shows a number on the Board, on a dial with a needle.");
  gauge.def.inputs = {{"in", "signal"}};
  gauge.def.params = {
      {.id = "from", .default_value = 0.0},
      {.id = "to", .default_value = 10.0},
      {.id = "red_from", .type = "text"},
      {.id = "full_turn", .default_value = 0.0, .type = "boolean"},
  };
  gauge.def.view = {
      .compact = true,
      .icon = nlohmann::json::parse(
          R"({"w":1,"h":1,"g":[{"t":"arc","x":20,"y":35,"w":60,"h":60,"a0":0,"a1":180,"stroke":"muted"},{"t":"line","p":[[50,65],[65,40]]},{"t":"ellipse","x":45,"y":60,"w":10,"h":10,"fill":"ink"}]})")};
  gauge.make = [](const Values& p, const Config& config) {
    // a full turn is in degrees: From, To and Red from don't count
    if (get_or(p, "full_turn", 0.0) == 0.0) {
      check_range(get_or(p, "from", 0.0), get_or(p, "to", 10.0));
      (void)number_or_none(config, "red_from");
    }
    return std::make_unique<Passive>();
  };
  registry.add(std::move(gauge));
}

}  // namespace paperboat::toolkit::board
