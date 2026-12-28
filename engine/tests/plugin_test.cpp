#include <catch2/catch_test_macros.hpp>

#include "paperboat/toolkit/output.hpp"
#include "paperboat/toolkit/plugin.hpp"

namespace tk = paperboat::toolkit;

TEST_CASE("plugins: one that matches registers, another ABI is refused, a package already there is skipped") {
  tk::Registry r = tk::builtins();
  const auto loads = tk::load_plugins(r, {PAPERBOAT_TEST_PLUGINS});
  REQUIRE(loads.size() == 2);
  for (const auto& l : loads) {
    if (l.name == "plugintest") {
      CHECK(l.ok);
    } else {
      CHECK(l.name == "badabi");
      CHECK_FALSE(l.ok);
      CHECK(l.message.find("built for paperboat " PAPERBOAT_SDK_VERSION " (headers 00000000), ") == 0);
      CHECK(l.message.find("; rebuild it: simplicial toolkit update badabi") != std::string::npos);
    }
  }
  CHECK(r.find("plugintest/one") != nullptr);
  CHECK(tk::load_plugins(r, {PAPERBOAT_TEST_PLUGINS}).size() == 1);  // plugintest is there now: only badabi again
}

TEST_CASE("plugins: a plugin's block asks the rule its host set on the thread") {
  tk::Registry r = tk::builtins();
  tk::load_plugins(r, {PAPERBOAT_TEST_PLUGINS});
  const auto* asks = r.find("plugintest/asks");
  REQUIRE(asks);
  const auto block = asks->make({}, {});
  std::vector<std::filesystem::path> asked;
  {
    const tk::OutputRule rule([&](const std::filesystem::path& file) { asked.push_back(file); });
    block->step({}, {});
  }
  block->step({}, {});  // no rule on the thread: nothing to ask
  CHECK(asked == std::vector<std::filesystem::path>{"from-a-plugin"});
}
