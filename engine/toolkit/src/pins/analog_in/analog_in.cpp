// Analog input: a knob or a sensor with a voltage. In a simulation, its stand-in from 0 to 1.

#include "pins/pins.hpp"

namespace paperboat::toolkit::pins {

void add_analog_in(Registry& registry) {
  Template t = pin_block("analog_in", "Analog input", "Reads a voltage on an analog pin, from 0 to 1.",
                         {{.id = "sim", .stand_in = true}}, {{.id = "y"}}, {pin("pin", "analog")},
                         R"({"t":"line","p":[[20,45],[30,25],[40,25],[50,40],[60,55],[70,55],[80,35]],"stroke":"ink"})",
                         "{pin}");
  t.make = once_per_step(zero_to_one);
  t.code = [](Code& c) {
    c.over_line("pin", "y");
    read_once(c, "y", "analogIn(" + c.pin("pin") + ")");
  };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::pins
