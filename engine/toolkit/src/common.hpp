#pragma once

// Private to the toolkit: helpers each package uses to define and register its templates.

#include <algorithm>
#include <cmath>
#include <functional>
#include <span>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "paperboat/toolkit/breaks.hpp"
#include "paperboat/toolkit/registry.hpp"

namespace paperboat::toolkit {

// The sign of a letter to the power −1 (a view.icon): z for one step late, A for a matrix's inverse.
inline nlohmann::json power_icon(const char* letter) {
  const auto text = [](const char* s, int x, int y, int size) {
    return nlohmann::json{{"t", "text"}, {"x", x}, {"y", y}, {"s", s}, {"size", size}, {"font", "mono"}};
  };
  return {{"g", nlohmann::json::array({text(letter, 40, 55, 15), text("−1", 65, 35, 12)})}};
}

// A stateless block: outputs depend only on the clock and the inputs.
class Stateless : public Block {
 public:
  using Fn = std::function<Values(const Context&, const Values&)>;
  using Crossings = std::function<std::vector<double>(const Context&, const Values&)>;
  explicit Stateless(Fn fn, Crossings crossings = {}) : fn_(std::move(fn)), crossings_(std::move(crossings)) {}
  Values step(const Context& ctx, const Values& in) override { return fn_(ctx, in); }
  bool stateless() const override { return true; }
  std::vector<double> zero_crossings(const Context& ctx, const Values& in) const override {
    return crossings_ ? crossings_(ctx, in) : std::vector<double>{};
  }

 private:
  Fn fn_;
  Crossings crossings_;
};

// A block of numbers with no state (#258): `fn` gives its outputs from its inputs, both in port order; `crossings`,
// if given, its `count` zero crossings. The numeric form of Stateless.
class NumericStateless : public NumericBlock {
 public:
  using Fn = std::function<void(const Context&, std::span<const double> in, std::span<double> out)>;
  using Crossings = std::function<void(const Context&, std::span<const double> in, std::span<double> g)>;
  // `reads`: the inputs `fn` takes by their place (NumericBlock::inputs_read); it gives one output.
  explicit NumericStateless(Fn fn, std::size_t count = 0, Crossings crossings = {}, std::size_t reads = 1)
      : fn_(std::move(fn)), count_(count), crossings_(std::move(crossings)), reads_(reads) {}
  std::size_t inputs_read() const override { return reads_; }
  std::size_t outputs_written() const override { return 1; }
  // One that reads which inputs are wired (an unwired one taking a param instead): `fn` on its Ports.
  using PortsFn = std::function<void(const Context&, Ports ports)>;
  static std::unique_ptr<NumericStateless> on_ports(PortsFn fn) {
    auto block = std::make_unique<NumericStateless>(Fn{});
    block->ports_fn_ = std::move(fn);
    return block;
  }
  void step_into(const Context& ctx, Ports ports) override {
    if (ports_fn_) ports_fn_(ctx, ports);
    else fn_(ctx, ports.in, ports.out);
  }
  bool stateless() const override { return true; }
  std::size_t zero_crossing_count() const override { return count_; }
  void zero_crossings_into(const Context& ctx, std::span<const double> in, std::span<double> g) const override {
    if (crossings_) crossings_(ctx, in, g);
  }

 private:
  Fn fn_;
  PortsFn ports_fn_;
  std::size_t count_;
  Crossings crossings_;
  std::size_t reads_;
};

// A <package>/<type> function template with signal ports.
inline Template make_template(const std::string& package, std::string type, std::string label,
                              std::vector<std::string> inputs, std::vector<std::string> outputs,
                              std::vector<ParamDef> params, decltype(Template::make) make, std::string description = {},
                              View view = {}) {
  Template t;
  t.name = package + "/" + type;
  t.def.type = std::move(type);
  t.def.label = std::move(label);
  t.def.kind = Kind::Function;
  for (auto& id : inputs) t.def.inputs.push_back({std::move(id)});
  for (auto& id : outputs) t.def.outputs.push_back({std::move(id)});
  t.def.params = std::move(params);
  t.def.description = std::move(description);
  t.def.view = std::move(view);
  t.make = std::move(make);
  return t;
}

}  // namespace paperboat::toolkit
