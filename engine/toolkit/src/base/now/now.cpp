// base/now.

#include <algorithm>
#include <deque>
#include <utility>

#include "common.hpp"

namespace paperboat::toolkit::base {
namespace {

class Now final : public Block {
 public:
  Values step(const Context& ctx, const Values&) override { return {{"y", ctx.t * 1000.0}}; }
};

}  // namespace

void add_now(Registry& registry) {
  // base/now
  Template now_t;
  now_t.name = "base/now";
  now_t.def.type = "now";
  now_t.def.label = "Now";
  now_t.def.kind = Kind::Source;
  now_t.def.outputs = {{.id = "y", .type = "signal"}};
  now_t.def.description = "The run's time, in milliseconds.";
  now_t.def.view = {
      .compact = true,
      .icon = nlohmann::json::parse(
          R"({"g":[{"t":"ellipse","x":30,"y":5,"w":40,"h":50},{"t":"line","p":[[50,30],[50,15]]},{"t":"line","p":[[50,30],[60,35]]},{"t":"text","x":50,"y":80,"s":"ms","size":12,"font":"mono"}]})")};
  now_t.make = [](const Values&, const Config&) { return std::make_unique<Now>(); };
  now_t.def.cacheable = false;  // reads the clock
  now_t.def.sample_time = "continuous";
  registry.add(std::move(now_t));
}

}  // namespace paperboat::toolkit::base
