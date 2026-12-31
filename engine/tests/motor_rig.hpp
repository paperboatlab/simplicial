#pragma once

// A station with a board in it: a small motor rig, for the tests of the pins its block carries. A driver on D9 (its
// duty, a pin the board drives), the shaft's speed on A0 (of 100 rad/s) and whether it turns on D2 (pins the board
// reads). "load" is an input that is no pin. "speed" is the shaft's in rad/s, and "drive" and "pushed" say what the two
// inputs read as it last moved, none of them a pin: it has no feedthrough, as a motor's shaft has none, so a
// controller's loop through it is no algebraic one.

#include <string>
#include <utility>
#include <vector>

#include "paperboat/toolkit/model.hpp"
#include "paperboat/toolkit/registry.hpp"

namespace motor_rig {

namespace tk = paperboat::toolkit;

struct Motor final : tk::Model {
  explicit Motor(const tk::Values&) : Model({0.0}) {}
  tk::solve::State derivatives(double, const tk::solve::State& x, const tk::Values& in) const override {
    duty_ = tk::get_or(in, "D9");
    load_ = tk::get_or(in, "load");
    return {(100.0 * duty_ - x[0]) / 0.2 - load_};
  }
  tk::Values outputs(double, const tk::solve::State& x, const tk::Values&) const override {
    return {{"D2", x[0]}, {"A0", x[0] / 100}, {"speed", x[0]}, {"drive", duty_}, {"pushed", load_}};
  }
  tk::Values read() const override { return outputs(0, x(), {}); }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }

 private:
  mutable double duty_ = 0, load_ = 0;
};

// A button from D4 to ground, pressed from 0.25 s on, on a pin with its pull-up: D4 is the pin's level, high while the
// button is released.
struct Button final : tk::Model {
  explicit Button(const tk::Values&) : Model({0.0}) {}
  tk::solve::State derivatives(double, const tk::solve::State&, const tk::Values&) const override { return {0.0}; }
  tk::Values outputs(double t, const tk::solve::State&, const tk::Values&) const override {
    return {{"D4", t < 0.25 ? 1.0 : 0.0}};
  }
  tk::Values read() const override { return outputs(0, x(), {}); }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
};

inline tk::ObjectDef motor(const std::string& type, tk::PortDef d9, std::vector<tk::PortDef> outputs) {
  return {.type = type,
          .label = type,
          .block = tk::BlockDef{.type = type,
                                .label = type,
                                .kind = tk::Kind::Source,
                                .inputs = {std::move(d9), {.id = "load"}},
                                .outputs = std::move(outputs)}};
}

// "motor_rig", one as a station that was exported before ports could say their pins ("unsaid_rig"), one with no port
// called like a pin ("plain_rig"), and the button ("button_rig"), in the package "rigs".
inline void add(tk::Registry& r) {
  const tk::PortDef d9{.id = "D9", .pin = "pwm_out"};
  const std::vector<tk::PortDef> out = {{.id = "D2", .pin = "digital_in"},
                                        {.id = "A0", .pin = "analog_in"},
                                        {.id = "speed"},
                                        {.id = "drive"},
                                        {.id = "pushed"}};
  r.add(tk::define_object<Motor>("rigs", motor("motor_rig", d9, out)));
  r.add(tk::define_object<Motor>("rigs", motor("unsaid_rig", {.id = "D9"}, {{"D2"}, {"A0"}, {"drive"}})));
  r.add(tk::define_object<Motor>("rigs", motor("plain_rig", {.id = "duty"}, {{"speed"}})));
  r.add(tk::define_object<Button>("rigs", {.type = "button_rig",
                                           .label = "button_rig",
                                           .block = tk::BlockDef{.type = "button_rig",
                                                                 .label = "button_rig",
                                                                 .kind = tk::Kind::Source,
                                                                 .outputs = {{.id = "D4", .pin = "pullup_in"}}}}));
}

}  // namespace motor_rig
