#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <string>

#include "paperboat/toolkit/registry.hpp"

using namespace paperboat::toolkit;
using Catch::Matchers::EndsWith;
using Catch::Matchers::StartsWith;
using Catch::Matchers::WithinAbs;

namespace {

std::unique_ptr<Block> make(const std::string& name, const Values& params) {
  const Template* t = builtins().find(name);
  REQUIRE(t != nullptr);
  return t->make(params, t->config);
}

double y(Block& b, double u) { return get_or(b.step(Context{}, {{"u", u}}), "y"); }

}  // namespace

// A generator keeps f for the numbers it worked it out for, by their bits: 0 and −0 are different numbers to it.
TEST_CASE("signal/generator gives f of the numbers it has now, asked once or again") {
  const Template* generator = builtins().find("signal/generator");
  REQUIRE(generator != nullptr);
  const auto angle = generator->make({}, {{"f", "atan2(u, -1)"}});
  dynamic_cast<NumericBlock&>(*angle).set_ports({"u"}, {"y"});  // as a flow's wires would name them
  for (const double u : {0.0, 0.0, -0.0, -0.0, 1.0, 0.0}) CHECK(y(*angle, u) == std::atan2(u, -1.0));
  const auto three = generator->make({}, {{"f", "1 + 2"}});  // of no number at all
  for (int i = 0; i < 2; ++i) CHECK(y(*three, 0.0) == 3.0);
}

TEST_CASE("signal/ramp starts at exactly 0") {
  for (const double start : {0.0, 0.25}) {
    auto b = make("signal/ramp", {{"start", start}, {"slope", 1000.0}});
    CHECK(get_or(b->step(Context{.t = start, .dt = 0.01}, {}), "y") == 0.0);
    CHECK_THAT(get_or(b->step(Context{.t = start + 0.01, .dt = 0.01}, {}), "y"), WithinAbs(10.0, 1e-9));
    CHECK(b->next_breakpoint(start - 0.1) == start);  // a step of the run's solver still ends at its corner
  }
}

TEST_CASE("Boost.Math blocks") {
  SECTION("math/erf") {
    auto b = make("math/erf", {});
    CHECK_THAT(y(*b, 1.0), WithinAbs(0.8427007929497149, 1e-12));
    CHECK_THAT(y(*b, 0.0), WithinAbs(0.0, 1e-15));
  }

  SECTION("math/gamma") {
    CHECK_THAT(y(*make("math/gamma", {{"mode", 0.0}}), 5.0), WithinAbs(24.0, 1e-10));
    CHECK_THAT(y(*make("math/gamma", {{"mode", 1.0}}), 5.0), WithinAbs(std::log(24.0), 1e-12));
    CHECK_THAT(y(*make("math/gamma", {{"mode", 2.0}}), 1.0), WithinAbs(-0.5772156649015329, 1e-12));
  }

  SECTION("math/bessel") {
    CHECK_THAT(y(*make("math/bessel", {{"order", 0.0}, {"kind", 0.0}}), 1.0),
               WithinAbs(0.7651976865579666, 1e-12));  // J0(1)
    CHECK_THAT(y(*make("math/bessel", {{"order", 1.0}, {"kind", 2.0}}), 2.0),
               WithinAbs(1.5906368546373291, 1e-10));  // I1(2)
  }

  SECTION("math/distribution") {
    // normal: a = mean, b = standard deviation
    CHECK_THAT(y(*make("math/distribution", {{"family", 0.0}, {"function", 1.0}, {"a", 0.0}, {"b", 1.0}}), 1.96),
               WithinAbs(0.9750021048517795, 1e-12));  // cdf
    CHECK_THAT(y(*make("math/distribution", {{"family", 0.0}, {"function", 0.0}, {"a", 0.0}, {"b", 1.0}}), 0.0),
               WithinAbs(0.3989422804014327, 1e-12));  // pdf
    CHECK_THAT(y(*make("math/distribution", {{"family", 0.0}, {"function", 2.0}, {"a", 0.0}, {"b", 1.0}}), 0.975),
               WithinAbs(1.959963984540054, 1e-9));  // quantile
  }
}

