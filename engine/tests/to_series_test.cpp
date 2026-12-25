// To series: a signal recorded under its name in the run's results, its samples thinned, limited or on their own
// sample time, and written to its own file when it names one.

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <paperboat/pbr/results.hpp>

#include "paperboat/core/results.hpp"
#include "paperboat/core/run.hpp"
#include "paperboat/core/series_file.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
namespace pbr = paperboat::pbr;
namespace fs = std::filesystem;
using Catch::Matchers::ContainsSubstring;
using core::json;

namespace {

fs::path fresh_dir(const std::string& name) {
  const fs::path dir = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir);
  return dir;
}

json block(const std::string& id, const std::string& type, json params = json::object()) {
  return {{"id", id}, {"type", type}, {"params", std::move(params)}};
}
json wire(const std::string& from, const std::string& port, const std::string& to) {
  return {{"from", {from, port}}, {"to", {to, "u"}}};
}

struct Ran {
  std::string status, log;
  std::vector<std::string> warnings;
  fs::path folder;  // the run's results
  std::vector<json> messages;
};

// A run of `graph` over 1 s in steps of 0.125 s, its flow in `dir`, its results spooled beside it
Ran run(const fs::path& dir, const json& graph) {
  tk::Registry registry = rig::registry();
  const tk::Catalog catalog =
      tk::load_descriptor("domain = \"rig\"\nimport = [\"base\", \"board\", \"math\", \"signal\"]\n", registry);
  const core::Station station{
      .engine = "rig", .catalog = &catalog, .run = {.dt = 0.125, .duration = 1.0, .real_time = false}};
  fs::create_directories(dir);
  core::RunResults results({.run = "run-1", .engine = "rig", .flow_dir = dir, .graph = graph, .spool = dir / "spool"});
  Ran out;
  out.status = core::run(
      "run-1", graph, json{{"objects", json::array()}}, station,
      [&](const json& m) {
        if (m.value("type", "") == "log") out.log += m.value("text", "") + "\n";
        out.messages.push_back(m);
        results.add(m);
      },
      nullptr, {}, nullptr, nullptr, nullptr, nullptr, nullptr, results.records());
  REQUIRE(results.error().empty());
  REQUIRE(results.finished());
  out.warnings = results.warnings();
  out.folder = results.folder();
  return out;
}

// The times of a recording of the clock, each sample's value the time it was taken at
std::vector<double> clock_times(const pbr::Results& r, const std::string& name) {
  const pbr::Series series = r.series(name);
  std::vector<double> times;
  for (std::size_t i = 0; i < series.t.size(); ++i)
    if (const auto* v = std::get_if<double>(&series.value[i].front())) {
      CHECK(*v == series.t[i]);
      times.push_back(series.t[i]);
    }
  return times;
}

std::vector<double> numbers(const std::vector<pbr::Datum>& row) {
  std::vector<double> out;
  for (const auto& value : row) out.push_back(std::get<double>(value));
  return out;
}

}  // namespace

