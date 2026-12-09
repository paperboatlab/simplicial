// A toolkit's WebAssembly plugin loaded and run by the engine (simplicial#412): the test toolkit (plugins/abi.cpp) as
// abitest.plugin.wasm (built by the WebAssembly build, PAPERBOAT_TEST_WASM_PLUGINS), against the same toolkit
// registered natively (compiled into this test under another name). A flow run with either gives the same records,
// bit for bit, and the same logs. Skipped in a build without Wasmtime or without the module.
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "paperboat/core/run.hpp"
#include "paperboat/core/sample.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/plugin.hpp"
#include "paperboat/toolkit/plugin_wire.hpp"
#include "paperboat/toolkit/wasm_plugin.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
namespace fs = std::filesystem;
using core::json;

// The test toolkit's register function, compiled in natively (plugins/abi.cpp, renamed for this test).
extern "C" void abitest_native_register(tk::Registry& registry);

namespace {

const fs::path kPlugins = PAPERBOAT_TEST_WASM_PLUGINS;

bool ready() {
  if (!tk::wasm_plugins_available()) {
    SKIP("this build has no Wasmtime (PAPERBOAT_WASMTIME)");
  }
  if (kPlugins.empty() || !fs::is_regular_file(kPlugins / "abitest.plugin.wasm")) {
    SKIP("no abitest.plugin.wasm (PAPERBOAT_TEST_WASM_PLUGINS)");
  }
  return true;
}

const tk::Registry& native_registry() {
  static const tk::Registry r = [] {
    tk::Registry made = tk::builtins();
    abitest_native_register(made);
    return made;
  }();
  return r;
}

const tk::Registry& wasm_registry() {
  static const tk::Registry r = [] {
    tk::Registry made = tk::builtins();
    const auto loads = tk::load_plugins(made, {kPlugins});
    REQUIRE(loads.size() == 1);
    CHECK(loads[0].name == "abitest");
    CHECK(loads[0].wasm);
    CHECK(loads[0].message == "");
    REQUIRE(loads[0].ok);
    return made;
  }();
  return r;
}

const char* kDescriptor = "domain = \"abi\"\nimport = [\"base\", \"math\", \"signal\", \"board\", \"step\", \"abitest\"]\n";

struct Run {
  std::vector<std::string> records;  // node, t and value bits
  std::vector<std::string> logs;
  std::string status;
};

std::string bits(double v) {
  unsigned long long b;
  std::memcpy(&b, &v, sizeof b);
  return std::to_string(b);
}

Run run(const tk::Registry& registry, const json& graph, double duration, double dt = 0.01) {
  const tk::Catalog catalog = tk::load_descriptor(kDescriptor, registry);
  const core::Station station{.engine = "abi", .catalog = &catalog, .run = {.dt = dt, .duration = duration, .real_time = false}};
  Run out;
  out.status = core::run(
      "r", graph, nullptr, station,
      [&](const json& m) {
        if (m.value("type", "") == "log") out.logs.push_back(m.value("node", "") + " " + m.value("level", "") + " " + m.value("text", ""));
      },
      nullptr, {}, nullptr, nullptr, nullptr, nullptr, nullptr, [&](std::span<const core::Sample> samples) {
        for (const auto& s : samples) {
          std::string v;
          if (const double* d = std::get_if<double>(&s.v)) v = bits(*d);
          out.records.push_back(std::string(s.node) + " " + bits(s.t) + " " + v);
        }
      });
  return out;
}

json node(const std::string& id, const std::string& type, json params = json::object()) {
  return {{"id", id}, {"type", type}, {"params", std::move(params)}};
}
json edge(const std::string& from, const std::string& out, const std::string& to, const std::string& in) {
  return {{"from", {from, out}}, {"to", {to, in}}};
}

// A sine through the numeric amplify block, and into the tank (a state the run's solver integrates, logs on each step).
json signal_flow() {
  return {{"nodes", {node("s", "sine"), node("k", "amplify", {{"k", 3}}), node("i", "tank", {{"a", 2}}), node("g1", "graph"),
                     node("g2", "graph")}},
          {"edges", {edge("s", "y", "k", "u"), edge("k", "y", "g1", "in"), edge("s", "y", "i", "u"), edge("i", "y", "g2", "in")}}};
}

}  // namespace

TEST_CASE("a WebAssembly plugin's templates are the toolkit's own", "[wasm-plugin]") {
  if (!ready()) return;
  const auto ours = native_registry().package("abitest");
  REQUIRE(ours.size() == wasm_registry().package("abitest").size());
  for (const tk::Template* t : ours) {
    INFO(t->name);
    const tk::Template* w = wasm_registry().find(t->name);
    REQUIRE(w);
    CHECK(tk::plugin_wire::def_json(t->def) == tk::plugin_wire::def_json(w->def));
    CHECK(static_cast<bool>(t->make) == static_cast<bool>(w->make));
    CHECK(static_cast<bool>(t->make_step) == static_cast<bool>(w->make_step));
    CHECK(static_cast<bool>(t->check) == static_cast<bool>(w->check));
  }
  // its check runs in the module, with the toolkit's message
  const tk::Template& tank = *wasm_registry().find("abitest/tank");
  CHECK_NOTHROW(tank.check(tank.def, {}));
  tk::BlockDef bare = tank.def;
  bare.params.clear();
  CHECK_THROWS_WITH(tank.check(bare, {}), "tank needs a param");
}