TEST_CASE("Boost.Math blocks at the end of their range: an infinity, 0, or a reason in words") {
  constexpr double inf = std::numeric_limits<double>::infinity();
  const auto bessel = [](double kind, double order, double u) {
    return y(*make("math/bessel", {{"order", order}, {"kind", kind}}), u);
  };
  for (const double order : {0.0, 0.5, 1.0, 2.0}) {
    CHECK(bessel(1.0, order, 0.0) == -inf);  // Y
    CHECK(bessel(3.0, order, 0.0) == inf);  // K
  }
  CHECK(bessel(2.0, 0.0, 1000.0) == inf);  // I, past the largest number
  CHECK_THROWS_WITH(bessel(1.0, 0.0, -1.0), "bessel: Y of order 0 has no value at u = -1: it needs u of 0 or more");
  CHECK_THROWS_WITH(bessel(3.0, 1.0, -2.0), "bessel: K of order 1 has no value at u = -2: it needs u of 0 or more");
  CHECK_THROWS_WITH(bessel(0.0, 0.5, -1.0),
                    "bessel: J of order 0.5 has no value at u = -1: below 0 it needs a whole order");

  for (const double mode : {0.0, 1.0, 2.0})
    for (const double u : {0.0, -1.0, -2.0}) {
      INFO("mode " << mode << " at " << u);
      CHECK_THROWS_WITH(y(*make("math/gamma", {{"mode", mode}}), u), StartsWith("gamma: it has no value at u = "));
      CHECK_THROWS_WITH(y(*make("math/gamma", {{"mode", mode}}), u),
                        EndsWith(": it needs u that isn't a whole number of 0 or less"));
    }
  CHECK(y(*make("math/gamma", {{"mode", 0.0}}), 200.0) == inf);

  const auto distribution = [](double family, double function, double u) {
    return y(*make("math/distribution", {{"family", family}, {"function", function}, {"a", 1.0}, {"b", 2.0}}), u);
  };
  CHECK(distribution(0.0, 2.0, 0.0) == -inf);  // a normal quantile
  CHECK(distribution(0.0, 2.0, 1.0) == inf);
  CHECK(distribution(2.0, 2.0, 1.0) == inf);  // an exponential one
  CHECK(distribution(2.0, 0.0, -1.0) == 0.0);  // nothing is below 0: its pdf and cdf
  CHECK(distribution(2.0, 1.0, -1.0) == 0.0);
  // a NaN that comes in goes on, as in every math block
  const double nan = std::numeric_limits<double>::quiet_NaN();
  CHECK(std::isnan(bessel(1.0, 0.0, nan)));
  CHECK(std::isnan(y(*make("math/gamma", {}), nan)));
  for (const double family : {0.0, 1.0, 2.0})
    for (const double function : {0.0, 1.0, 2.0}) CHECK(std::isnan(distribution(family, function, nan)));
}

TEST_CASE("signal/fft names the strongest frequency") {
  constexpr std::size_t kSamples = 256;
  constexpr double kRate = 64.0;
  constexpr double kTone = 5.0;
  auto b = make("signal/fft", {{"size", 2.0}, {"window", 0.0}, {"rate", kRate}});  // 256, rectangular
  Context ctx;
  ctx.dt = 1.0 / kRate;

  Values out;
  for (std::size_t i = 0; i < kSamples; ++i) {
    const double u = std::sin(2.0 * std::numbers::pi * kTone * static_cast<double>(i) / kRate);
    out = b->step(ctx, {{"u", u}});
  }
  CHECK_THAT(get_or(out, "peak_hz"), WithinAbs(kTone, 1e-9));
  const Vector* magnitude = get_vector(out, "magnitude");
  REQUIRE(magnitude != nullptr);
  CHECK(magnitude->size() == kSamples / 2);
  const std::size_t bin = static_cast<std::size_t>(kTone * kSamples / kRate);
  CHECK_THAT((*magnitude)[bin], WithinAbs(1.0, 1e-9));
  CHECK_THAT((*magnitude)[bin + 1], WithinAbs(0.0, 1e-9));
}

TEST_CASE("signal/fft names a wave's frequency over a mean stronger than it, with every window") {
  constexpr double kRate = 64.0;
  for (const double window : {0.0, 1.0, 2.0}) {
    INFO("window " << window);
    const auto peak = [&](double mean, double amplitude) {
      auto b = make("signal/fft", {{"size", 2.0}, {"window", window}, {"rate", kRate}});
      Values out;
      for (int i = 0; i < 300; ++i)
        out = b->step(Context{}, {{"u", mean + amplitude * std::sin(2.0 * std::numbers::pi * 5.0 * i / kRate)}});
      CHECK_THAT((*get_vector(out, "magnitude"))[0], WithinAbs(std::abs(mean), 1e-3));  // it stays there, at 0 Hz
      return get_or(out, "peak_hz");
    };
    CHECK(peak(10.0, 1.0) == 5.0);
    CHECK(peak(-3.0, 0.1) == 5.0);
    CHECK(peak(0.1, 0.0) == 0.0);  // a constant has none
    CHECK(peak(0.0, 0.0) == 0.0);
  }
}