TEST_CASE("To series keeps every nth sample, the last ones, or its own times, under its name in the results") {
  const fs::path dir = fresh_dir("paperboat_to_series_samples");
  const json graph = {{"nodes",
                       {block("c", "clock"), block("a", "to_series", {{"name", "all"}, {"unit", "V"}}),
                        block("b", "to_series", {{"name", "fourth"}, {"every", 4}}),
                        block("d", "to_series", {{"name", "tail"}, {"limit", 3}}),
                        block("e", "to_series", {{"name", "slow"}, {"sample_time", 0.25}})}},
                      {"edges", {wire("c", "t", "a"), wire("c", "t", "b"), wire("c", "t", "d"), wire("c", "t", "e")}}};
  const Ran ran = run(dir, graph);
  INFO(ran.log);
  REQUIRE(ran.status == "done");
  CHECK(ran.warnings.empty());

  const auto r = pbr::Results::open(ran.folder);
  CHECK(clock_times(r, "all") == std::vector<double>{0, 0.125, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875, 1});
  CHECK(clock_times(r, "fourth") == std::vector<double>{0, 0.5, 1});
  CHECK(clock_times(r, "tail") == std::vector<double>{0.75, 0.875, 1});
  CHECK(clock_times(r, "slow") == std::vector<double>{0, 0.25, 0.5, 0.75, 1});
  CHECK(r.signal("all")->string_or("unit") == "V");
  CHECK(r.signal("all")->string_or("interpolation", "linear") == "linear");
  CHECK(r.signal("slow")->string_or("interpolation", "linear") == "hold");
  CHECK(r.signal("a") == nullptr);  // only under its name

  // what its tile shows: the samples kept, at most its limit, and the last
  json last;
  for (const auto& m : ran.messages)
    if (m.value("type", "") == "series.state" && m.value("node", "") == "d") last = m;
  REQUIRE(last.is_object());
  CHECK(last.at("kept") == 3);
  CHECK(last.at("v") == 1.0);
  fs::remove_all(dir);
}

TEST_CASE("To series records a vector and a matrix with their shapes") {
  const fs::path dir = fresh_dir("paperboat_to_series_shapes");
  const json graph = {
      {"nodes",
       {block("one", "constant", {{"value", 1}}), block("two", "constant", {{"value", 2}}), block("mux", "mux"),
        block("m", "constant", {{"form", "matrix"}, {"value", "1 2; 3 4"}}), block("v", "to_series", {{"name", "vec"}}),
        block("w", "to_series", {{"name", "mat"}})}},
      {"edges",
       {json{{"from", {"one", "y"}}, {"to", {"mux", "a"}}}, json{{"from", {"two", "y"}}, {"to", {"mux", "b"}}},
        wire("mux", "y", "v"), wire("m", "y", "w")}}};
  const Ran ran = run(dir, graph);
  INFO(ran.log);
  REQUIRE(ran.status == "done");

  const auto r = pbr::Results::open(ran.folder);
  const pbr::Series vec = r.series("vec");
  REQUIRE_FALSE(vec.t.empty());
  CHECK(numbers(vec.value.front()) == std::vector<double>{1, 2});
  CHECK(pbr::element_ids(*r.signal("vec")) == std::vector<std::string>{"vec[1]", "vec[2]"});
  CHECK(r.signal("vec")->at("labels").items().size() == 2);  // the Mux names its components
  const pbr::Series mat = r.series("mat");
  REQUIRE_FALSE(mat.t.empty());
  CHECK(numbers(mat.value.front()) == std::vector<double>{1, 2, 3, 4});
  CHECK(pbr::element_ids(*r.signal("mat")) == std::vector<std::string>{"mat[1,1]", "mat[1,2]", "mat[2,1]", "mat[2,2]"});
  fs::remove_all(dir);
}

TEST_CASE("To series writes its file when the run ends, from the flow's folder and only inside it") {
  const fs::path dir = fresh_dir("paperboat_to_series_file");
  const fs::path flow = dir / "flow";
  const json graph = {
      {"nodes",
       {block("c", "clock"), block("a", "to_series", {{"name", "w"}, {"unit", "rad/s"}, {"file", "out/w.pbr"}}),
        block("b", "to_series", {{"name", "away"}, {"file", "../away.pbr"}}),
        block("d", "to_series", {{"name", "text"}, {"file", "notes.txt"}})}},
      {"edges", {wire("c", "t", "a"), wire("c", "t", "b"), wire("c", "t", "d")}}};
  const Ran ran = run(flow, graph);
  INFO(ran.log);
  REQUIRE(ran.status == "done");

  const fs::path file = flow / "out" / "w.pbr";
  REQUIRE(fs::is_regular_file(file));
  const auto r = pbr::Results::open(file);
  CHECK(r.signals.size() == 1);
  CHECK(r.signal("w")->string_or("unit") == "rad/s");
  CHECK(clock_times(r, "w").size() == 9);
  CHECK_FALSE(fs::exists(dir / "away.pbr"));
  CHECK_FALSE(fs::exists(flow / "notes.txt"));
  REQUIRE(ran.warnings.size() == 2);
  CHECK_THAT(ran.warnings[0], ContainsSubstring("b: ../away.pbr was not written: it is outside the hub"));
  CHECK_THAT(ran.warnings[1], ContainsSubstring("d: notes.txt was not written: its name must end in .pbr"));
  CHECK(pbr::Results::open(ran.folder).signals.size() == 3);  // the results are whole all the same

  // From series plays the file back
  const core::SeriesInput back = core::series_reader(nullptr)("src", file.string(), "w");
  CHECK(back.samples.times == clock_times(r, "w"));
  CHECK(back.samples.values == back.samples.times);
  fs::remove_all(dir);
}