TEST_CASE("a flow with a WebAssembly plugin's blocks gives the native plugin's records, bit for bit", "[wasm-plugin]") {
  if (!ready()) return;
  const Run native = run(native_registry(), signal_flow(), 1.0);
  const Run wasm = run(wasm_registry(), signal_flow(), 1.0);
  INFO((native.logs.empty() ? std::string() : native.logs.back()));
  REQUIRE(native.status == "done");
  CHECK(wasm.status == "done");
  CHECK(native.records.size() > 100);
  CHECK(wasm.records == native.records);
  CHECK(wasm.logs == native.logs);
}

TEST_CASE("a WebAssembly plugin's step runs in a Step flow as the native one", "[wasm-plugin]") {
  if (!ready()) return;
  const json flow = {{"flow", "step"},
                     {"nodes", {node("start", "start"), node("c", "constant", {{"value", 7}}), node("t", "take"), node("g", "graph"),
                                node("stop", "stop")}},
                     {"edges", {edge("start", "next", "t", "in"), edge("c", "y", "t", "x"), edge("t", "out", "stop", "in"),
                                edge("t", "took", "g", "in")}}};
  const Run native = run(native_registry(), flow, 1.0, 0.1);
  const Run wasm = run(wasm_registry(), flow, 1.0, 0.1);
  CHECK(wasm.status == native.status);
  CHECK(wasm.records == native.records);
}

TEST_CASE("a WebAssembly plugin's failures are the toolkit's, and what can't load is reported", "[wasm-plugin]") {
  if (!ready()) return;
  // a block that throws: the run fails with its message, as natively
  const json flow = {{"nodes", {node("c", "constant"), node("i", "tank"), node("g", "graph")}},
                     {"edges", {edge("c", "y", "i", "u"), edge("i", "y", "g", "in")}}};
  const tk::Catalog catalog = tk::load_descriptor(kDescriptor, wasm_registry());
  auto made = catalog.find("tank")->make({{"a", 1.0}}, {});
  CHECK_THROWS_WITH(made->step(tk::Context{}, {{"say", std::string("throw")}}), "told to throw at t = 0.000000");
  // a handle can't leave the module
  auto image = catalog.find("image")->make({}, {});
  CHECK_THROWS_AS(image->step(tk::Context{}, {}), tk::plugin_wire::Unsupported);
  // not a module, and a module that isn't a plugin: reported, never fatal
  const fs::path dir = fs::temp_directory_path() / "pb-wasm-plugin-test";
  fs::create_directories(dir);
  std::ofstream(dir / "junk.plugin.wasm") << "not wasm";
  tk::Registry r = tk::builtins();
  const auto loads = tk::load_plugins(r, {dir});
  REQUIRE(loads.size() == 1);
  CHECK_FALSE(loads[0].ok);
  CHECK(loads[0].message.starts_with("not a WebAssembly module"));
  fs::remove_all(dir);
}

TEST_CASE("the cost of a call into a WebAssembly plugin, per tick", "[wasm-plugin][.timing]") {
  if (!ready()) return;
  // hidden ([.timing]): `paperboat_wasm_plugin_tests "[.timing]"` prints the time per step of a flow of 20 amplify blocks in a
  // chain, native and WebAssembly, for simplicial#412's report
  json nodes = json::array({node("s", "sine")}), edges = json::array();
  std::string last = "s";
  for (int i = 0; i < 20; ++i) {
    const std::string id = "k" + std::to_string(i);
    nodes.push_back(node(id, "amplify", {{"k", 1.0001}}));
    edges.push_back(edge(last, "y", id, "u"));
    last = id;
  }
  nodes.push_back(node("g", "graph"));
  edges.push_back(edge(last, "y", "g", "in"));
  const json flow = {{"nodes", nodes}, {"edges", edges}};
  const auto time = [&](const tk::Registry& r) {
    const auto start = std::chrono::steady_clock::now();
    const Run out = run(r, flow, 100.0, 0.001);  // 100 001 steps
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    REQUIRE(out.status == "done");
    return s / 100001 * 1e6;
  };
  (void)time(native_registry());
  (void)time(wasm_registry());
  const double native = time(native_registry()), wasm = time(wasm_registry());
  std::printf("per step, 20 numeric amplify blocks: native %.2f us, WebAssembly %.2f us; per call %.3f us more\n", native, wasm,
              (wasm - native) / 20);
}
