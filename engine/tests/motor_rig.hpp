#pragma once

// A station whose inputs and outputs are called like pins: a small motor rig, for the tests of the join by name.
// A driver on D9 (its duty; open, -1: the motor coasts), the shaft's speed on D2 and on A0 (of 100 rad/s). "load" is
// an input that is no pin. "drive" and "pushed" say what its two inputs read as it last moved: it has no feedthrough,
// as a motor's shaft has none, so a controller's loop through it is no algebraic one.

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
    load_ = tk::get_or(in, "load") + tk::get_or(in, "D1");  // the disturbance, by either name
    return {(duty_ < 0 ? 0.0 : (100.0 * duty_ - x[0]) / 0.2) - load_};
  }
  tk::Values outputs(double, const tk::solve::State& x, const tk::Values&) const override {
    return {{"D2", x[0]}, {"A0", x[0] / 100}, {"drive", duty_}, {"pushed", load_}};
  }
  tk::Values read() const override { return outputs(0, x(), {}); }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }

 private:
  mutable double duty_ = 0, load_ = 0;
};

// A button from D4 to ground, pressed from 0.25 s on: D4 reads high only while it is released and the pin is told
// its pull-up is on (-2). "told" is what the pin is told.
struct Button final : tk::Model {
  explicit Button(const tk::Values&) : Model({0.0}) {}
  tk::solve::State derivatives(double, const tk::solve::State&, const tk::Values&) const override { return {0.0}; }
  tk::Values outputs(double t, const tk::solve::State&, const tk::Values& in) const override {
    const double told = tk::get_or(in, "D4");
    return {{"D4", t < 0.25 && told == -2 ? 1.0 : 0.0}, {"told", told}};
  }
  bool feedthrough() const override { return true; }
  tk::Values read() const override { return outputs(0, x(), {}); }
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
};

inline tk::ObjectDef motor(const std::string& type, tk::PortDef d9, std::vector<tk::PortDef> outputs,
                           const std::string& disturbance = "load") {
  return {.type = type,
          .label = type,
          .block = tk::BlockDef{.type = type,
                                .label = type,
                                .kind = tk::Kind::Source,
                                .inputs = {std::move(d9), {.id = disturbance}},
                                .outputs = std::move(outputs)}};
}

// "motor_rig", the same with a D9 two numbers wide ("wide_rig"), one whose disturbance is called D1, as people name
// one ("disturbed_rig"), one with no port called like a pin ("plain_rig"), and the button ("button_rig"), in the
// package "rigs".
inline void add(tk::Registry& r) {
  const std::vector<tk::PortDef> out = {{"D2"}, {"A0"}, {"drive"}, {"pushed"}};
  r.add(tk::define_object<Motor>("rigs", motor("motor_rig", {.id = "D9"}, out)));
  r.add(tk::define_object<Motor>("rigs", motor("wide_rig", tk::vector_port("D9", 2), out)));
  r.add(tk::define_object<Motor>("rigs", motor("disturbed_rig", {.id = "D9"}, out, "D1")));
  r.add(tk::define_object<Motor>("rigs", motor("plain_rig", {.id = "duty"}, {{"speed"}})));
  r.add(tk::define_object<Button>("rigs", {.type = "button_rig",
                                           .label = "button_rig",
                                           .block = tk::BlockDef{.type = "button_rig",
                                                                 .label = "button_rig",
                                                                 .kind = tk::Kind::Source,
                                                                 .inputs = {{"D4"}},
                                                                 .outputs = {{"D4"}, {"told"}}}}));
}

}  // namespace motor_rig
