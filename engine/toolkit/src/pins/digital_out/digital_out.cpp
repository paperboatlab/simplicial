// Digital output: a light or a relay, on above a half. In a simulation its stand-in gives what the pin is.

#include "pins.hpp"

namespace paperboat::toolkit::blocks_for_arduino {

void add_digital_out(Registry& registry) {
  Template t = pin_block(
      "digital_out", "Digital output", "Switches a light or a relay: on or off.", {{.id = "u"}}, {{.id = "sim", .stand_in = true}},
      {pin("pin", "digital", kDigitalPins, "2")},
      R"({"t":"line","p":[[20,55],[40,55],[40,25],[60,25],[60,55],[80,55]],"stroke":"ink"})", "{pin}");
  t.make = once_per_step(on_or_off);
  t.code = [](Code& c) {
    const std::string& at = kDigitalPins[c.choice("pin")];
    c.setup("outputPin(" + at + ");");
    write_once(c, c.in("u") + " > 0.5f ? 1.0f : 0.0f",
               [&](const std::string& on) { return "digitalOut(" + at + ", " + on + " != 0.0f)"; });
  };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::blocks_for_arduino
