// What a monitor of a station shows and keeps: its input, whatever that is called, or the number it computes from it.
#include <catch2/catch_test_macros.hpp>

#include <span>
#include <string>
#include <utility>
#include <vector>

#include "paperboat/core/run.hpp"
#include "paperboat/core/sample.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;

namespace {

struct Shows final : tk::Block {
  tk::Values step(const tk::Context&, const tk::Values&) override { return {}; }
};

// The level in per cent of 2 m.
struct Percent final : tk::Block {
  tk::Values step(const tk::Context&, const tk::Values& in) override {
    return {{"value", 50 * tk::get_or(in, "level")}};
  }
};

const tk::Catalog& catalog() {
  static const tk::Registry registry = [] {
    tk::Registry r = rig::registry();
    const auto monitor = [&]<class T>(T*, std::string type, std::vector<tk::PortDef> inputs) {
      r.add(tk::define_block<T>("rig", {.type = type,
                                        .label = type,
                                        .kind = tk::Kind::Monitor,
                                        .inputs = std::move(inputs),
                                        .instrument = "graph"}));
    };
    monitor(static_cast<Shows*>(nullptr), "gauge", {{"angle"}});
    monitor(static_cast<Shows*>(nullptr), "two", {{"angle"}, {"in"}});
    monitor(static_cast<Percent*>(nullptr), "percent", {{"level"}});
    return r;
  }();
  static const tk::Catalog c =
      tk::load_descriptor("domain = \"rig\"\nimport = [\"base\", \"math\", \"signal\", \"board\"]\n", registry);
  return c;
}

struct Seen {
  std::vector<double> values;
  json last;  // the last sample as the page gets it
};

// What the monitor shows of a Ramp from 0, 1 a second, wired into its input `input`.
Seen shown(const std::string& type, const std::string& input) {
  const core::Station station{
      .engine = "test", .catalog = &catalog(), .run = {.dt = 1, .duration = 3, .real_time = false}};
  const json graph = {{"nodes", json::array({json{{"id", "ramp"}, {"type", "ramp"}, {"params", {{"slope", 1}}}},
                                             json{{"id", "shows"}, {"type", type}}})},
                      {"edges", json::array({json{{"from", {"ramp", "y"}}, {"to", {"shows", input}}}})}};
  Seen seen;
  const auto status = core::run(
      "r", graph, nullptr, station, [](const json&) {}, nullptr, {}, nullptr, nullptr, nullptr, nullptr, nullptr,
      [&](std::span<const core::Sample> samples) {
        for (const auto& s : samples)
          if (s.node == "shows") {
            seen.values.push_back(std::get<double>(s.v));
            seen.last = core::signal_message(s);
          }
      });
  REQUIRE(status == "done");
  return seen;
}

}  // namespace

TEST_CASE("a monitor shows its input, whatever the input is called") {
  CHECK(shown("graph", "in").values == std::vector<double>{0, 1, 2, 3});
  CHECK(shown("gauge", "angle").values == std::vector<double>{0, 1, 2, 3});
  // of two it is `in`, and nothing wired there reads 0
  CHECK(shown("two", "in").values == std::vector<double>{0, 1, 2, 3});
  CHECK(shown("two", "angle").values == std::vector<double>{0, 0, 0, 0});
}

TEST_CASE("a number that a monitor computes doesn't say the unit of what goes in") {
  const auto percent = shown("percent", "level");
  CHECK(percent.values == std::vector<double>{0, 50, 100, 150});
  CHECK(percent.last["components"] == json::array({json{{"id", "value"}}}));
  CHECK_FALSE(shown("gauge", "angle").last.contains("components"));
}
