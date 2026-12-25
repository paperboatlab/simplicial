// What a Speaker gets of a run: the sound of every clock step, once.

#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "flow_run.hpp"

using Catch::Matchers::WithinAbs;
using flow_run::json;
using flow_run::node;
using flow_run::wire;

TEST_CASE("a Speaker gets the vector of every clock step, once, while a Display gets one a frame") {
  const auto of = [](const json& settings) {
    return flow_run::run(
        {node("ramp", "ramp", {{"start", -1}}), node("sound", "mux", {{"names", "p q"}}), node("speaker", "speaker"),
         node("display", "display"), node("scope", "scope", {{"inputs", 1}})},
        {wire("ramp.y", "sound.p"), wire("ramp.y", "sound.q"), wire("sound.y", "speaker.in"),
         wire("ramp.y", "display.in"), wire("ramp.y", "scope.a")},
        "signal", nullptr, settings);
  };
  std::vector<json> steps;
  for (int k = 0; k <= 5; ++k) steps.push_back(json{k * 0.01 + 1, k * 0.01 + 1});

  const auto out = of(nullptr);
  INFO(out.said("error"));
  REQUIRE(out.status == "done");
  CHECK(out.all("speaker") == steps);
  CHECK(out.all("display") ==
        std::vector<json>{1.0, 4 * 0.01 + 1, 5 * 0.01 + 1});  // a frame every 4 steps, and the last

  // A Scope is also drawn between the steps, and on the output step's times alone: a step's sound is neither.
  const auto between = of({{"refine", 4}});
  REQUIRE(between.status == "done");
  CHECK(between.all("scope").size() == 21);
  CHECK(between.all("speaker") == steps);
  const auto grid = of({{"output_step", 0.02}});
  REQUIRE(grid.status == "done");
  CHECK(grid.all("scope").size() < 6);
  CHECK(grid.all("speaker") == steps);
}

TEST_CASE("a Speaker gets no sound twice when another block's signal reaches a level (#847)") {
  // `max`: where the second ramp's Saturation ends a step, at a clock step or between two
  const auto of = [](double max, const json& settings) {
    return flow_run::run(
        {node("ramp", "ramp", {{"start", -1}}), node("sound", "mux", {{"names", "p q"}}), node("speaker", "speaker"),
         node("level", "ramp"), node("limit", "saturation", {{"min", -1}, {"max", max}}), node("display", "display")},
        {wire("ramp.y", "sound.p"), wire("ramp.y", "sound.q"), wire("sound.y", "speaker.in"),
         wire("level.y", "limit.u"), wire("limit.y", "display.in")},
        "signal", nullptr, settings);
  };
  for (const char* solver : {"rk4", "rk45"}) {
    for (const double max : {0.0255, 0.03}) {
      INFO(solver << ", at " << max);
      const auto out = of(max, {{"solver", solver}});
      REQUIRE(out.status == "done");
      const auto sounds = out.all("speaker");
      REQUIRE(sounds.size() == 6);
      for (std::size_t k = 0; k < sounds.size(); ++k)
        CHECK_THAT(sounds[k][0].get<double>(), WithinAbs(1 + 0.01 * static_cast<double>(k), 1e-9));
    }
  }
}
