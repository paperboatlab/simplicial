// Encoder: the angle and the speed of a shaft, from a quadrature encoder on two pins. In a simulation its stand-in is
// the shaft's speed in rad/s, and the angle is how far it has turned since the start.

#include <cmath>
#include <stdexcept>

#include <paperboat/toolkit/number.hpp>

#include "pins.hpp"

namespace paperboat::toolkit::blocks_for_arduino {
namespace {

class Shaft final : public NumericBlock {  // input sim; outputs angle, speed
 public:
  void step_into(const Context& ctx, Ports ports) override {
    const double speed = ports.in[0];
    if (turning_) angle_ += (before_ + speed) / 2 * ctx.dt;
    turning_ = true;
    before_ = speed;
    ports.out[0] = angle_;
    ports.out[1] = speed;
  }

 private:
  double angle_ = 0, before_ = 0;
  bool turning_ = false;
};

}  // namespace

void add_encoder(Registry& registry) {
  Template t = pin_block(
      "encoder", "Encoder", "Counts the pulses of a shaft encoder: its angle and its speed.",
      {{.id = "sim", .unit = "rad/s", .stand_in = true}}, {{.id = "angle", .unit = "rad"}, {.id = "speed", .unit = "rad/s"}},
      {pin("a", "interrupt", kInterruptPins, "2"), pin("b", "digital", kDigitalPins, "3"), {.id = "pulses", .default_value = 360}},
      R"({"t":"ellipse","x":30,"y":10,"w":40,"h":45,"stroke":"ink"},{"t":"line","p":[[50,10],[50,20]],"stroke":"ink"},{"t":"line","p":[[50,45],[50,55]],"stroke":"ink"},{"t":"line","p":[[30,30],[40,30]],"stroke":"ink"},{"t":"line","p":[[60,30],[70,30]],"stroke":"ink"})",
      "{a}, {b}");
  t.make = [](const Values& params, const Config&) {
    const double pulses = get_or(params, "pulses", 360);
    if (!(pulses >= 1 && pulses <= 65535) || pulses != std::floor(pulses))
      throw std::invalid_argument("pulses: expected a whole number from 1 to 65535, per turn");
    return std::make_unique<Shaft>();
  };
  t.code = [](Code& c) {
    const std::string &a = kInterruptPins[c.choice("a")], &b = kDigitalPins[c.choice("b")];
    if (a == b) throw std::invalid_argument("a and b are the same pin");
    const std::string pulses = integer_text(static_cast<long long>(get_or(c.params(), "pulses", 360)));  // made: 1…65535
    const std::string encoder = c.object("Encoder", a + ", " + b + ", " + pulses);
    c.setup(encoder + ".begin();");
    read_once(c, "angle", encoder + ".angle()");
    read_once(c, "speed", encoder + ".speed(DT)");  // once a step: it counts from its call before
  };
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::blocks_for_arduino