#if !defined(_WIN32)
TEST_CASE("a shared station writes a To series file only inside the folder it shares") {
  const fs::path dir = fresh_dir("paperboat_to_series_shared");
  const json graph = {{"nodes", {block("c", "clock"), block("a", "to_series", {{"file", "w.pbr"}})}},
                      {"edges", {wire("c", "t", "a")}}};
  // the shared folder is a hub, which names one of its folders as a package
  const fs::path hub = dir / "shared";
  fs::create_directories(hub / ".paperboat");
  fs::create_directories(hub / "tank");
  std::ofstream(hub / ".paperboat" / "hub.toml")
      << "schema = 3\nid = \"lab\"\nname = \"Lab\"\n[packages]\ntank = { path = \"tank\" }\n";
  json into_package = graph;
  into_package["nodes"][1]["params"]["file"] = "../tank/w.pbr";
  setenv("PAPERBOAT_STATION_TOKEN", "test", 1);
  setenv("PAPERBOAT_STATION_ROOT", hub.c_str(), 1);
  const Ran inside = run(hub / "flows", graph);
  const Ran package = run(hub / "more", into_package);
  const Ran outside = run(dir / "elsewhere", graph);
  unsetenv("PAPERBOAT_STATION_ROOT");
  unsetenv("PAPERBOAT_STATION_TOKEN");
  CHECK(inside.warnings.empty());
  CHECK(fs::is_regular_file(hub / "flows" / "w.pbr"));
  REQUIRE(package.warnings.size() == 1);
  CHECK_THAT(package.warnings[0], ContainsSubstring("../tank/w.pbr was not written: a shared hub does not save there"));
  CHECK_FALSE(fs::exists(hub / "tank" / "w.pbr"));
  REQUIRE(outside.warnings.size() == 1);
  CHECK_THAT(outside.warnings[0], ContainsSubstring("it is outside the shared folder"));
  CHECK_FALSE(fs::exists(dir / "elsewhere" / "w.pbr"));
  fs::remove_all(dir);
}
#endif

TEST_CASE("To series refuses a name another has and a limit no run holds") {
  const fs::path dir = fresh_dir("paperboat_to_series_refused");
  const json twice = {
      {"nodes",
       {block("c", "clock"), block("a", "to_series", {{"name", "x"}}), block("b", "to_series", {{"name", "x"}})}},
      {"edges", {wire("c", "t", "a"), wire("c", "t", "b")}}};
  const Ran same = run(dir / "same", twice);
  CHECK(same.status == "failed");
  CHECK_THAT(same.log, ContainsSubstring("both record \"x\""));

  const json huge = {{"nodes", {block("c", "clock"), block("a", "to_series", {{"limit", 5000000}})}},
                     {"edges", {wire("c", "t", "a")}}};
  const Ran over = run(dir / "huge", huge);
  CHECK(over.status == "failed");
  CHECK_THAT(over.log, ContainsSubstring("is more than a run holds"));
  fs::remove_all(dir);
}
