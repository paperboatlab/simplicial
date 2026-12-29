// A run's results (simplicial#465): what every run spools, read back by the engine's own reader (paperboat::pbr).

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <paperboat/pbr/results.hpp>

#include "paperboat/core/boards.hpp"
#include "paperboat/core/process.hpp"
#include "paperboat/core/results.hpp"
#include "paperboat/core/run.hpp"
#include "paperboat/core/series_file.hpp"
#include "paperboat/core/server.hpp"
#include "rig.hpp"
#include "stand_in_paperboat.hpp"

namespace core = paperboat::core;
namespace pbr = paperboat::pbr;
namespace tk = paperboat::toolkit;
namespace fs = std::filesystem;
using core::json;
using Catch::Matchers::ContainsSubstring;

namespace {

fs::path fresh_dir(const std::string& name) {
  const fs::path dir = fs::temp_directory_path() / name;
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir);
  return dir;
}

void write(const fs::path& path, const std::string& text) {
  fs::create_directories(path.parent_path());
  std::ofstream(path, std::ios::binary) << text;
}

struct Level final : tk::Block {
  tk::Values step(const tk::Context& ctx, const tk::Values&) override { return {{"y", ctx.t}}; }
};

bool same_bits(double a, double b) {
  std::uint64_t x = 0, y = 0;
  std::memcpy(&x, &a, sizeof x);
  std::memcpy(&y, &b, sizeof y);
  return x == y;
}

// The rig's PD loop, its slider on two Graphs, and a Random Number (seeded with `seed`) on a Scope's a
json random_flow(double seed) {
  json graph = json::parse(rig::catalog().graph);
  graph["nodes"].push_back({{"id", "noise"}, {"type", "random_number"}, {"params", {{"seed", seed}}}});
  graph["nodes"].push_back({{"id", "scope-n"}, {"type", "scope"}, {"params", json::object()}});
  graph["edges"].push_back({{"from", {"noise", "y"}}, {"to", {"scope-n", "a"}}});
  return graph;
}

struct Ran {
  fs::path folder;
  std::map<std::string, std::vector<std::pair<double, double>>> samples;  // what the run sampled, by series
  std::string status;
};

// A run of `graph` on the rig, its results spooled in `spool` (and zipped at `target`)
Ran run_into(const fs::path& spool, const json& graph, const fs::path& station_dir = {}, const fs::path& flow = {},
             const fs::path& target = {},
             const json& variables = json::array({{{"name", "gain"}, {"type", "number"}, {"value", 2.5}}})) {
  const core::Station cfg{
      .engine = "rig", .catalog = &rig::catalog(), .run = {.dt = 0.01, .duration = 1.0, .real_time = false}};
  const json station = json::parse(rig::catalog().station);
  core::ResultsStart start{.run = "run-1",
                           .engine = "rig",
                           .station_dir = station_dir,
                           .flow = flow,
                           .graph = graph,
                           .station = station,
                           .variables = variables,
                           .settings = core::settings_json(cfg.run),
                           .guaranteed = true,
                           .target = target,
                           .spool = spool};
  core::RunResults results(std::move(start));
  Ran ran;
  const auto sink = results.records();
  const core::Records records = [&](std::span<const core::Sample> samples) {
    for (const auto& s : samples)
      if (const double* v = std::get_if<double>(&s.v))
        ran.samples[s.port.empty() ? std::string(s.node) : std::string(s.node) + "." + std::string(s.port)]
            .emplace_back(s.t, *v);
    sink(samples);
  };
  ran.status = core::run(
      "run-1", graph, station, cfg, [&](const json& m) { results.add(m); }, nullptr, {}, nullptr, variables, nullptr,
      nullptr, nullptr, records);
  REQUIRE(results.error().empty());
  REQUIRE(results.finished());
  ran.folder = results.folder();
  return ran;
}

std::string part_hash(const pbr::Results& r, const std::string& path) {
  const auto it = r.container.parts.find(path);
  return it == r.container.parts.end() ? std::string() : it->second.entry.string_or("sha256");
}

void set_env(const char* name, const std::string& value) {  // "": unset
#if defined(_WIN32)
  _putenv_s(name, value.c_str());
#else
  if (value.empty()) unsetenv(name);
  else setenv(name, value.c_str(), 1);
#endif
}

// An environment variable for as long as this lives, then as it was
struct Env {
  const char* name;
  std::string was;
  Env(const char* variable, const std::string& value) : name(variable) {
    if (const char* v = std::getenv(variable)) was = v;
    set_env(variable, value);
  }
  ~Env() { set_env(name, was); }
};

std::optional<std::int64_t> seed_of(const pbr::Results& r, const std::string& node) {
  if (const auto* seeds = r.manifest().find("seed"))
    for (const auto& s : seeds->items())
      if (s.string_or("path") == node + ".seed") return s.at("value").as_int();
  return std::nullopt;
}

const pbr::Value* data_source(const pbr::Results& r, const std::string& path) {
  if (const auto* sources = r.manifest().find("source"))
    for (const auto& source : sources->items())
      if (source.string_or("path") == path && source.string_or("role") == "data") return &source;
  return nullptr;
}

}  // namespace

