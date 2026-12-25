// base/delay.

#include <algorithm>
#include <deque>
#include <utility>

#include "common.hpp"

namespace paperboat::toolkit::base {
namespace {

// It gives its state (outputs()), then takes the step's input after the pass (step()), so a loop may pass through it.
// A delay under the clock step acts as one clock step; a delay of 0 passes its input straight through, with feedthrough.
class Delay final : public Block {
 public:
  explicit Delay(double delay_ms) : delay_s_(std::max(0.0, delay_ms / 1000.0)) {}
  bool feedthrough() const override { return delay_s_ == 0.0; }
  Values outputs() const override { return {{"y", current_}}; }

  Values step(const Context& ctx, const Values& in) override {
    const auto it = in.find("in");
    if (delay_s_ == 0.0) return {{"y", it == in.end() ? Value{0.0} : it->second}};
    if (it != in.end()) buffer_.emplace_back(ctx.t + delay_s_, it->second);
    while (!buffer_.empty() && buffer_.front().first <= ctx.t + ctx.dt + 1e-9) {  // due at the next step
      current_ = std::move(buffer_.front().second);
      buffer_.pop_front();
    }
    return outputs();
  }

 private:
  double delay_s_;
  Value current_{0.0};
  std::deque<std::pair<double, Value>> buffer_;  // (when it is due, the value), oldest first
};

}  // namespace

void add_delay(Registry& registry) {
  // base/delay
  Template del;
  del.name = "base/delay";
  del.def.type = "delay";
  del.def.label = "Delay";
  del.def.kind = Kind::Function;
  del.def.inputs = {{.id = "in", .type = "any"}};
  del.def.outputs = {{.id = "y", .type = "any"}};
  del.def.params = {{.id = "delay", .default_value = 1000.0, .type = "number", .unit = "ms"}};
  del.def.description = "Delays values by delay milliseconds.";
  del.def.view = {.compact = true, .glyph = "Δt", .value = "{delay} ms"};
  del.make = [](const Values& params, const Config&) {
    return std::make_unique<Delay>(get_or(params, "delay", 1000.0));
  };
  registry.add(std::move(del));
}

}  // namespace paperboat::toolkit::base
