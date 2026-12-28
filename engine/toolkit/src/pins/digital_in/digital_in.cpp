// Digital input: a button or a switch. 1 is on: with the pull-up, a switch to ground that is closed. In a simulation,
// its stand-in: on above a half.

#include "pins.hpp"

namespace paperboat::toolkit::blocks_for_arduino {

void add_digital_in(Registry& registry) {
  Template t = pin_block(
      "digital_in", "Digital input", "Reads a button or a switch: on or off.", {{.id = "sim", .stand_in = true}}, {{.id = "y"}},
      {pin("pin", "digital", kDigitalPins, "2"), {.id = "pull_up", .default_value = 1, .type = "boolean"}},
      R"({"t":"line","p":[[20,45],[40,45],[65,25]],"stroke":"ink"},{"t":"line","p":[[65,45],[80,45]],"stroke":"ink"})",
      "{pin}");
  t.make = once_per_step(on_or_off);
  t.code = [](Code& c) {
    const std::string& at = kDigitalPins[c.choice("pin")];
    const bool pull_up = get_or(c.params(), "pull_up", 1) != 0;
    c.setup("inputPin(" + at + (pull_up ? ", true);" : ", false);"));
    // with the pull-up a closed switch holds the pin low
    read_once(c, "y", "digitalIn(" + at + (pull_up ? ") ? 0.0f : 1.0f" : ") ? 1.0f : 0.0f"));
  };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::blocks_for_arduino