TEST_CASE("host-reported input metadata is kept from the bytes used by each run") {
  const fs::path dir = fresh_dir("paperboat_results_data_sources");
  const fs::path spool = dir / "spool";
  const fs::path first_target = dir / "first.pbr";
  const fs::path second_target = dir / "second.pbr";
  const std::string consumed = "series bytes as read by the host";
  const fs::path changed_file = dir / "inputs" / "series.pbr";
  write(changed_file, consumed);
  const core::RunDataSource first_source{
      .file = changed_file, .bytes = consumed.size(), .sha256 = "sha256:" + pbr::sha256_hex(consumed)};
  fs::remove(changed_file);  // the source may change after the host reads it

  {
    core::RunResults first({.run = "run-1", .engine = "rig", .target = first_target, .spool = spool});
    const core::LiveRun context{.report_source = [&](const core::RunDataSource& source) { first.add_source(source); }};
    REQUIRE(context.report_source);
    context.report_source(first_source);
    context.report_source(first_source);  // two blocks read the same input
    first.add({{"type", "run.finished"}, {"run", "run-1"}, {"status", "failed"}});
    REQUIRE(first.error().empty());
    REQUIRE(first.finished());
  }
  const auto failed = pbr::Results::open(first_target);
  CHECK(failed.manifest().at("results").at("run").at("status").as_string() == "failed");
  const auto* kept = data_source(failed, "inputs/series.pbr");
  REQUIRE(kept);
  CHECK(kept->at("bytes").as_int() == static_cast<std::int64_t>(consumed.size()));
  CHECK(kept->at("sha256").as_string() == first_source.sha256);
  CHECK_FALSE(kept->contains("copied"));
  CHECK_FALSE(failed.container.has("sources/inputs/series.pbr"));
  const auto* sources = failed.manifest().find("source");
  REQUIRE(sources);
  CHECK(std::ranges::count_if(sources->items(),
                              [](const pbr::Value& source) { return source.string_or("role") == "data"; }) == 1);

  {
    const std::string next_bytes = "different input for the next run";
    core::RunResults second({.run = "run-2", .engine = "rig", .target = second_target, .spool = spool});
    const core::LiveRun context{.report_source = [&](const core::RunDataSource& source) { second.add_source(source); }};
    context.report_source(
        {.file = dir.parent_path() / "elsewhere" / "next.pbr",  // outside the results' folder: its name only
         .bytes = next_bytes.size(),
         .sha256 = "sha256:" + pbr::sha256_hex(next_bytes)});
    second.add({{"type", "run.finished"}, {"run", "run-2"}, {"status", "cancelled"}});
    REQUIRE(second.error().empty());
    REQUIRE(second.finished());
  }
  const auto cancelled = pbr::Results::open(second_target);
  CHECK(cancelled.manifest().at("results").at("run").at("status").as_string() == "stopped");
  REQUIRE(data_source(cancelled, "next.pbr"));
  CHECK_FALSE(data_source(cancelled, "inputs/series.pbr"));  // a consecutive run has its own source list
  CHECK(data_source(failed, "inputs/series.pbr")->at("sha256").as_string() == first_source.sha256);
  fs::remove_all(dir);
}

TEST_CASE("the reader of From series gives a saved run's samples and says which bytes it read") {
  const fs::path dir = fresh_dir("paperboat_results_series_reader");
  const fs::path target = dir / "shared" / "earlier.pbr";
  fs::create_directories(target.parent_path());
  const Ran ran = run_into(dir / "spool", random_flow(7), {}, {}, target);
  const auto saved = pbr::Results::open(target);

  std::vector<core::RunDataSource> said;
  const core::SeriesReader read = core::series_reader([&](const core::RunDataSource& s) { said.push_back(s); });
  const core::SeriesInput input = read("from", target.string(), "scope-n.a");
  CHECK(input.node == "from");
  CHECK(input.columns == 1);
  const auto& recorded = ran.samples.at("scope-n.a");
  REQUIRE(input.samples.times.size() == recorded.size());
  REQUIRE(input.samples.values.size() == recorded.size());
  bool same = true;
  for (std::size_t i = 0; i < recorded.size(); ++i)
    same = same && same_bits(input.samples.times[i], recorded[i].first) &&
           same_bits(input.samples.values[i], recorded[i].second);
  CHECK(same);
  CHECK(input.samples.hold == (saved.signal("scope-n.a")->string_or("interpolation", "linear") != "linear"));
  REQUIRE(said.size() == 1);
  std::ifstream in(target, std::ios::binary);
  const std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  CHECK(said.front().file == target);
  CHECK(said.front().bytes == bytes.size());
  CHECK(said.front().sha256 == "sha256:" + pbr::sha256_hex(bytes));

  CHECK_THROWS_WITH(read("from", (dir / "none.pbr").string(), "scope-n.a"), ContainsSubstring("is not there"));
  CHECK_THROWS_WITH(read("from", target.string(), "scope-n.b"), ContainsSubstring("has no such signal"));
  CHECK(said.size() == 1);  // nothing is said of a file that gave nothing
  // only a regular file or a results folder is read: a device would never end
  fs::create_directories(dir / "no.pbr");
  CHECK_THROWS_WITH(read("from", (dir / "no.pbr").string(), "scope-n.a"), ContainsSubstring("is not a results file"));
#if !defined(_WIN32)
  CHECK_THROWS_WITH(read("from", "/dev/zero", "scope-n.a"), ContainsSubstring("is not a results file"));
#endif

  // shared, the station host reads only inside the shared folder
#if !defined(_WIN32)
  setenv("PAPERBOAT_STATION_TOKEN", "test", 1);
  setenv("PAPERBOAT_STATION_ROOT", (dir / "shared").c_str(), 1);
  CHECK_NOTHROW(read("from", target.string(), "scope-n.a"));
  setenv("PAPERBOAT_STATION_ROOT", (dir / "spool").c_str(), 1);
  CHECK_THROWS_WITH(read("from", target.string(), "scope-n.a"), ContainsSubstring("is outside the shared folder"));
  CHECK_THROWS_WITH(read("from", (dir / "spool" / ".." / "shared" / "earlier.pbr").string(), "scope-n.a"),
                    ContainsSubstring("is outside the shared folder"));
  unsetenv("PAPERBOAT_STATION_ROOT");
  unsetenv("PAPERBOAT_STATION_TOKEN");
#endif
  fs::remove_all(dir);
}

TEST_CASE("the reader of From series takes a signal from the rows of its table that sampled it") {
  const fs::path dir = fresh_dir("paperboat_results_series_rows");
  const fs::path target = dir / "two.pbr";
  pbr::Value signals = pbr::Value::array();
  for (const char* id : {"a", "b"}) {
    pbr::Value signal;
    signal.set("id", id);
    signal.set("table", "main");
    signals.push_back(std::move(signal));
  }
  pbr::Value results;
  results.set("signal", std::move(signals));
  pbr::Value manifest;
  manifest.set("results", std::move(results));
  pbr::ResultsWriter writer(target, std::move(manifest));
  writer.table("main", {{.id = "t", .values = {0.0, 0.5, 1.0}},
                        {.id = "a", .values = {1.0, 2.0, 3.0}},
                        {.id = "b", .values = {4.0, pbr::Datum{}, 6.0}}});
  writer.close();

  const core::SeriesReader read = core::series_reader(nullptr);
  const core::SeriesInput b = read("from", target.string(), "b");
  CHECK(b.samples.times == std::vector<double>{0.0, 1.0});
  CHECK(b.samples.values == std::vector<double>{4.0, 6.0});
  CHECK(read("from", target.string(), "a").samples.times.size() == 3);
  fs::remove_all(dir);
}

