// PWM output: a motor driver, a heater or a dimmed light. In a simulation its stand-in gives what goes out on the pin.

#include "pins.hpp"

namespace paperboat::toolkit::blocks_for_arduino {

void add_pwm_out(Registry& registry) {
  Template t = pin_block(
      "pwm_out", "PWM output", "Drives a motor driver, a heater or a light: 0 is off, 1 is full.", {{.id = "u"}},
      {{.id = "sim", .stand_in = true}}, {pin("pin", "pwm", kPwmPins, "9")},
      R"({"t":"line","p":[[15,55],[15,20],[35,20],[35,55],[45,55],[45,20],[55,20],[55,55],[75,55],[75,20],[80,20],[80,55]],"stroke":"ink"})",
      "{pin}");
  t.make = once_per_step(zero_to_one);
  t.code = [](Code& c) {
    const std::string& at = kPwmPins[c.choice("pin")];
    const std::string u = c.in("u");
    c.setup("pwmPin(" + at + ");");
    write_once(c, u + " > 0.0f ? simplicial::smaller(" + u + ", 1.0f) : 0.0f",
               [&](const std::string& duty) { return "pwmOut(" + at + ", " + duty + ")"; });
  };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::blocks_for_arduino
