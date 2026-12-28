// What the pin blocks share: the pins of an Arduino Uno that a setting may name (0 and 1 are the line to the computer),
// the look of their plates, and how one runs in a simulation.
#pragma once

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <paperboat/toolkit/code.hpp>
#include <paperboat/toolkit/registry.hpp>

namespace paperboat::toolkit::blocks_for_arduino {

inline const std::vector<std::string> kAnalogPins = {"A0", "A1", "A2", "A3", "A4", "A5"};
inline const std::vector<std::string> kDigitalPins = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13"};
inline const std::vector<std::string> kPwmPins = {"3", "5", "6", "9", "10", "11"};
inline const std::vector<std::string> kInterruptPins = {"2", "3"};  // where an encoder's A can be

// A setting that names one of `pins`, which a target lists under `kind` (targets/<name>.toml).
inline ParamDef pin(std::string id, std::string kind, const std::vector<std::string>& pins, std::string at) {
  return {.id = std::move(id), .type = "enum", .default_text = std::move(at), .options = pins, .pins = std::move(kind)};
}

// A block of a pin: its plate shows `drawing` (primitives of view.icon) over `words`, its pins.
inline Template pin_block(std::string type, std::string label, std::string description, std::vector<PortDef> inputs,
                          std::vector<PortDef> outputs, std::vector<ParamDef> params, const std::string& drawing,
                          const std::string& words) {
  Template t;
  t.name = "blocks-for-arduino/" + type;
  t.def.type = std::move(type);
  t.def.label = std::move(label);
  t.def.kind = Kind::Function;
  t.def.inputs = std::move(inputs);
  t.def.outputs = std::move(outputs);
  t.def.params = std::move(params);
  t.def.description = std::move(description);
  t.def.view = {.compact = true,
                .icon = nlohmann::json::parse(R"({"w":1,"h":1,"g":[)" + drawing + R"(,{"t":"text","x":50,"y":80,"s":")" +
                                              words + R"(","size":12,"font":"mono","stroke":"ink"}]})")};
  return t;
}

// A pin block in a simulation. A board reads and writes its pins once a step, and so does the block: it has something
// of its own (not stateless()), so the run takes it once at each step of the clock and holds what it gives.
class OncePerStep : public NumericBlock {
 public:
  using Fn = std::function<void(std::span<const double> in, std::span<double> out)>;
  explicit OncePerStep(Fn fn) : fn_(std::move(fn)) {}
  void step_into(const Context&, Ports ports) override { fn_(ports.in, ports.out); }

 private:
  Fn fn_;
};

// A block whose one output is `value` of its one input.
template <typename F>
decltype(Template::make) once_per_step(F value) {
  return [value](const Values&, const Config&) {
    return std::make_unique<OncePerStep>(
        [value](std::span<const double> in, std::span<double> out) { out[0] = value(in[0]); });
  };
}

// ---- in a written program -----------------------------------------------------------------------------------------
// A block writes only its own text: a pin is the list's own word for it, chosen by the setting.

// Gives `reading` at `port`, read once a step: a solver asks in between, and is given what was read.
inline void read_once(Code& c, std::string_view port, const std::string& reading) {
  const std::string sample = c.sampling();
  if (sample.empty()) return c.out(port, reading);
  const std::string held = c.object("float", "0.0f");
  c.out(port, sample + " ? (" + held + " = " + reading + ") : " + held);
}

// Gives `value` at the stand-in's port, taken once a step, and puts it on the pin when the step's blocks are done:
// put(its name) is the line that does.
template <typename Put>
void write_once(Code& c, const std::string& value, Put put) {
  const std::string held = c.object("float", "0.0f"), sample = c.sampling();
  const std::string now = "(" + held + " = " + value + ")";
  c.out("sim", sample.empty() ? now : sample + " ? " + now + " : " + held);
  c.after((sample.empty() ? "" : "if (" + sample + ") ") + put(held) + ";");
}

// What goes out on a PWM pin and comes in on an analog one: 0 to 1, and 0 for what is no number.
inline double zero_to_one(double x) { return x > 0 ? (x < 1 ? x : 1) : 0; }
// A switch: on above a half.
inline double on_or_off(double x) { return x > 0.5 ? 1 : 0; }

}  // namespace paperboat::toolkit::blocks_for_arduino