TEST_CASE("a run spools its results: every sample in a table per time base, and what made the run (#465)") {
  const fs::path spool = fresh_dir("paperboat_results_spool");
  const fs::path station_dir = fresh_dir("paperboat_results_station");
  write(station_dir / "station.toml", "[station]\nname = \"rig\"\n");
  write(station_dir / "descriptor.toml", "domain = \"rig\"\n");
  write(station_dir / "domain" / "rig.cpp", "// the rig\n");
  write(station_dir / "build" / "rig.o", "never copied");
  write(station_dir / "picture.bin", std::string("\x89PNG\0\0", 6));
  const fs::path flow = station_dir.parent_path() / "paperboat_results_flow" / "rig.psf";
  write(flow, "{\"paperboat\": 1}\n");

  const Ran ran = run_into(spool, random_flow(7), station_dir, flow);
  REQUIRE(ran.status == "done");
  const auto r = pbr::Results::open(ran.folder);
  CHECK(r.container.form == "folder");
  CHECK(r.container.state == "complete");
  for (const auto& [part, state] : r.check()) CHECK(state == "ok");
  CHECK(r.unknown().empty());

  const auto& m = r.manifest();
  CHECK(m.at("origin").at("app").as_string() == "simplicial");
  CHECK(m.at("environment").contains("os"));
  CHECK(m.at("results").at("model").as_string() == "rig");
  CHECK(m.at("results").at("guaranteed").as_bool());
  CHECK(m.at("results").at("run").at("status").as_string() == "finished");
  CHECK(m.at("results").at("solver").at("name").as_string() == "rk4");
  CHECK(m.at("results").at("solver").at("dt").as_double() == 0.01);

  // one time base: the Graphs and the Scope sample every pass, so one table, its columns by id
  REQUIRE(r.tables.size() == 1);
  CHECK(r.tables.front()->string_or("id") == "main");
  const auto columns = r.columns("main");
  std::vector<std::string> ids;
  for (const auto& c : columns) ids.push_back(c.id);
  CHECK(ids == std::vector<std::string>{"t", "graph-v", "graph-x", "scope-n.a"});
  // every sample as it was, bit for bit
  for (const auto& [id, samples] : ran.samples) {
    const auto s = r.series(id);
    REQUIRE(s.t.size() == samples.size());
    bool same = true;
    for (std::size_t i = 0; i < samples.size(); ++i)
      same = same && same_bits(s.t[i], samples[i].first) &&
             same_bits(std::get<double>(s.value[i].at(0)), samples[i].second);
    CHECK(same);
  }

  // what made it
  CHECK(seed_of(r, "noise") == 7);
  const auto params = r.parameters();
  const auto has = [&](const std::string& kind, const std::string& path) {
    return std::ranges::any_of(params, [&](const pbr::Parameter& p) { return p.kind == kind && p.path == path; });
  };
  CHECK(has("variable", "gain"));
  CHECK(has("parameter", "pid-x.kp"));
  CHECK(has("parameter", "noise.seed"));
  CHECK(has("prop", "slider-1.mass"));
  CHECK(has("setting", "settings.dt"));
  const auto events = r.events();
  REQUIRE_FALSE(events.empty());
  CHECK(events.back().kind == "stop");
  CHECK(events.back().value == "done");
  CHECK_FALSE(r.log().empty());  // the slider's last values, said at the end

  std::map<std::string, std::string> copied;  // path -> its copy
  for (const auto& s : m.at("source").items()) copied[s.string_or("path")] = s.string_or("copied");
  const auto primary = r.primary_source();
  REQUIRE(primary != nullptr);
  CHECK(primary->string_or("role") == "flow");
  CHECK(r.container.read(primary->string_or("copied")) == "{\"paperboat\": 1}\n");
  CHECK(copied.contains("paperboat_results_station"));                 // the station, by its folder
  CHECK(copied["paperboat_results_station/descriptor.toml"] == "sources/paperboat_results_station/descriptor.toml");
  CHECK(copied.contains("paperboat_results_station/domain/rig.cpp"));
  CHECK_FALSE(copied.contains("paperboat_results_station/build/rig.o"));  // a build folder
  CHECK_FALSE(copied.contains("paperboat_results_station/picture.bin"));  // not text
  CHECK(r.container.has("extensions/simplicial/run.json"));

  fs::remove_all(spool);
  fs::remove_all(station_dir);
  fs::remove_all(flow.parent_path());
}

TEST_CASE("a password in a flow stands in no part of its results file") {
  const fs::path root = fresh_dir("paperboat_results_secret");
  // Composed here, so that this file holds none itself
  const std::string secret = std::string("abc") + "4711xyz";
  json graph = json::parse(rig::catalog().graph);
  graph["nodes"].push_back(
      {{"id", "login"}, {"type", "constant"}, {"params", {{"form", "text"}, {"value", "password=" + secret}}}});
  graph["nodes"].push_back({{"id", "shown"}, {"type", "display"}, {"params", json::object()}});
  graph["edges"].push_back({{"from", {"login", "y"}}, {"to", {"shown", "in"}}});
  const fs::path flow = root / "login.psf";
  write(flow, json{{"paperboat", 1}, {"graph", graph}}.dump(2) + "\n");
  const fs::path target = root / "login.pbr";
  const json variables = json::array({{{"name", "gain"}, {"type", "number"}, {"value", 2.5}},
                                      {{"name", "api_token"}, {"type", "text"}, {"value", secret}}});
  const Ran ran = run_into(root / "spool", graph, {}, flow, target, variables);
  REQUIRE(ran.status == "done");

  const auto r = pbr::Results::open(target);
  for (const auto& [path, part] : r.container.parts) {
    INFO(path);
    CHECK_THAT(r.container.read(path), !ContainsSubstring(secret));
  }
  CHECK_THAT(pbr::dump_manifest(r.manifest()), !ContainsSubstring(secret));
  // what stands in its place: the text says that a value was there
  const auto run = json::parse(r.container.read("extensions/simplicial/run.json"));
  std::map<std::string, json> values;
  for (const auto& n : run.at("graph").at("nodes")) values[n.at("id")] = n.at("params");
  CHECK(values.at("login").at("value") == "password=[removed]");
  CHECK(run.at("variables").at(0).at("value") == 2.5);
  CHECK(run.at("variables").at(1).at("value") == "[removed]");
  const auto shown = r.series("shown");
  REQUIRE_FALSE(shown.value.empty());
  CHECK(std::get<std::string>(shown.value.front().at(0)) == "password=[removed]");
  // the flow is named by its hash, and not copied
  const auto* source = r.primary_source();
  REQUIRE(source != nullptr);
  CHECK(source->string_or("path") == "login.psf");
  CHECK(source->string_or("sha256") ==
        "sha256:" + pbr::sha256_hex(json{{"paperboat", 1}, {"graph", graph}}.dump(2) + "\n"));
  CHECK(source->find("copied") == nullptr);
  fs::remove_all(root);
}

