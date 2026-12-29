#pragma once

// board/slider and board/knob: a number a person sets on the Board while a run goes. The two differ only in how they
// look. The range and the step are held here, whoever sends the value.

#include "board/instruments_shared.hpp"
#include "paperboat/toolkit/code.hpp"
#include "paperboat/toolkit/control.hpp"

namespace paperboat::toolkit::board {

class Dial final : public Block {
 public:
  // `step` 0: any value.
  Dial(double from, double to, double step, double initial)
      : from_(from), to_(to), step_(step), value_(held(initial)) {}

  Values step(const Context& ctx, const Values&) override {
    if (const KeySet* keys = ctx.keys_down)
      if (const auto set = control_value(*keys, ctx.node)) value_ = held(*set);
    return {{"y", value_}, {"value", value_}};
  }

 private:
  // The nearest value the dial can stand at, as the kit's Slider and Knob send one: inside the range and on a step
  // counted from `from`. Where the range is no whole number of steps it ends on the last step.
  double held(double value) const {
    const double inside = std::clamp(value, from_, to_);
    if (step_ <= 0) return inside;
    const double last = std::floor((to_ - from_) / step_ + 1e-9);
    const double on_step = std::min(from_ + std::clamp(std::round((inside - from_) / step_), 0.0, last) * step_, to_);
    // one that is on a step already stays as it was sent, not worked out again
    return std::abs(inside - on_step) <= step_ * 1e-9 ? inside : on_step;
  }

  double from_, to_, step_, value_;
};

inline Template dial(std::string type, std::string label, std::string description, nlohmann::json icon) {
  Template t;
  t.name = "board/" + type;
  t.def = {.type = type,
           .label = std::move(label),
           .kind = Kind::Monitor,
           .inputs = {},
           .outputs = {{"y", "signal"}},
           .params =
               {
                   {.id = "from", .default_value = 0.0},
                   {.id = "to", .default_value = 10.0},
                   {.id = "step", .type = "text"},
                   {.id = "initial", .default_value = 0.0},
                   {.id = "unit", .type = "text"},
               },
           .instrument = type,
           .unit_from = "unit",
           .description = std::move(description),
           .view = {.compact = true, .value = "{initial}", .icon = std::move(icon)}};
  t.def.interactive = true;
  t.code = [](Code& c) { c.input_out("y", /*confirmed=*/true); };
  t.make = [](const Values& p, const Config& config) {
    const double from = get_or(p, "from", 0.0), to = get_or(p, "to", 10.0);
    check_range(from, to);
    const auto step = number_or_none(config, "step");
    if (step && !(*step > 0)) throw std::invalid_argument("step must be above 0");
    return std::make_unique<Dial>(from, to, step.value_or(0.0), get_or(p, "initial", 0.0));
  };
  return t;
}

}  // namespace paperboat::toolkit::board
