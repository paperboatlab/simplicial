// Analog input: a knob or a sensor with a voltage, on A0 to A5. In a simulation, its stand-in from 0 to 1.

#include "pins.hpp"

namespace paperboat::toolkit::blocks_for_arduino {

void add_analog_in(Registry& registry) {
  Template t = pin_block(
      "analog_in", "Analog input", "Reads a voltage on an analog pin: 0 at 0 V, 1 at 5 V.", {{.id = "sim", .stand_in = true}},
      {{.id = "y"}}, {pin("pin", "analog", kAnalogPins, "A0")},
      R"({"t":"line","p":[[20,45],[30,25],[40,25],[50,40],[60,55],[70,55],[80,35]],"stroke":"ink"})", "{pin}");
  t.make = once_per_step(zero_to_one);
  t.code = [](Code& c) { read_once(c, "y", "analogIn(" + kAnalogPins[c.choice("pin")] + ")"); };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::blocks_for_arduino