TEST_CASE("a secret that a variable holds stays out of the block that reads it") {
  const fs::path root = fresh_dir("paperboat_results_variable_secret");
  // Composed here, so that this file holds none itself: one a library follows, one it does not
  const std::string key = std::string("k3y-") + "7f2a9c1e4b", word = std::string("letters") + "only";
  json graph = json::parse(rig::catalog().graph);
  const auto block = [&](const std::string& id, const json& value) {
    graph["nodes"].push_back({{"id", id}, {"type", "constant"}, {"params", {{"form", "text"}, {"value", value}}}});
  };
  block("hello", {{"var", "api_token"}});
  block("quiet", {{"var", "secret"}});
  block("mail_password", word);
  block("typed", "sent " + key);  // the same text written out by hand, where no name says what it is
  graph["nodes"].push_back({{"id", "shown"}, {"type", "display"}, {"params", json::object()}});
  graph["edges"].push_back({{"from", {"hello", "y"}}, {"to", {"shown", "in"}}});
  const fs::path flow = root / "hello.psf";
  write(flow, json{{"paperboat", 1}, {"graph", graph}}.dump(2) + "\n");
  const fs::path target = root / "hello.pbr";
  const json variables = json::array({{{"name", "gain"}, {"type", "number"}, {"value", 2.5}},
                                      {{"name", "api_token"}, {"type", "text"}, {"value", key}},
                                      {{"name", "secret"}, {"type", "text"}, {"value", word}}});
  const Ran ran = run_into(root / "spool", graph, {}, flow, target, variables);
  REQUIRE(ran.status == "done");

  const auto r = pbr::Results::open(target);
  std::map<std::string, std::string> rows;
  for (const auto& p : r.parameters())
    if (p.kind == "parameter") rows[p.path.value_or("")] = std::get<std::string>(p.value);
  CHECK(rows.at("hello.value") == "[removed]");
  CHECK(rows.at("quiet.value") == "[removed]");
  CHECK(rows.at("mail_password.value") == "[removed]");
  CHECK(rows.at("mail_password.form") == "[removed]");
  CHECK(rows.at("hello.form") == "text");
  const auto run = json::parse(r.container.read("extensions/simplicial/run.json"));
  std::map<std::string, json> params;
  for (const auto& n : run.at("graph").at("nodes")) params[n.at("id")] = n.at("params");
  CHECK(params.at("hello").at("value") == json{{"var", "api_token"}});  // what names the variable stays
  CHECK(params.at("mail_password").at("value") == "[removed]");
  // the rows are written first, so what they name is followed into the run as given and into the flow
  CHECK(params.at("typed").at("value") == "sent [removed]");
  REQUIRE(r.primary_source() != nullptr);
  CHECK(r.primary_source()->find("copied") == nullptr);
  // the one a library follows stands nowhere, in what a Display showed neither
  for (const auto& [path, part] : r.container.parts) {
    INFO(path);
    CHECK_THAT(r.container.read(path), !ContainsSubstring(key));
  }
  const auto shown = r.series("shown");
  REQUIRE_FALSE(shown.value.empty());
  CHECK(std::get<std::string>(shown.value.front().at(0)) == "[removed]");
  fs::remove_all(root);
}

TEST_CASE("a results file names its sources from the hub of the folder it is saved to (#1014)") {
  const fs::path root = fresh_dir("paperboat_results_source_hub");
  const fs::path hub = root / "hub", flow = hub / "flows" / "swing.psf", station_dir = hub / "stations" / "rig";
  write(hub / ".paperboat" / "hub.toml", "");
  write(root / "other" / ".paperboat" / "hub.toml", "");
  write(station_dir / "descriptor.toml", "name = \"rig\"\n");
  const json graph = json::parse(rig::catalog().graph);
  write(flow, json{{"paperboat", 1}, {"graph", graph}}.dump(2) + "\n");
  // what the results file at `target` names the flow, and whether it names the station as `station`
  const auto named = [&](const fs::path& target, const std::string& station) {
    const Ran ran = run_into(root / "spool", graph, station_dir, flow, target);
    REQUIRE(ran.status == "done");
    const auto r = pbr::Results::open(target);
    bool found = false;
    for (const auto& s : r.manifest().at("source").items())
      found = found || s.string_or("path") == station + "/descriptor.toml";
    CHECK(found);
    REQUIRE(r.primary_source() != nullptr);
    return r.primary_source()->string_or("path");
  };
  CHECK(named(hub / "runs" / "swing.pbr", "stations/rig") == "flows/swing.psf");
  CHECK(named(hub / "swing.pbr", "stations/rig") == "flows/swing.psf");
  // outside every hub: from the folder the file is in, and by their names what isn't under it
  CHECK(named(root / "swing.pbr", "hub/stations/rig") == "hub/flows/swing.psf");
  CHECK(named(root / "elsewhere" / "swing.pbr", "rig") == "swing.psf");
  // in another hub than the flow's
  CHECK(named(root / "other" / "runs" / "swing.pbr", "rig") == "swing.psf");
  fs::remove_all(root);
}

TEST_CASE("parameters.csv records the value a variable or a formula gave, not the reference") {
  const fs::path spool = fresh_dir("paperboat_results_references");
  json graph = json::parse(rig::catalog().graph);
  for (auto& n : graph["nodes"])
    if (n["id"] == "pid-x") n["params"] = {{"kp", {{"var", "gain"}}}, {"kd", {{"expr", "2 * gain"}}}};
  const Ran ran = run_into(spool, graph);  // the variables: gain 2.5
  REQUIRE(ran.status == "done");
  const auto params = pbr::Results::open(ran.folder).parameters();
  const auto row = [&](const std::string& path) -> const pbr::Parameter* {
    for (const auto& p : params)
      if (p.kind == "parameter" && p.path == path) return &p;
    return nullptr;
  };
  // read back, a value is its text and its type: the number the variable and the formula gave, not {"var":"gain"}
  const auto* kp = row("pid-x.kp");
  const auto* kd = row("pid-x.kd");
  REQUIRE(kp != nullptr);
  REQUIRE(kd != nullptr);
  CHECK(kp->type == "f64");
  CHECK(std::get<std::string>(kp->value) == "2.5");
  CHECK(kd->type == "f64");
  CHECK(std::get<std::string>(kd->value) == "5");
  fs::remove_all(spool);
}

