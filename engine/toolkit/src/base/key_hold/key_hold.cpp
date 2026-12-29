// base/key_hold.

#include <string>
#include <utility>

#include "common.hpp"
#include "base/key_shared.hpp"
#include "key_name.hpp"
#include "paperboat/toolkit/code.hpp"

namespace paperboat::toolkit::base {
namespace {

class KeyHold : public Block {
 public:
  explicit KeyHold(std::string key) : key_(std::move(key)) {}
  Values step(const Context& ctx, const Values&) override {
    bool down = ctx.keys_down != nullptr && ctx.keys_down->contains(key_);
    if (down) {
      duration_ += ctx.dt;
    } else {
      duration_ = 0.0;
    }
    return {{"held", down ? 1.0 : 0.0}, {"duration", duration_}};
  }

 private:
  std::string key_;
  double duration_ = 0.0;
};

}  // namespace

void add_key_hold(Registry& registry) {
  Template hold;
  hold.name = "base/key_hold";
  hold.def.type = "key_hold";
  hold.def.label = "Key Hold";
  hold.def.kind = Kind::Function;
  hold.def.outputs = {{.id = "held", .type = "signal"}, {.id = "duration", .type = "signal"}};
  hold.def.description = "Outputs 1 while a key is held, plus the duration in seconds.";
  hold.def.params = {{.id = "key", .default_value = 0.0, .type = "key", .default_text = "Space"}};
  hold.def.view = {
      .compact = true,
      .icon = nlohmann::json::parse(
          R"({"w":1,"h":1,"g":[{"t":"rect","x":5,"y":10,"w":90,"h":50,"corner":"sm"},{"t":"line","p":[[10,50],[90,50]],"weight":"thin"},{"t":"text","x":50,"y":30,"s":"{key:key}","size":12,"font":"mono"},{"t":"line","p":[[10,85],[90,85]],"weight":"thin"},{"t":"line","p":[[10,80],[10,90]]},{"t":"line","p":[[90,80],[90,90]]}]})")};  // Key's cap, and how long it is held
  hold.make = [](const Values&, const Config& config) {
    auto it = config.find("key");
    return std::make_unique<KeyHold>(it == config.end() ? "Space" : key_code(it->second));
  };
  hold.def.cacheable = false;  // reads the keys held in the UI: never reused from an earlier run
  hold.def.interactive = true;
  hold.code = [](Code& c) {
    const std::string held = c.input_out("held", /*confirmed=*/false);
    const std::string kept = c.object("float", "0.0f");
    const std::string count = "(" + kept + " = " + held + " > 0.5f ? " + kept + " + DT : 0.0f)";
    const std::string when = c.sampling();  // once a step, not again where the solver asks in between
    c.out("duration", when.empty() ? count : "(" + when + " ? " + count + " : " + kept + ")");
  };
  registry.add(std::move(hold));
}

}  // namespace paperboat::toolkit::base
