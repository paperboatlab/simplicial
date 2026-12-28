// Distance sensor: an HC-SR04, in metres. In a simulation, its stand-in.

#include <stdexcept>

#include "pins.hpp"

namespace paperboat::toolkit::blocks_for_arduino {

void add_distance(Registry& registry) {
  Template t = pin_block(
      "distance", "Distance sensor", "Measures a distance with an ultrasonic sensor (HC-SR04), in metres.",
      {{.id = "sim", .unit = "m", .stand_in = true}}, {{.id = "y", .unit = "m"}},
      {pin("trigger", "digital", kDigitalPins, "2"), pin("echo", "digital", kDigitalPins, "3")},
      R"({"t":"line","p":[[25,20],[25,55]],"stroke":"ink"},{"t":"line","p":[[40,25],[45,35],[40,50]],"stroke":"ink"},{"t":"line","p":[[55,20],[65,35],[55,55]],"stroke":"ink"})",
      "{trigger}, {echo}");
  t.make = once_per_step([](double metres) { return metres; });
  t.code = [](Code& c) {
    const std::string &trigger = kDigitalPins[c.choice("trigger")], &echo = kDigitalPins[c.choice("echo")];
    if (trigger == echo) throw std::invalid_argument("trigger and echo are the same pin");
    const std::string sensor = c.object("Distance", trigger + ", " + echo);
    c.setup(sensor + ".begin();");
    read_once(c, "y", sensor + ".metres()");
  };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::blocks_for_arduino