TEST_CASE("parameters.csv gives a formula variable the value the run computed for it") {
  const fs::path spool = fresh_dir("paperboat_results_formula_variable");
  const json variables = json::array({{{"name", "gain"}, {"type", "number"}, {"value", 2.5}},
                                      {{"name", "k"}, {"type", "number"}, {"expr", "2 * gain"}}});
  const Ran ran = run_into(spool, json::parse(rig::catalog().graph), {}, {}, {}, variables);
  REQUIRE(ran.status == "done");
  const auto params = pbr::Results::open(ran.folder).parameters();
  const pbr::Parameter* gain = nullptr;
  const pbr::Parameter* k = nullptr;
  for (const auto& p : params) {
    if (p.kind == "variable" && p.name == "gain") gain = &p;
    if (p.kind == "variable" && p.name == "k") k = &p;
  }
  REQUIRE(gain != nullptr);
  REQUIRE(k != nullptr);
  CHECK(std::get<std::string>(gain->value) == "2.5");
  CHECK(k->type == "f64");
  CHECK(std::get<std::string>(k->value) == "5");  // the formula's, not an empty cell
  CHECK(k->description == "= 2 * gain");
  fs::remove_all(spool);
}

// Such a toolkit's plugin adds its blocks to every station that starts, the scratchpad's among them, which asks for none.
TEST_CASE(
    "a run's results name the installed toolkits its blocks come from, whether or not the station asks for them") {
  const fs::path root = fresh_dir("paperboat_results_toolkits");
  write(root / "commands.toml", "");
  std::string listed;
  for (const std::string name : {"levels", "unused"}) {
    write(root / "engine" / "toolkit" / name / "toolkit.toml", "name = \"" + name + "\"\nversion = \"1.2.0\"\n");
    write(root / "engine" / "toolkit" / name / "lib" / (name + ".plugin.wasm"), name);
    listed += "[[toolkits]]\nname = \"" + name + "\"\nkind = \"optional\"\nrepo = \"" +
              (root / "no-repo").generic_string() + "\"\n";
  }
  const Env app("PAPERBOAT_ROOT", root.string()), home("PAPERBOAT_HOME", (root / "home").string());
  const Env bin("PAPERBOAT_BIN", stand_in::paperboat(root, listed).string());

  tk::Registry registry = rig::registry();
  for (const std::string name : {"levels", "unused"})
    registry.add(tk::define_block<Level>(name, {.type = name + "_block", .label = name, .outputs = {{"y"}}}));
  const auto catalog = tk::load_descriptor(
      "domain = \"rig\"\nimport = [\"levels\", \"unused\", \"board\"]\n"
      "[graph]\nnodes = [{ id = \"tank\", type = \"levels_block\" },\n"
      "         { id = \"shows\", type = \"display\" }]\n"
      "edges = [{ from = [\"tank\", \"y\"], to = [\"shows\", \"in\"] }]\n",
      registry);
  const core::Station station{
      .engine = "rig", .catalog = &catalog, .run = {.dt = 0.01, .duration = 0.1, .real_time = false}};
  const auto named = [](const fs::path& results) {
    std::map<std::string, std::string> out;
    const auto r = pbr::Results::open(results);
    for (const auto& c : r.manifest().at("component").items())
      if (c.string_or("kind") == "toolkit" && c.string_or("name") != "builtin")
        out[c.string_or("name")] = c.string_or("version") + " " + c.string_or("sha256");
    return out;
  };
  const std::map<std::string, std::string> levels = {
      {"levels", "1.2.0 sha256:" + pbr::sha256_hex(std::string("levels"))}};

  // from a terminal
  const fs::path target = root / "run.pbr";
  {
    const Env wanted("PAPERBOAT_RESULTS", target.string());
    std::ostringstream out;
    CHECK(core::run_starter(station, out, std::vector<std::pair<std::string, std::string>>{}) == "done");
  }
  CHECK(named(target) == levels);

  // from a window
  std::mutex mutex;
  json finished;
  {
    core::Session session(station, [&](const std::string& text) {
      const json m = json::parse(text, nullptr, false);
      const std::lock_guard lock(mutex);
      if (m.is_object() && m.value("type", "") == "run.finished") finished = m;
    });
    session.on_message(R"({"type": "graph.run", "graph": )" + catalog.graph + "}");
    for (int i = 0; i < 500; ++i) {
      if (const std::lock_guard lock(mutex); !finished.is_null()) break;
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
  }
  REQUIRE(finished.contains("results"));
  CHECK(named(core::results_spool_dir() / finished["results"]["run"].get<std::string>()) == levels);
  fs::remove_all(root);
}

TEST_CASE("a session keeps the results of a run that its boards only say, with the settings they give for it") {
  const fs::path root = fresh_dir("paperboat_results_said");
  const Env home("PAPERBOAT_HOME", (root / "home").string());

  // boards that say what a run on one says, and nothing of a board
  struct Saying final : core::Boards {
    core::BoardsHost host;
    explicit Saying(core::BoardsHost h) : host(std::move(h)) {}
    void watch(const std::string&, const std::string&) override {}
    void start(core::BoardJob job) override {
      host.written(job.id, {{"solver", "rk4"}, {"on", job.on}});
      host.emit({{"type", "run.started"}, {"run", job.id}});
      for (const double t : {0.0, 0.01, 0.03}) host.emit({{"type", "signal"}, {"node", "shows"}, {"t", t}, {"v", t}});
      host.emit({{"type", "run.finished"}, {"run", job.id}, {"status", "done"}});
    }
    bool cancel() override { return false; }
    void stop() override {}
    bool busy() const override { return false; }
    std::string run() const override { return {}; }
    bool set(const std::string&, const std::string&, double) override { return false; }
    void key(const std::string&, bool) override {}
    void control(const std::string&, double) override {}
    void variables(const json&) override {}
  };
  core::set_boards([](core::BoardsHost host) { return std::make_unique<Saying>(std::move(host)); });

  tk::Registry registry = rig::registry();
  const auto catalog = tk::load_descriptor(
      "domain = \"rig\"\nimport = [\"board\"]\n[graph]\nnodes = [{ id = \"shows\", type = \"display\" }]\n", registry);
  const core::Station station{.engine = "rig", .catalog = &catalog};

  std::mutex mutex;
  json finished;
  {
    core::Session session(station, [&](const std::string& text) {
      const json m = json::parse(text, nullptr, false);
      const std::lock_guard lock(mutex);
      if (m.is_object() && m.value("type", "") == "run.finished") finished = m;
    });
    session.on_message(json{{"type", "target.run"},
                            {"graph", json::parse(catalog.graph)},
                            {"settings", {{"on", "maker/board"}, {"solver", "rk45"}}}}
                           .dump());
    for (int i = 0; i < 500; ++i) {
      if (const std::lock_guard lock(mutex); !finished.is_null()) break;
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
  }
  core::set_boards({});

  REQUIRE(finished.contains("results"));
  CHECK(finished["results"]["guaranteed"] == false);
  const auto kept = pbr::Results::open(core::results_spool_dir() / finished["results"]["run"].get<std::string>());
  const auto& solver = kept.manifest().at("results").at("solver");
  CHECK(solver.string_or("on") == "maker/board");
  CHECK(solver.string_or("name") == "rk4");
  REQUIRE(kept.tables.size() == 1);
  CHECK(kept.columns(kept.tables.front()->string_or("id")).front().values.size() == 3);
  fs::remove_all(root);
}

TEST_CASE("a random flow run again with the seed its results keep gives the same tables (#465)") {
  const fs::path spool = fresh_dir("paperboat_results_seeds");
  const auto tables = [&](double seed) {
    const Ran ran = run_into(spool, random_flow(seed));
    const auto r = pbr::Results::open(ran.folder);
    return std::pair(part_hash(r, "tables/main.csv"), seed_of(r, "noise"));
  };
  // seeded: the same seed, the same tables
  const auto [seeded, seven] = tables(7);
  CHECK(seven == 7);
  CHECK(tables(7).first == seeded);
  // unseeded: it draws one and says it; that seed again gives its tables
  const auto [drawn, seed] = tables(0);
  REQUIRE(seed.has_value());
  CHECK(*seed != 0);
  CHECK(tables(static_cast<double>(*seed)).first == drawn);
  CHECK(drawn != seeded);
  fs::remove_all(spool);
}

TEST_CASE("the spool keeps the last runs, and --results gets the zip form (#465)") {
  const fs::path spool = fresh_dir("paperboat_results_kept");
  const fs::path target = fresh_dir("paperboat_results_target") / "runs" / "rig-run.pbr";
  write(spool / ".20000101-000000-000-1-run-1.pbr.writing" / "manifest.toml", "left by a crash");
  for (int i = 0; i < 4; ++i) run_into(spool, random_flow(1), {}, {}, i == 3 ? target : fs::path());
  std::vector<std::string> left;
  for (const auto& e : fs::directory_iterator(spool)) left.push_back(e.path().filename().string());
  CHECK(left.size() == core::kKeptRuns);
  for (const auto& name : left) CHECK(name.ends_with(".pbr"));  // the crash's folder went first

  REQUIRE(fs::is_regular_file(target));
  const auto zipped = pbr::Results::open(target);
  CHECK(zipped.container.form == "zip");
  for (const auto& [part, state] : zipped.check()) CHECK(state == "ok");
  CHECK(zipped.manifest().at("results").at("run").at("status").as_string() == "finished");
  CHECK_FALSE(fs::exists(target.parent_path() / ".rig-run.pbr.zipping"));
  fs::remove_all(spool);
  fs::remove_all(target.parent_path().parent_path());
}

TEST_CASE("a results file asked by --results keeps the mode of the one it replaces, and never a read-only one (#608)") {
  const fs::path dir = fresh_dir("paperboat_results_mode");
  const fs::path target = dir / "rig.pbr";
  write(target, "an earlier run");
  const auto run = [&] {
    core::RunResults results({.run = "run-1", .engine = "rig", .target = target, .spool = dir / "spool"});
    results.add({{"type", "run.finished"}, {"run", "run-1"}, {"status", "done"}});
    return results.error();
  };
  const fs::perms mine = fs::perms::owner_read | fs::perms::owner_write;
  fs::permissions(target, mine);
  CHECK(run() == "");
  CHECK((fs::status(target).permissions() == mine));
  CHECK(pbr::Results::open(target).container.form == "zip");

  write(target, "an earlier run");
  fs::permissions(target, fs::perms::owner_read);
  CHECK_THAT(run(), ContainsSubstring("rig.pbr is read-only"));
  CHECK((fs::status(target).permissions() == fs::perms::owner_read));
  std::ifstream in(target);
  CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == "an earlier run");
  CHECK_FALSE(fs::exists(dir / ".rig.pbr.zipping"));
  fs::permissions(target, mine);
  fs::remove_all(dir);
}

TEST_CASE("a run that never finishes leaves a readable folder, stopped where it stopped (#465)") {
  const fs::path spool = fresh_dir("paperboat_results_crash");
  fs::path folder;
  {
    core::RunResults results({.run = "run-1", .engine = "rig", .spool = spool});
    const auto sink = results.records();
    results.add({{"type", "run.started"}, {"run", "run-1"}});
    results.add({{"type", "run.seeds"}, {"run", "run-1"}, {"seeds", {{{"node", "noise"}, {"seed", 42}}}}});
    for (int i = 0; i < 5; ++i) {  // every series 0, as a station's module in Paperboat's station host leaves it
      const std::vector<core::Sample> samples = {
          {.node = "scope", .port = "a", .t = i * 0.1, .v = i * 1.0, .series = 0},
          {.node = "scope", .port = "b", .t = i * 0.1, .v = std::vector<double>{1.0 * i, -1.0 * i}, .series = 0},
          {.node = "readout", .port = "", .t = i * 0.1, .v = std::string("at ") + std::to_string(i), .series = 0}};
      sink(samples);
    }
    results.add({{"type", "log"}, {"level", "warn"}, {"text", "about to stop"}});
    folder = results.folder();
    CHECK_FALSE(results.finished());
  }  // gone without run.finished: as a crash leaves it
  REQUIRE(fs::is_directory(folder));
  CHECK(folder.filename().string().ends_with(".pbr.writing"));
  const auto r = pbr::Results::open(folder);
  CHECK(r.container.state == "writing");
  CHECK(r.stopped());
  CHECK(r.manifest().at("results").at("run").at("status").as_string() == "running");
  const auto ids = [&] {
    std::vector<std::string> out;
    for (const auto& c : r.columns("main")) out.push_back(c.id);
    return out;
  }();
  CHECK(ids == std::vector<std::string>{"t", "readout", "scope.a", "scope.b[1]", "scope.b[2]"});
  const auto b = r.series("scope.b");
  REQUIRE(b.t.size() >= 4);  // its rows up to the last whole one
  CHECK(std::get<double>(b.value[3].at(1)) == -3.0);
  CHECK(r.signal("readout")->string_or("type") == "text");
  CHECK(seed_of(r, "noise") == 42);
  fs::remove_all(spool);
}

TEST_CASE("a headless --run writes the results file PAPERBOAT_RESULTS names (#465)") {
  const fs::path dir = fresh_dir("paperboat_results_headless");
  const fs::path target = dir / "out" / "rig.pbr";
  const core::Station station{
      .engine = "rig", .catalog = &rig::catalog(), .run = {.dt = 0.01, .duration = 0.5, .real_time = false}};
  std::ostringstream out;
  std::string status;
  {
    const Env wanted("PAPERBOAT_RESULTS", target.string());
    status = core::run_starter(station, out, std::vector<std::pair<std::string, std::string>>{});
  }
  CHECK(status == "done");
  REQUIRE(fs::is_regular_file(target));
  const auto r = pbr::Results::open(target);
  CHECK(r.manifest().at("results").at("run").at("status").as_string() == "finished");
  CHECK(r.series("graph-x").t.size() > 10);
  fs::remove_all(dir);
}

TEST_CASE("a run that goes keeps its results, however many newer ones come and go") {
  const fs::path spool = fresh_dir("paperboat_results_going");
  const auto newer = [&] {
    for (std::size_t i = 0; i <= core::kKeptRuns; ++i) run_into(spool, random_flow(1));
  };
  fs::path folder;
  {
    core::RunResults going({.run = "run-1", .engine = "rig", .spool = spool});
    newer();
    CHECK(fs::is_directory(going.folder()));
    going.add({{"type", "run.finished"}, {"run", "run-1"}, {"status", "done"}});
    CHECK(going.error().empty());
    REQUIRE(going.finished());
    folder = going.folder();
    CHECK(pbr::Results::open(folder).manifest().at("results").at("run").at("status").as_string() == "finished");
    newer();  // it is over, and still shown
    CHECK(fs::is_directory(folder));
  }
  newer();  // nobody holds it: it goes, as the oldest does
  CHECK_FALSE(fs::exists(folder));
  CHECK(static_cast<std::size_t>(std::distance(fs::directory_iterator(spool), {})) == core::kKeptRuns);
  fs::remove_all(spool);
}

TEST_CASE("a shared hub's runs are kept apart: twenty of them leave the host's last runs where they are") {
  const fs::path home = fresh_dir("paperboat_results_host"), share = fresh_dir("paperboat_results_share");
  const Env hosts("PAPERBOAT_HOME", home.string()), none("PAPERBOAT_SHARE_HOME", "");
  const auto names = [](const fs::path& dir) {
    std::set<std::string> out;
    for (const auto& e : fs::directory_iterator(dir)) out.insert(e.path().filename().string());
    return out;
  };
  const fs::path runs = home / "cache" / "pbr" / "spool", own = core::results_spool_dir();
  CHECK(own == runs / "simplicial");
  for (std::size_t i = 0; i < core::kKeptRuns; ++i) run_into(core::results_spool_dir(), random_flow(1));
  const auto last = names(own);
  REQUIRE(last.size() == core::kKeptRuns);
  {
    const Env shared("PAPERBOAT_SHARE_HOME", share.string());
    CHECK(core::results_spool_dir() == runs / ("simplicial-" + share.filename().string()));
    for (int i = 0; i < 20; ++i) run_into(core::results_spool_dir(), random_flow(1));
    CHECK(names(core::results_spool_dir()).size() == core::kKeptRuns);
  }
  CHECK(core::results_spool_dir() == own);
  CHECK(names(own) == last);
  fs::remove_all(home);
  fs::remove_all(share);
}

#if !defined(_WIN32)
namespace {

// Paperboat's results service, $PBR_SERVICE (scripts/build_pbr_service.sh), where a run looks for it: its runs are kept
// in `home`, this process's own or another
struct Service {
  fs::path run;  // its socket's folder, one for each `home`: cases run side by side under `ctest -j`
  Env runtime;
  int pid = 0;
  explicit Service(const fs::path& home)
      : run(fresh_dir(home.filename().string() + "_run")), runtime("PAPERBOAT_RUNTIME_DIR", run.string()) {
    const char* bin = std::getenv("PBR_SERVICE");
    if (!bin || !*bin) SKIP("no results service: set PBR_SERVICE (scripts/build_pbr_service.sh)");
    const fs::path socket = run / "pbr.sock";
    pid = core::ProcessRunner::run_detached({bin, "--socket", socket.string()}, run,
                                            {{"PAPERBOAT_HOME", home.string()}}, run / "log");
    REQUIRE(pid > 0);
    for (int i = 0; i < 200 && !fs::exists(socket); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    REQUIRE(fs::exists(socket));
  }
  void stop() {
    if (pid > 0) core::ProcessRunner::kill_pid(pid);
    pid = 0;
  }
  ~Service() {
    stop();
    fs::remove_all(run);
  }
};

std::size_t runs_in(const fs::path& spool) {
  std::error_code ec;
  return static_cast<std::size_t>(std::distance(fs::directory_iterator(spool, ec), {}));
}

}  // namespace

TEST_CASE("a run's results are the same whether Paperboat's results service writes them or the engine does (#542)") {
  const fs::path home = fresh_dir("paperboat_results_same");
  const Env own("PAPERBOAT_HOME", home.string()), none("PAPERBOAT_SHARE_HOME", "");
  const Service service(home);
  const Ran asked = run_into({}, random_flow(7)), alone = run_into(home / "alone", random_flow(7));
  CHECK(asked.folder.parent_path() == home / "cache" / "pbr" / "spool" / "simplicial");
  const auto a = pbr::Results::open(asked.folder), b = pbr::Results::open(alone.folder);
  CHECK(a.container.state == "complete");
  for (const auto& [part, state] : a.check()) CHECK(state == "ok");
  REQUIRE(a.tables.size() == b.tables.size());
  std::set<std::string> parts, expected;
  for (const auto& [name, part] : a.container.parts) parts.insert(name);
  for (const auto& [name, part] : b.container.parts) expected.insert(name);
  CHECK(parts == expected);
  for (const auto& name : expected)
    if (name.starts_with("tables/")) CHECK(part_hash(a, name) == part_hash(b, name));
  CHECK(seed_of(a, "noise") == 7);
  CHECK(a.parameters().size() == b.parameters().size());
  CHECK(a.manifest().at("results").at("signal") == b.manifest().at("results").at("signal"));
  CHECK(a.manifest().at("results").at("run").at("status").as_string() == "finished");
  // it keeps as many runs as the engine alone
  for (std::size_t i = 0; i <= core::kKeptRuns; ++i) run_into({}, random_flow(1));
  CHECK(runs_in(core::results_spool_dir()) == core::kKeptRuns);
  CHECK_FALSE(fs::exists(asked.folder));
  fs::remove_all(home);
}

TEST_CASE("a run whose results service goes away keeps what it had, and says that the rest is lost (#542)") {
  const fs::path home = fresh_dir("paperboat_results_gone");
  const Env own("PAPERBOAT_HOME", home.string()), none("PAPERBOAT_SHARE_HOME", "");
  Service service(home);
  core::RunResults going({.run = "run-1", .engine = "rig", .guaranteed = true});
  const auto sink = going.records();
  const auto sample = [&](double t) {
    sink(std::vector<core::Sample>{{.node = "scope-n", .port = "a", .t = t, .v = t}});
  };
  for (int i = 0; i < 5; ++i) sample(i * 0.1);
  const fs::path folder = going.folder();
  REQUIRE(fs::is_directory(folder));
  service.stop();
  for (int i = 5; i < 10; ++i) sample(i * 0.1);
  going.add({{"type", "run.finished"}, {"run", "run-1"}, {"status", "done"}});
  CHECK_FALSE(going.error().empty());
  CHECK_FALSE(going.finished());
  CHECK(fs::is_directory(folder));
  CHECK(pbr::Results::open(folder).container.state == "writing");
  fs::remove_all(home);
}

TEST_CASE("without a results service that keeps this home's runs the engine writes them itself (#542)") {
  const fs::path home = fresh_dir("paperboat_results_alone"), other = fresh_dir("paperboat_results_other");
  const Env own("PAPERBOAT_HOME", home.string()), none("PAPERBOAT_SHARE_HOME", "");
  SECTION("none is there") {
    const fs::path empty = fresh_dir("paperboat_results_empty");
    const Env runtime("PAPERBOAT_RUNTIME_DIR", empty.string());
    for (std::size_t i = 0; i <= core::kKeptRuns; ++i) run_into({}, random_flow(1));
    CHECK(runs_in(core::results_spool_dir()) == core::kKeptRuns);
    fs::remove_all(empty);
  }
  SECTION("a file where its socket would be") {
    const fs::path empty = fresh_dir("paperboat_results_empty");
    const Env runtime("PAPERBOAT_RUNTIME_DIR", empty.string());
    write(empty / "pbr.sock", "");
    CHECK(run_into({}, random_flow(1)).folder.parent_path() == core::results_spool_dir());
    fs::remove_all(empty);
  }
  SECTION("the one that is there keeps another home's") {
    const Service service(other);
    CHECK(run_into({}, random_flow(1)).folder.parent_path() == core::results_spool_dir());
    CHECK(runs_in(other / "cache" / "pbr" / "spool" / "simplicial") == 0);
  }
  CHECK(core::results_spool_dir() == home / "cache" / "pbr" / "spool" / "simplicial");
  fs::remove_all(home);
  fs::remove_all(other);
}

TEST_CASE("the runs an earlier Simplicial kept in a folder of its own go with the next run") {
  const fs::path home = fresh_dir("paperboat_results_former");
  const Env own("PAPERBOAT_HOME", home.string()), none("PAPERBOAT_SHARE_HOME", ""),
      runtime("PAPERBOAT_RUNTIME_DIR", (home / "run").string());
  const fs::path former = home / "cache" / "simplicial" / "runs";
  run_into(former, random_flow(1));
  REQUIRE(runs_in(former) == 1);
  write(home / "cache" / "simplicial" / "examples" / "kept.txt", "an example's build");
  run_into({}, random_flow(1));
  CHECK_FALSE(fs::exists(former));
  CHECK(fs::exists(home / "cache" / "simplicial" / "examples" / "kept.txt"));
  fs::remove_all(home);
}
#endif

// The kept bench run (engine/bench/results/pid-position.pbr): what `paperboat run --results` wrote of a station's
// module in Paperboat's station host, kept for JulixBase.jl's cross-check. CI's station host check writes it again
// and holds the new one to it table by table; web/scripts/results-read.ts reads it with the kit's reader.
TEST_CASE("the kept bench run reads back whole with the engine's reader (#465)") {
  const fs::path kept = fs::path(PAPERBOAT_BENCH_RESULTS) / "pid-position.pbr";
  REQUIRE(fs::is_regular_file(kept));
  const auto r = pbr::Results::open(kept);
  CHECK(r.container.form == "zip");
  CHECK(r.container.state == "complete");
  CHECK(r.unknown().empty());
  for (const auto& [part, state] : r.check()) CHECK(state == "ok");
  const auto& results = r.manifest().at("results");
  CHECK(results.at("guaranteed").as_bool());
  CHECK(results.at("run").at("status").as_string() == "finished");
  bool module = false;
  for (const auto& c : r.manifest().at("component").items())
    if (c.string_or("kind") == "module") module = c.string_or("sha256").starts_with("sha256:");
  CHECK(module);
  REQUIRE_FALSE(r.tables.empty());
  for (const auto* t : r.tables) {
    const std::string id = t->string_or("id");
    const auto columns = r.columns(id);
    REQUIRE(columns.size() > 1);
    CHECK(columns.front().id == "t");
    CHECK(static_cast<std::int64_t>(columns.front().values.size()) == t->at("rows").as_int());
    for (const auto& c : columns) CHECK(c.values.size() == columns.front().values.size());
  }
  CHECK(r.events().back().kind == "stop");
  CHECK_FALSE(r.parameters().empty());
}
