// Servo: a hobby servo's angle, 0 to 180 degrees. In a simulation its stand-in gives the angle the servo is told.

#include <algorithm>

#include "pins.hpp"

namespace paperboat::toolkit::blocks_for_arduino {

void add_servo(Registry& registry) {
  Template t = pin_block(
      "servo", "Servo", "Turns a hobby servo to an angle, 0 to 180 degrees.", {{.id = "u", .unit = "deg"}},
      {{.id = "sim", .unit = "deg", .stand_in = true}}, {pin("pin", "digital", kDigitalPins, "2")},
      R"({"t":"arc","x":25,"y":15,"w":50,"h":70,"a0":0,"a1":180,"stroke":"ink"},{"t":"line","p":[[50,50],[70,25]],"stroke":"ink"})",
      "{pin}");
  t.make = once_per_step([](double degrees) { return std::min(std::max(degrees, 0.0), 180.0); });
  t.code = [](Code& c) {
    const std::string servo = c.object("Servo", kDigitalPins[c.choice("pin")]);
    c.setup(servo + ".begin();");
    write_once(c, "simplicial::limit(" + c.in("u") + ", 0.0f, 180.0f)",
               [&](const std::string& degrees) { return servo + ".write(" + degrees + ")"; });
  };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::blocks_for_arduino
