// Samples leave the run core as flat records (#255); the host writes them as today's `signal` messages, byte
// for byte (the page and records read them).
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <span>
#include <vector>

#include "paperboat/core/sample.hpp"

using paperboat::core::as_signal_messages;
using paperboat::core::json;
using paperboat::core::Sample;
using paperboat::core::signal_message;

TEST_CASE("a sample is the signal message the protocol has: a number, a vector, text, an index") {
  CHECK(signal_message({.node = "scope", .t = 0.25, .v = 1.5}).dump() == R"({"node":"scope","t":0.25,"type":"signal","v":1.5})");
  CHECK(signal_message({.node = "d", .t = 1.0, .v = std::vector<double>{1, 2}}).dump() ==
        R"({"node":"d","t":1.0,"type":"signal","v":[1.0,2.0]})");
  CHECK(signal_message({.node = "d", .t = 0, .v = std::string("2 × 2 matrix: 1, 0; 0, 1")}).dump() ==
        R"({"node":"d","t":0.0,"type":"signal","v":"2 × 2 matrix: 1, 0; 0, 1"})");
  // a run-once Graph plotting a vector by index: t is the index, a whole number
  CHECK(signal_message({.node = "g", .t = 3, .index = true, .v = 0.5}).dump() == R"({"node":"g","t":3,"type":"signal","v":0.5})");
  CHECK(signal_message({.node = "m", .port = "b", .t = 0.5, .v = 2.0}).dump() ==
        R"({"node":"m","port":"b","t":0.5,"type":"signal","v":2.0})");
}

TEST_CASE("a vector's components come from its port: ids, and units where it has them") {
  paperboat::toolkit::PortDef port;
  port.components = {{.id = "x", .unit = "m"}, {.id = "v", .unit = ""}};
  CHECK(signal_message({.node = "s", .t = 0, .v = std::vector<double>{1, 2}, .components = &port}).dump() ==
        R"({"components":[{"id":"x","unit":"m"},{"id":"v"}],"node":"s","t":0.0,"type":"signal","v":[1.0,2.0]})");
  paperboat::toolkit::PortDef plain;
  CHECK_FALSE(signal_message({.node = "s", .v = std::vector<double>{1}, .components = &plain}).contains("components"));
}

TEST_CASE("a NaN in a sample is null, whatever its sign") {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  CHECK(signal_message({.node = "s", .v = -nan}).dump() == R"({"node":"s","t":0.0,"type":"signal","v":null})");
  CHECK(signal_message({.node = "s", .v = std::vector<double>{nan, 1}}).dump() == R"({"node":"s","t":0.0,"type":"signal","v":[null,1.0]})");
}

TEST_CASE("as_signal_messages sends each record, in order, as its message") {
  std::vector<json> sent;
  const auto records = as_signal_messages([&](const json& m) { sent.push_back(m); });
  const std::vector<Sample> samples = {{.node = "a", .v = 1.0}, {.node = "b", .v = 2.0}};
  records(std::span<const Sample>(samples));
  REQUIRE(sent.size() == 2);
  CHECK(sent[0]["node"] == "a");
  CHECK(sent[1]["v"] == 2.0);
}
