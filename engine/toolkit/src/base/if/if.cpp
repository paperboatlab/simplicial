// base/if: If: chooses a value (signal), or a way (step)

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "common.hpp"
#include "paperboat/toolkit/bases.hpp"
#include "base/logic_shared.hpp"

namespace paperboat::toolkit::base {
namespace {

// If, signal form: chooses a or b, passing the value through as it is.
class Choose final : public Block {
 public:
  Values step(const Context&, const Values& in) override {
    const auto pick = in.find(holds(in, "cond") ? "a" : "b");
    if (pick == in.end()) return {{"y", 0.0}};  // the chosen input isn't wired: reads as 0
    return {{"y", pick->second}};
  }
};

}  // namespace

void add_if(Registry& registry) {
  // If: chooses a value (signal), or a way (step).
  Template t;
  t.name = "base/if";
  t.def =
      magic_def("if", "If",
                {{.name = "signal", .inputs = {{"cond"}, {"a", "any"}, {"b", "any"}}, .outputs = {{"y", "any"}}},
                 {.name = "step", .inputs = {{"in", "step"}, {"cond"}}, .outputs = {{"yes", "step"}, {"no", "step"}}}});
  t.def.description = "Picks a or b by a condition; on a Step flow, branches the path.";
  t.make = [](const Values&, const Config&) { return std::make_unique<Choose>(); };
  t.make_step = [](const Values& p, const Config&) {
    return std::make_unique<Branch>([](const Values& in, const Values&) { return holds(in, "cond"); }, p);
  };
  t.def.cacheable = true;  // a pure function of its params and inputs (a run-once reuses it)
  t.code = [](Code& c) { c.out("y", holds(c, "cond") + " ? " + c.in("a") + " : " + c.in("b")); };
  // One arm that picks one of two contacts, moved by the condition (dashed). A Step-flow If keeps its card.
  t.def.view = {
      .compact = true,
      .icon = nlohmann::json::parse(
          R"({"g":[{"t":"ellipse","x":10,"y":15,"w":10,"h":10,"fill":"ink"},{"t":"ellipse","x":10,"y":75,"w":10,"h":10},{"t":"line","p":[[20,20],[75,50]],"weight":"wire"},{"t":"ellipse","x":75,"y":45,"w":10,"h":10},{"t":"line","p":[[45,90],[45,45]],"stroke":"muted","dash":"dash"},{"t":"line","p":[[20,80],[35,80]],"stroke":"muted"}]})")};
  registry.add(std::move(t));
}

}  // namespace paperboat::toolkit::base
