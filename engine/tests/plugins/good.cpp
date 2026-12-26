// A plugin for plugin_test.cpp: one template, registered at load.
#include <paperboat/toolkit/output.hpp>
#include <paperboat/toolkit/plugin.hpp>

namespace {
// A block that asks where it may write, as a toolkit's Save does: the host's rule has to reach a plugin's call.
struct Asks final : paperboat::toolkit::Block {
  static constexpr bool values_ports = true;
  paperboat::toolkit::Values step(const paperboat::toolkit::Context&, const paperboat::toolkit::Values&) override {
    paperboat::toolkit::output_file("from-a-plugin");
    return {};
  }
};
void add(paperboat::toolkit::Registry& r) {
  paperboat::toolkit::Template t;
  t.name = "plugintest/one";
  t.def.type = "one";
  r.add(std::move(t));
  r.add(paperboat::toolkit::define_block<Asks>("plugintest", {.type = "asks", .label = "Asks"}));
}
}  // namespace

PAPERBOAT_TOOLKIT_PLUGIN(add)
