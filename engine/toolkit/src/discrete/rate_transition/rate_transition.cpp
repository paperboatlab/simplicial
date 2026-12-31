// discrete/rate_transition: between rates, as Simulink's Rate Transition: it takes its input at its own hits
// (every sample_time s, with sample_offset; 0: the clock step) and holds it (`hold`, Simulink's data integrity
// only), or gives the one it took at its previous hit (`delay`, Simulink's deterministic transfer: one period
// late, its initial value first). With `delay` it has no feedthrough, so a loop between rates may pass through it.

#include <memory>
#include <stdexcept>
#include <string>

#include "continuous/matrix.hpp"
#include "discrete/rate.hpp"
#include "paperboat/toolkit/code.hpp"

namespace paperboat::toolkit::discrete {
namespace {

class RateTransition final : public NumericBlock {  // input u, output y
 public:
  RateTransition(bool delay, double initial) : delay_(delay), y_(initial) {}
  bool feedthrough() const override { return !delay_; }
  std::size_t inputs_read() const override { return 1; }
  std::size_t outputs_written() const override { return 1; }
  void outputs_into(std::span<double> out) const override { out[0] = y_; }
  // at its hits (the run holds its output between): hold gives its input now; delay takes it after the pass, so
  // what it gives at a hit is what it took at the previous one
  void step_into(const Context&, Ports ports) override {
    y_ = ports.in[0];
    if (!delay_) ports.out[0] = y_;
  }

 private:
  bool delay_;
  double y_;
};

}  // namespace

void add_rate_transition(Registry& registry) {
  auto t = make_template(
      "discrete", "rate_transition", "Rate transition", {"u"}, {"y"},
      with_rate({{.id = "mode", .type = "enum", .default_text = "hold", .options = {"hold", "delay"}},
                 {.id = "initial", .default_value = 0.0}},
                0.1),
      [](const Values& p, const Config& c) -> std::unique_ptr<Block> {
        period_of(p, 0.1);
        return std::make_unique<RateTransition>(
            continuous::enum_text(p, c, "mode", {"hold", "delay"}, "hold") == "delay", get_or(p, "initial"));
      },
      "Between rates: takes its input at its own hits and holds it, or (delay) gives the one from its previous hit. "
      "initial is what it gives before its first: with hold only when sample_offset is above 0.");
  // hold is a Zero-order hold's line in the program, delay a Unit delay's
  t.code = [](Code& c) {
    if (c.choice("mode") == 0) {
      c.out("y", c.in("u"));
      return;
    }
    const std::string kept = c.object("float", literal(get_or(c.params(), "initial")));
    c.out("y", kept);
    const std::string when = c.sampling();
    c.after((when.empty() ? "" : "if (" + when + ") ") + kept + " = " + c.in("u") + ";");
  };
  t.def.elementwise = true;
  t.def.view = {
      .compact = true,
      .value = "{sample_time} s",
      .icon = nlohmann::json::parse(
          R"({"g":[{"t":"line","p":[[10,85],[90,85]],"stroke":"muted"},{"t":"line","p":[[10,75],[20,75],[20,65],[30,65],[30,55],[40,55],[40,45],[50,45]]},{"t":"line","p":[[50,45],[50,30],[70,30],[70,15],[90,15]],"weight":"wire"}]})")};
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::discrete
