// A session over a Page that isn't the station's own code (page.hpp, paperboat#301): what Paperboat's station host
// serves for a station's module. The session keeps the protocol; the page answers everything it computes.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iostream>
#include <condition_variable>
#include <mutex>
#include <numeric>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <paperboat/pbr/results.hpp>

#include "paperboat/core/page.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/toolkit/output.hpp"
#include "paperboat/toolkit/registry.hpp"
#include "paperboat/toolkit/wasm_plugin.hpp"
#include "received.hpp"

using Catch::Matchers::ContainsSubstring;
namespace core = paperboat::core;
namespace pbr = paperboat::pbr;
namespace tk = paperboat::toolkit;
using json = nlohmann::json;

namespace {

// A block and a station object that only take a file.
struct Nothing final : tk::Block {
  static constexpr bool values_ports = true;
  tk::Values step(const tk::Context&, const tk::Values&) override { return {}; }
};
// A block that writes a file as a toolkit's Save does: the extension added as it is made, output_file asked as it writes.
struct Writer final : tk::Block {
  static constexpr bool values_ports = true;
  Writer(const tk::Values&, const tk::Config& config) : file(config.at("path")) {
    if (std::filesystem::path(file).extension().empty()) file += ".txt";
  }
  tk::Values step(const tk::Context&, const tk::Values&) override {
    const auto at = tk::output_file(file);
    if (at.has_parent_path()) std::filesystem::create_directories(at.parent_path());
    std::ofstream(at) << "new";
    return {};
  }
  std::string file;
};
struct Thing final : tk::StationObject {
  tk::Values read() const override { return {}; }
  void step(const tk::Context&, const tk::Values&) override {}
  std::vector<tk::Entity> entities(const std::string&, double) const override { return {}; }
};

// A page that answers from canned JSON and says what it was asked.
struct Asked {
  std::mutex mutex;
  std::condition_variable changed;
  std::vector<std::string> calls;
  json last_run_settings, last_graph, last_analysis;
  bool last_run_paced = true;
  bool hold = false;
  std::vector<std::string> keys_seen;
  std::vector<core::RunDataSource> run_sources;
  std::string run_status = "done";
  bool opens_folder = false;  // PageInfo::opened_folder, as the scratchpad's
  std::string reads;          // the folder an analysis was let to read
  void add(std::string call) {
    std::lock_guard lock(mutex);
    calls.push_back(std::move(call));
    changed.notify_all();
  }
};

class CannedPage : public core::Page {
 public:
  // `dir`: a station host's page for the station there (it only relaunches on station.restart)
  explicit CannedPage(Asked& asked, std::filesystem::path dir = {}) : asked_(asked) {
    if (!dir.empty()) {
      info_.dir = std::move(dir);
      info_.rebuilds = false;
    }
    info_.engine = "canned";
    info_.domain = "canned";
    info_.run.real_time = false;
    info_.opened_folder = asked.opens_folder;
    info_.station = {{"objects", json::array({{{"id", "tank"}, {"type", "tank"}}})}};
    info_.variables = json::array({{{"name", "level"}, {"type", "number"}, {"value", 1}}});
  }
  const core::PageInfo& info() const override { return info_; }
  core::PageHello hello() override {
    asked_.add("hello");
    return {.station_view = {{"view", "scene"}},
            .flows = json::array({"signal"}),
            .catalog = {{"type", "catalog"}, {"blocks", json::array()}},
            .graph = {{"nodes", json::array()}, {"edges", json::array()}}};
  }
  std::vector<json> show(const json& station, const json& variables, bool report) override {
    asked_.add("show");
    if (variables.is_array() && !variables.empty() && variables[0].value("value", json()) == "bad")
      throw core::PageError(core::PageError::Kind::variables, "level: not a number", "level");
    std::vector<json> out;
    if (report) out.push_back({{"type", "variables.values"}, {"values", {{"level", variables[0]["value"]}}}});
    out.push_back({{"type", "scene"}, {"entities", json::array()}, {"objects", station["objects"].size()}});
    return out;
  }
  json values(const json& variables) override {
    asked_.add("values");
    return {{"level", variables[0]["value"]}};
  }
  json analyse(const json& request, const json&, const json&) override {
    asked_.last_analysis = request;
    if (const auto* opened = paperboat::toolkit::OpenedFolder::current()) asked_.reads = opened->string();
    asked_.add("analyse");
    return {{"type", "analysis.result"}, {"id", request["id"]}, {"result", "canned"}};
  }
  core::FlowStart flow_start(const json& psf) override {
    asked_.add("flow_start");
    return {.graph = {{"nodes", json::array()}},
            .station = info_.station,
            .variables = info_.variables,
            .run = psf.is_object() ? psf.value("run", json()) : json(),
            .misfits = {"objects.x: no object x"}};
  }
  std::string run(const std::string& id, const json& graph, const json&, const json&, const json& settings,
                  const core::Emit& emit, const core::Records&, const core::LiveRun& live,
                  const std::stop_token&) override {
    std::vector<core::RunDataSource> sources;
    std::string status;
    {
      std::lock_guard lock(asked_.mutex);
      asked_.last_graph = graph;
      asked_.last_run_settings = settings;
      asked_.last_run_paced = live.paced;
      sources = asked_.run_sources;
      status = asked_.run_status;
      if (live.keys)
        for (const auto& k : live.keys()) asked_.keys_seen.push_back(k);
    }
    asked_.add("run");
    emit({{"type", "run.started"}, {"run", id}});
    if (live.report_source)
      for (const auto& source : sources) live.report_source(source);
    {
      std::unique_lock lock(asked_.mutex);
      asked_.changed.wait_for(lock, std::chrono::seconds(10), [&] { return !asked_.hold; });
    }
    emit({{"type", "run.finished"}, {"run", id}, {"status", status}});
    return status;
  }

 private:
  Asked& asked_;
  core::PageInfo info_;
};

// A run that says `lines` log lines of `bytes` each, then ends: how many it has said, and whether it has returned.
class TalkingPage final : public CannedPage {
 public:
  TalkingPage(Asked& asked, int lines, std::size_t bytes, std::atomic<int>& said, std::atomic<bool>& returned)
      : CannedPage(asked), lines_(lines), bytes_(bytes), said_(said), returned_(returned) {}
  std::string run(const std::string& id, const json&, const json&, const json&, const json&, const core::Emit& emit,
                  const core::Records&, const core::LiveRun&, const std::stop_token& stop) override {
    for (int i = 0; i < lines_ && !stop.stop_requested(); ++i) {
      // Dots: the results file looks for keys in a log line, which takes long where every letter may begin one.
      emit({{"type", "log"}, {"level", "info"}, {"text", std::to_string(i) + " " + std::string(bytes_, '.')}});
      ++said_;
    }
    emit({{"type", "run.finished"}, {"run", id}, {"status", "done"}});
    returned_ = true;
    return "done";
  }

 private:
  int lines_;
  std::size_t bytes_;
  std::atomic<int>& said_;
  std::atomic<bool>& returned_;
};

// A client that takes nothing while stalled, as a socket whose reader has stopped: send() waits.
struct Client {
  std::mutex mutex;
  std::condition_variable changed;
  bool stalled = false;
  std::vector<json> got;
  core::Session::Send send() {
    return [this](const std::string& text) {
      std::unique_lock lock(mutex);
      changed.wait(lock, [&] { return !stalled; });
      receive(got, text);
      changed.notify_all();
    };
  }
  void stall(bool on) {
    std::lock_guard lock(mutex);
    stalled = on;
    changed.notify_all();
  }
  bool finishes() {
    std::unique_lock lock(mutex);
    return changed.wait_for(lock, std::chrono::seconds(20), [&] {
      return std::ranges::any_of(got, [](const json& m) { return m.value("type", "") == "run.finished"; });
    });
  }
  // the run's log lines as they came, each by its number
  std::vector<int> lines() {
    std::lock_guard lock(mutex);
    std::vector<int> out;
    for (const auto& m : got)
      if (m.value("type", "") == "log") out.push_back(std::stoi(m["text"].get<std::string>()));
    return out;
  }
};

bool soon(const std::function<bool()>& holds) {
  for (int i = 0; i < 500 && !holds(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  return holds();
}

// A PAPERBOAT_HOME of the test's own, as long as it lives: its runs' results are apart from the other tests'
struct ScopedHome {
  std::filesystem::path path =
      std::filesystem::temp_directory_path() /
      ("pb-page-home-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  const char* previous = std::getenv("PAPERBOAT_HOME");
  std::string saved = previous ? previous : "";
  ScopedHome() {
    std::filesystem::remove_all(path);
    setenv("PAPERBOAT_HOME", path.c_str(), 1);
  }
  ~ScopedHome() {
    if (previous) setenv("PAPERBOAT_HOME", saved.c_str(), 1);
    else unsetenv("PAPERBOAT_HOME");
    std::filesystem::remove_all(path);
  }
};

}  // namespace

TEST_CASE("interactive and headless Page runs persist host-reported data sources") {
  const ScopedHome scoped_home;
  const auto& home = scoped_home.path;

  const auto source = [&](const std::string& name, const std::string& bytes) {
    return core::RunDataSource{
        .file = home / name, .bytes = bytes.size(), .sha256 = "sha256:" + pbr::sha256_hex(bytes)};
  };
  const auto result_for = [&](const std::string& path) {
    const auto spool = home / "cache" / "pbr" / "spool" / "simplicial";
    if (!std::filesystem::is_directory(spool)) return std::filesystem::path();
    for (const auto& entry : std::filesystem::directory_iterator(spool)) {
      if (!entry.path().filename().string().ends_with(".pbr")) continue;
      const auto results = pbr::Results::open(entry.path());
      if (const auto* sources = results.manifest().find("source"))
        for (const auto& item : sources->items())
          if (item.string_or("path") == path && item.string_or("role") == "data") return entry.path();
    }
    return std::filesystem::path();
  };

  const auto hub = home / "hub";
  std::filesystem::create_directories(hub / ".paperboat");
  std::ofstream(hub / ".paperboat" / "hub.toml") << "";

  Asked interactive;
  interactive.run_sources = {source("hub/data/interactive.pbr", "interactive bytes")};
  std::vector<json> sent;
  std::mutex mutex;
  std::condition_variable got;
  {
    core::Session session(std::make_unique<CannedPage>(interactive), [&](const std::string& text) {
      std::lock_guard lock(mutex);
      receive(sent, text);
      got.notify_all();
    });
    session.on_message(json({{"type", "graph.run"},
                             {"graph", {{"nodes", json::array()}}},
                             {"flow_file", (hub / "flows" / "a.psf").string()}})
                           .dump());
    std::unique_lock lock(mutex);
    REQUIRE(got.wait_for(lock, std::chrono::seconds(10), [&] {
      return std::ranges::any_of(sent, [](const json& message) { return message.value("type", "") == "run.finished"; });
    }));
  }
  const auto interactive_result = result_for("data/interactive.pbr");  // from the saved flow's hub
  REQUIRE_FALSE(interactive_result.empty());
  const auto interactive_file = pbr::Results::open(interactive_result);
  CHECK(interactive_file.manifest().at("results").at("run").at("status").as_string() == "finished");

  Asked headless;
  headless.run_sources = {source("headless.pbr", "headless bytes")};
  CannedPage page(headless);
  std::ostringstream out;
  CHECK(core::run_starter(page, out) == "done");
  const auto headless_result = result_for("headless.pbr");
  REQUIRE_FALSE(headless_result.empty());
  const auto headless_file = pbr::Results::open(headless_result);
  CHECK(headless_file.manifest().at("results").at("run").at("status").as_string() == "finished");
  CHECK_FALSE(headless_file.manifest().at("source").items().empty());
}

TEST_CASE(
    "a session over another page: the handshake, a station's show, analyses and runs come from the page (paperboat#301)") {
  Asked asked;
  std::vector<json> sent;
  std::mutex mutex;
  std::condition_variable got;
  core::Session session(std::make_unique<CannedPage>(asked), [&](const std::string& text) {
    std::lock_guard lock(mutex);
    receive(sent, text);
    got.notify_all();
  });
  const auto of_type = [&](const std::string& type) {
    std::lock_guard lock(mutex);
    std::vector<json> out;
    for (const auto& m : sent)
      if (m.value("type", "") == type) out.push_back(m);
    return out;
  };
  // the handshake: hello with the page's engine and flows, its catalog, the starter's scene and the loads
  REQUIRE(of_type("hello").size() == 1);
  CHECK(of_type("hello")[0]["engine"] == "canned");
  CHECK(of_type("hello")[0]["flows"] == json::array({"signal"}));
  CHECK(of_type("catalog").size() == 1);
  CHECK(of_type("scene").size() == 1);
  CHECK(of_type("variables.values")[0]["values"]["level"] == 1);
  CHECK(of_type("graph.load").size() == 1);

  // variables.set: the page shows them; one it refuses comes back as the error the Variables card shows
  session.on_message(
      json({{"type", "variables.set"}, {"variables", {{{"name", "level"}, {"type", "number"}, {"value", "bad"}}}}})
          .dump());
  CHECK(of_type("variables.values").back()["error"] == "level: not a number");
  CHECK(of_type("variables.values").back()["at"] == "level");
  CHECK_THAT(of_type("log").back()["text"].get<std::string>(),
             ContainsSubstring("invalid variables: level: not a number"));
  CHECK(of_type("log").back()["msg"] == "simplicial.msg.invalid-variables");  // its entry in the catalogue

  const auto flow = std::filesystem::temp_directory_path() / "flows" / "nested" / "saved.psf";
  session.on_message(json({{"type", "analysis.request"},
                           {"id", "r0"},
                           {"analysis", "x"},
                           {"flow_file", flow.string()},
                           {"graph", {{"nodes", json::array()}}}})
                         .dump());
  CHECK(asked.last_analysis.at("graph").at("flow_dir") == flow.parent_path().generic_string());
  // analysis.request: the page's answer
  session.on_message(json({{"type", "analysis.request"}, {"id", "r1"}, {"analysis", "x"}}).dump());
  CHECK(of_type("analysis.result").back()["result"] == "canned");
  // a page of before tune.request takes it for an analysis it doesn't have
  session.on_message(json({{"type", "tune.request"}, {"id", "t1"}, {"pid", "p"}}).dump());
  CHECK(of_type("tune.result").back()["id"] == "t1");
  CHECK_THAT(of_type("tune.result").back()["error"].get<std::string>(), ContainsSubstring("build it again"));

  // graph.run: on the page, live (paced), with the keys held down
  session.on_message(json({{"type", "input"}, {"key", "KeyW"}, {"down", true}}).dump());
  session.on_message(json({{"type", "graph.run"},
                           {"graph", {{"nodes", json::array()}}},
                           {"flow_file", flow.string()},
                           {"settings", {{"duration", 2}}}})
                         .dump());
  {
    std::unique_lock lock(mutex);
    REQUIRE(got.wait_for(lock, std::chrono::seconds(10), [&] {
      for (const auto& m : sent)
        if (m.value("type", "") == "run.finished") return true;
      return false;
    }));
  }
  std::lock_guard lock(asked.mutex);
  CHECK(asked.last_graph.at("flow_dir") == flow.parent_path().generic_string());
  CHECK(asked.last_run_settings == json({{"duration", 2}}));
  CHECK(asked.last_run_paced);
  CHECK(asked.keys_seen == std::vector<std::string>{"KeyW"});
}

TEST_CASE(
    "a headless --run on another page: its flow file's start, never paced, --duration under the file's own (paperboat#301)") {
  Asked asked;
  CannedPage page(asked);
  std::ostringstream out;
  CHECK(core::run_starter(page, out, {{"level", "4"}}, 3.0) == "done");
  CHECK(asked.last_run_settings == json({{"duration", 3.0}}));
  CHECK_FALSE(asked.last_run_paced);
  CHECK_THAT(out.str(), ContainsSubstring("flow file: left out objects.x: no object x"));
  CHECK_THAT(out.str(), ContainsSubstring("\"run.finished\""));
  // --var for a variable the page doesn't have is refused, as a station refuses it
  CHECK_THROWS_WITH(core::run_starter(page, out, {{"nope", "1"}}), ContainsSubstring("no such variable"));
}

TEST_CASE(
    "a station host's main over its pages: the station's command line, PAPERBOAT_RUN, --psf and --catalog (paperboat#301)") {
  Asked asked;
  std::vector<core::PageStart> starts;
  const core::PageMaker pages = [&](const core::PageStart& start) {
    starts.push_back(start);
    return std::make_unique<CannedPage>(asked);
  };
  const auto dir = std::filesystem::temp_directory_path() /
                   ("pb-page-main-" + std::to_string(reinterpret_cast<std::uintptr_t>(&asked)));
  std::filesystem::create_directories(dir);
  const auto psf = dir / "lift.paperboat.psf";
  std::ofstream(psf) << R"({"paperboat": 1, "run": {"duration": 4}})";
  const auto call = [&](std::vector<std::string> args) {
    std::vector<char*> argv;
    for (auto& a : args) argv.push_back(a.data());
    std::ostringstream out;
    auto* was = std::cout.rdbuf(out.rdbuf());
    const int code = core::main(pages, static_cast<int>(argv.size()), argv.data(), 0);
    std::cout.rdbuf(was);
    return std::pair{code, out.str()};
  };

  ::setenv("PAPERBOAT_RUN", R"({"dt": 0.5})", 1);
  const auto [code, out] = call({"station", "--catalog", "--psf", psf.string()});
  ::unsetenv("PAPERBOAT_RUN");
  CHECK(code == 0);
  CHECK(json::parse(out) == json({{"blocks", json::array()}, {"objects", json::array()}}));
  REQUIRE(starts.size() == 1);
  CHECK(starts[0].run == json({{"dt", 0.5}}));
  CHECK(starts[0].psf == json({{"paperboat", 1}, {"run", {{"duration", 4}}}}));
  CHECK(starts[0].psf_name == "lift");

  // what the station's own main refuses, this one refuses the same way; a page that can't start says why
  CHECK(call({"station", "--nope"}).first == 2);
  ::setenv("PAPERBOAT_RUN", "{", 1);
  CHECK(call({"station", "--catalog"}).first == 2);
  ::setenv("PAPERBOAT_RUN", R"({"dt": "fast"})", 1);  // JSON, but not settings: refused before any page is made
  starts.clear();
  CHECK(call({"station", "--catalog"}).first == 2);
  CHECK(starts.empty());
  ::unsetenv("PAPERBOAT_RUN");
  CHECK(call({"station", "--psf", (dir / "missing.psf").string()}).first == 1);
  const core::PageMaker refusing = [](const core::PageStart&) -> std::unique_ptr<core::Page> {
    throw std::runtime_error("no module");
  };
  std::vector<std::string> args = {"station", "--catalog"};
  std::vector<char*> argv = {args[0].data(), args[1].data()};
  CHECK(core::main(refusing, 2, argv.data(), 0) == 1);
  std::filesystem::remove_all(dir);
}

TEST_CASE(
    "station.restart on a station host's page only relaunches: its station's CMakeLists.txt isn't built (paperboat#301)") {
  const auto dir = std::filesystem::temp_directory_path() /
                   ("pb-page-restart-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::remove_all(dir);
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "CMakeLists.txt") << "project(never_built)\n";
  std::mutex mutex;
  std::condition_variable restarted;
  bool relaunched = false;
  core::set_restart_handler([&] {
    std::lock_guard lock(mutex);
    relaunched = true;
    restarted.notify_all();
  });
  Asked asked;
  core::Session session(std::make_unique<CannedPage>(asked, dir), [](const std::string&) {});
  session.on_message(json({{"type", "station.restart"}}).dump());
  {
    std::unique_lock lock(mutex);
    REQUIRE(restarted.wait_for(lock, std::chrono::seconds(10), [&] { return relaunched; }));
  }
  core::set_restart_handler(nullptr);
  // nothing built: the folder holds only what it had
  std::vector<std::string> entries;
  for (const auto& e : std::filesystem::directory_iterator(dir)) entries.push_back(e.path().filename().string());
  CHECK(entries == std::vector<std::string>{"CMakeLists.txt"});
  std::filesystem::remove_all(dir);
}

TEST_CASE("a restart of a C++ station whose code has changed since its module was built says so, with the command") {
  const auto dir = std::filesystem::temp_directory_path() /
                   ("pb-page-behind-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  const auto write = [&dir](const std::string& file, const std::string& text) {
    std::filesystem::create_directories((dir / file).parent_path());
    std::ofstream(dir / file, std::ios::binary) << text;
  };
  write("main.cpp", "int main() {}\n");
  write("domain/plant/cart.hpp", "double k = 1;\n");
  write("domain/a.cpp", "double k = 2;\n");
  // as the build writes it; the hash is scripts/package_station.py's module_sources of these files and toolkits
  const std::string about = json{{"abi", 2},
                                 {"build_image", "test"},
                                 {"sources", "d26fae327cf0d5ae3123561feef6c7499bc8fb45b270e06923d4ac3253de2ea7"},
                                 {"toolkits",
                                  {{{"name", "optimization"}, {"version", "0.4.0"}, {"sources", "bb"}},
                                   {{"name", "control"}, {"version", "0.4.2"}, {"sources", "aa"}}}}}
                                .dump();

  std::mutex mutex;
  std::condition_variable changed;
  int restarts = 0;
  std::vector<std::string> behind;  // what the session said of it
  core::set_restart_handler([&] {
    std::lock_guard lock(mutex);
    ++restarts;
    changed.notify_all();
  });
  Asked asked;
  core::Session session(std::make_unique<CannedPage>(asked, dir), [&](const std::string& text) {
    const auto m = json::parse(text);
    std::lock_guard lock(mutex);
    if (m.value("msg", "") == "simplicial.msg.module-behind") behind.push_back(m.at("text"));
  });
  // restarts the station that runs the module in `folder`, and gives what was said
  const auto restart = [&](const std::filesystem::path& folder) {
    core::remember_args({"paperboat-station", "--module", (folder / "station.wasm").string()});
    std::unique_lock lock(mutex);
    behind.clear();
    const int before = restarts;
    lock.unlock();
    session.on_message(json({{"type", "station.restart"}}).dump());
    lock.lock();
    REQUIRE(changed.wait_for(lock, std::chrono::seconds(10), [&] { return restarts > before; }));
    return behind;
  };

  CHECK(restart(dir / "build-wasm").empty());  // no word of what it was built from: nothing to say
  write("build-wasm/station.wasm.json", about);
  CHECK(restart(dir / "build-wasm").empty());  // built from this code
  write("domain/a.cpp", "double k = 3;\n");
  auto said = restart(dir / "build-wasm");
  REQUIRE(said.size() == 1);  // and the station restarts all the same
  CHECK_THAT(said[0], ContainsSubstring("paperboat module build " + dir.string() + ", then restart"));
  // a module kept elsewhere (a .pst's own, an example's) is built where it is
  write("station.wasm.json", about);
  said = restart(dir);
  REQUIRE(said.size() == 1);
  CHECK_THAT(said[0], ContainsSubstring("paperboat module build " + dir.string() + " --to " + dir.string() + ", then"));
  write("domain/a.cpp", "double k = 2;\n");
  CHECK(restart(dir).empty());
  write("domain/new.cpp", "");  // a file more is other code too
  CHECK(restart(dir).size() == 1);

  core::set_restart_handler(nullptr);
  core::remember_args(std::vector<std::string>{});
  std::filesystem::remove_all(dir);
}

TEST_CASE("a station isn't restarted while a run goes on it, whoever's it is") {
  std::mutex mutex;
  std::condition_variable changed;
  std::vector<std::string> events;
  int relaunches = 0;
  core::set_restart_handler([&] {
    std::lock_guard lock(mutex);
    ++relaunches;
    changed.notify_all();
  });
  const auto listen = [&](const std::string& who) {
    return [&, who](const std::string& text) {
      const auto m = json::parse(text);
      std::lock_guard lock(mutex);
      events.push_back(who + m.value("type", "") + m.value("status", "") + m.value("msg", ""));
      changed.notify_all();
    };
  };
  const auto await = [&](const auto& seen) {
    std::unique_lock lock(mutex);
    return changed.wait_for(lock, std::chrono::seconds(10), seen);
  };
  const auto heard = [&](const std::string& event) {
    return await([&] { return std::ranges::find(events, event) != events.end(); });
  };
  const std::string run = json{{"type", "graph.run"}, {"graph", {{"nodes", json::array()}}}}.dump(),
                    restart = json{{"type", "station.restart"}}.dump();
  Asked one, two;
  one.hold = true;
  core::Session a(std::make_unique<CannedPage>(one), listen("a ")), b(std::make_unique<CannedPage>(two), listen("b "));
  a.on_message(run);
  REQUIRE(heard("a run.started"));
  a.on_message(restart);
  CHECK(heard("a logsimplicial.msg.restart-waits"));
  b.on_message(restart);
  CHECK(heard("b logsimplicial.msg.restart-waits"));
  {
    std::lock_guard lock(one.mutex);
    one.hold = false;
    one.changed.notify_all();
  }
  REQUIRE(heard("a run.finisheddone"));
  {
    std::lock_guard lock(mutex);
    CHECK(relaunches == 0);
  }
  b.on_message(restart);
  CHECK(await([&] { return relaunches == 1; }));
  {  // a window closed during its run takes it along
    Asked three;
    core::Session c(std::make_unique<CannedPage>(three), listen("c "));
    c.on_message(run);
  }
  a.on_message(restart);
  CHECK(await([&] { return relaunches == 2; }));
  core::set_restart_handler(nullptr);
}

TEST_CASE("a toolkit the station takes restarts it by itself, at once or when no run goes") {
  std::mutex mutex;
  std::condition_variable changed;
  std::vector<std::string> events;
  int relaunches = 0;
  core::set_restart_handler([&] {
    std::lock_guard lock(mutex);
    ++relaunches;
    changed.notify_all();
  });
  const auto await = [&](const auto& seen) {
    std::unique_lock lock(mutex);
    return changed.wait_for(lock, std::chrono::seconds(10), seen);
  };
  const auto heard = [&](const std::string& event) {
    return await([&] { return std::ranges::find(events, event) != events.end(); });
  };
  const auto kit = [](const std::string& kind, const std::string& name) {
    return json::array({{{"kind", kind}, {"name", name}, {"version", "1.0.0"}}});
  };
  const json installed = {{"added", kit("toolkit", "boards")}, {"removed", json::array()}};

  core::PageInfo scratchpad;  // it imports every toolkit there is
  scratchpad.opened_folder = true;
  scratchpad.rebuilds = false;
  // another station takes only what its files name
  const auto dir = std::filesystem::temp_directory_path() / "paperboat-takes-test";
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "station.toml") << "[station]\nname = \"rig\"\ntoolkits = [\"boards\", \"motors\"]\n";
  core::PageInfo rig, other;
  rig.dir = dir;
  rig.rebuilds = other.rebuilds = false;

  // nothing to start again for: a toolkit it doesn't take, one that only went, a package's subsystems, or an install
  // that leaves the station without one it needs
  CHECK(core::Session::restart_for(other, installed).empty());
  CHECK(core::Session::restart_for(scratchpad, {{"added", json::array()}, {"removed", installed["added"]}}).empty());
  CHECK(core::Session::restart_for(scratchpad, {{"added", kit("subsystem-library", "boards")}}).empty());
  CHECK(
      core::Session::restart_for(rig, {{"added", installed["added"]}, {"removed", kit("toolkit", "motors")}}).empty());

  CHECK(core::Session::restart_for(rig, installed) == "now");
  CHECK(await([&] { return relaunches == 1; }));

  Asked asked;
  asked.hold = true;
  core::Session session(std::make_unique<CannedPage>(asked), [&](const std::string& text) {
    const auto m = json::parse(text);
    std::lock_guard lock(mutex);
    events.push_back(m.value("type", "") + m.value("status", ""));
    changed.notify_all();
  });
  session.on_message(json{{"type", "graph.run"}, {"graph", {{"nodes", json::array()}}}}.dump());
  REQUIRE(heard("run.started"));
  CHECK(core::Session::restart_for(scratchpad, installed) == "after-runs");
  std::this_thread::sleep_for(std::chrono::milliseconds(800));  // longer than a start by itself waits
  {
    std::lock_guard lock(mutex);
    CHECK(relaunches == 1);
  }
  {
    std::lock_guard lock(asked.mutex);
    asked.hold = false;
    asked.changed.notify_all();
  }
  REQUIRE(heard("run.finisheddone"));
  CHECK(await([&] { return relaunches == 2; }));
  core::set_restart_handler(nullptr);
  std::filesystem::remove_all(dir);
}

TEST_CASE("a restart somebody asked for while the station starts by itself waits for no run") {
  std::mutex mutex;
  std::condition_variable changed;
  std::vector<std::string> events;
  int relaunches = 0;
  core::set_restart_handler([&] {
    std::lock_guard lock(mutex);
    ++relaunches;
    changed.notify_all();
  });
  const auto await = [&](const auto& seen) {
    std::unique_lock lock(mutex);
    return changed.wait_for(lock, std::chrono::seconds(10), seen);
  };
  Asked asked;
  asked.hold = true;
  core::Session session(std::make_unique<CannedPage>(asked), [&](const std::string& text) {
    const auto m = json::parse(text);
    std::lock_guard lock(mutex);
    events.push_back(m.value("type", ""));
    changed.notify_all();
  });
  core::PageInfo scratchpad;
  scratchpad.opened_folder = true;
  scratchpad.rebuilds = false;
  const json installed = {{"added", json::array({{{"kind", "toolkit"}, {"name", "boards"}, {"version", "1.0.0"}}})}};
  // the start by itself is under way; the key is pressed, and a run begins before the process is relaunched
  REQUIRE(core::Session::restart_for(scratchpad, installed) == "now");
  session.on_message(json{{"type", "station.restart"}}.dump());
  session.on_message(json{{"type", "graph.run"}, {"graph", {{"nodes", json::array()}}}}.dump());
  REQUIRE(await([&] { return std::ranges::find(events, "run.started") != events.end(); }));
  CHECK(await([&] { return relaunches >= 1; }));
  {
    std::lock_guard lock(asked.mutex);
    asked.hold = false;
    asked.changed.notify_all();
  }
  REQUIRE(await([&] { return std::ranges::find(events, "run.finished") != events.end(); }));
  core::set_restart_handler(nullptr);
}

TEST_CASE("shared station runs wait in order and a cancelled waiter never enters the page") {
  struct Shared {
    Shared() { setenv("PAPERBOAT_STATION_TOKEN", "test", 1); }
    ~Shared() { unsetenv("PAPERBOAT_STATION_TOKEN"); }
  } shared;
  Asked one, two, three;
  one.hold = true;
  std::mutex guard;
  std::condition_variable changed;
  std::vector<std::string> events;
  auto listen = [&](std::string prefix) {
    return [&, prefix](const std::string& text) {
      auto m = json::parse(text);
      const auto type = m.value("type", "");
      if (type.starts_with("run.")) {
        std::lock_guard lock(guard);
        events.push_back(prefix + type + m.value("status", ""));
        changed.notify_all();
      }
    };
  };
  core::Session a(std::make_unique<CannedPage>(one), listen("a"));
  core::Session b(std::make_unique<CannedPage>(two), listen("b"));
  core::Session c(std::make_unique<CannedPage>(three), listen("c"));
  auto await_event = [&](const std::string& event) {
    std::unique_lock lock(guard);
    return changed.wait_for(lock, std::chrono::seconds(5),
                            [&] { return std::find(events.begin(), events.end(), event) != events.end(); });
  };
  const auto run = json{{"type", "graph.run"}, {"graph", {{"nodes", json::array()}}}}.dump();
  a.on_message(run);
  REQUIRE(await_event("arun.started"));
  b.on_message(run);
  c.on_message(run);
  REQUIRE(await_event("brun.queued"));
  REQUIRE(await_event("crun.queued"));
  b.on_message(R"({"type":"run.cancel"})");
  REQUIRE(await_event("brun.finishedcancelled"));
  // c waits while a is in the page. Not told by which of the two connections hears first: a run gives its place away
  // before its last message has gone out
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  const auto entered = [](Asked& page) {
    std::lock_guard lock(page.mutex);
    return std::ranges::find(page.calls, "run") != page.calls.end();
  };
  CHECK_FALSE(entered(three));
  {
    std::lock_guard lock(one.mutex);
    one.hold = false;
    one.changed.notify_all();
  }
  REQUIRE(await_event("arun.finisheddone"));
  REQUIRE(await_event("crun.finisheddone"));
  CHECK(entered(three));
  CHECK_FALSE(entered(two));
}

TEST_CASE("a shared station refuses what is the host's before anything runs, and the desktop's does it") {
  const auto dir = std::filesystem::temp_directory_path() /
                   ("pb-page-host-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::create_directories(dir);
  // a paperboat that only notes what it was asked
  std::ofstream(dir / "paperboat") << "#!/bin/sh\necho \"$*\" >> \"$(dirname \"$0\")/asked\"\n";
  std::filesystem::permissions(dir / "paperboat", std::filesystem::perms::owner_all);
  struct Env {
    explicit Env(const std::filesystem::path& cli) {
      if (const char* was = std::getenv("PAPERBOAT_BIN")) bin = was;
      setenv("PAPERBOAT_BIN", cli.c_str(), 1);
    }
    ~Env() {
      if (bin.empty()) unsetenv("PAPERBOAT_BIN");
      else setenv("PAPERBOAT_BIN", bin.c_str(), 1);
      unsetenv("PAPERBOAT_STATION_TOKEN");
      core::set_restart_handler(nullptr);
    }
    std::string bin;
  } env(dir / "paperboat");
  const auto machine_asked = [&] {
    std::ifstream in(dir / "asked");
    std::stringstream all;
    all << in.rdbuf();
    return all.str().find("runtime machine init") != std::string::npos;
  };

  std::mutex mutex;
  std::condition_variable got;
  std::vector<json> sent;
  int relaunches = 0;
  std::atomic<int> published{0};
  core::set_restart_handler([&] {
    std::lock_guard lock(mutex);
    ++relaunches;
    got.notify_all();
  });
  const auto await = [&](const auto& seen) {
    std::unique_lock lock(mutex);
    return got.wait_for(lock, std::chrono::seconds(10), seen);
  };
  // every `log` with an id or a level of error since the last call
  const auto said = [&] {
    std::lock_guard lock(mutex);
    std::vector<std::string> lines;
    for (const auto& m : sent)
      if (m.value("type", "") == "log") lines.push_back(m["text"]);
    sent.clear();
    return lines;
  };
  Asked asked;
  asked.opens_folder = true;
  core::Session session(
      std::make_unique<CannedPage>(asked),
      [&](const std::string& text) {
        std::lock_guard lock(mutex);
        receive(sent, text);
        got.notify_all();
      },
      [&](const json&, const std::string&) { ++published; });
  const auto send = [&](json message) { session.on_message(message.dump()); };
  const json live = {{"type", "variables.set"}, {"source", "julix"}, {"variables", json::array()}};
  const json opened = {{"type", "workspace"}, {"folder", dir.string()}};
  const json analysis = {{"type", "analysis.request"}, {"id", "a"}, {"graph", json::object()}};
  said();

  setenv("PAPERBOAT_STATION_TOKEN", "test", 1);  // as `paperboat share` starts a station
  using Lines = std::vector<std::string>;
  send({{"type", "station.restart"}});
  CHECK(said() == Lines{"Only the host can restart the station."});
  send({{"type", "toolkit.install"}, {"name", ""}});
  CHECK(said() == Lines{"Only the host can install toolkits."});
  send({{"type", "toolkit.uninstall"}, {"name", ""}});
  CHECK(said() == Lines{"Only the host can remove toolkits."});
  send({{"type", "engine.machine"}});
  CHECK(said() == Lines{"Only the host can set up Podman."});
  send(live);
  CHECK(said() == Lines{"Only the host can share live variables."});
  CHECK(published == 0);
  send(opened);  // the page says it by itself: nothing to tell
  CHECK(said().empty());
  send(analysis);
  CHECK(asked.reads.empty());

  unsetenv("PAPERBOAT_STATION_TOKEN");  // the desktop's
  send({{"type", "toolkit.install"}, {"name", ""}});
  CHECK(said() == Lines{"toolkit.install: toolkit name is required"});
  send({{"type", "toolkit.uninstall"}, {"name", ""}});
  CHECK(said() == Lines{"toolkit.uninstall: toolkit name is required"});
  CHECK_FALSE(machine_asked());
  send({{"type", "engine.machine"}});
  REQUIRE(await([&] {
    return std::ranges::any_of(sent, [](const json& m) {
      return m.value("type", "") == "engine.event" && m["event"]["event"] == "machine.done" && m["event"]["ok"] == true;
    });
  }));
  CHECK(machine_asked());
  send(live);
  CHECK(published == 1);
  send(opened);
  send(analysis);
  CHECK(asked.reads == dir.string());
  send({{"type", "station.restart"}});
  REQUIRE(await([&] { return relaunches == 1; }));  // the shared one's never came: it was refused
  std::filesystem::remove_all(dir);
}

// The scratchpad of a shared hub is started in it (`paperboat share`): that is the folder its blocks read.
TEST_CASE("a shared scratchpad reads the hub it was started in, never a folder a person names") {
  const auto base = std::filesystem::temp_directory_path() /
                    ("pb-page-hub-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::create_directories(base / "hub" / "flows");
  std::filesystem::create_directories(base / "other");
  const auto hub = std::filesystem::canonical(base / "hub"), other = std::filesystem::canonical(base / "other");
  struct Back {
    std::filesystem::path was = std::filesystem::current_path();
    ~Back() {
      std::filesystem::current_path(was);
      unsetenv("PAPERBOAT_STATION_TOKEN");
    }
  } const back;
  std::filesystem::current_path(hub);
  const json analysis = {
      {"type", "analysis.request"}, {"id", "a"}, {"graph", json::object()}, {"flow_file", "flows/swing.psf"}};
  for (const bool shared : {true, false}) {
    INFO((shared ? "shared" : "desktop"));
    if (shared) setenv("PAPERBOAT_STATION_TOKEN", "test-token", 1);
    else unsetenv("PAPERBOAT_STATION_TOKEN");
    Asked asked;
    asked.opens_folder = true;
    core::Session session(std::make_unique<CannedPage>(asked), [](const std::string&) {});
    session.on_message(json{{"type", "workspace"}, {"folder", other.string()}}.dump());
    session.on_message(analysis.dump());
    CHECK(asked.reads == (shared ? hub : other).string());
    // a flow's own folder, which the files its blocks name are beside: the hub's person says it from the hub
    CHECK(asked.last_analysis.at("graph").value("flow_dir", "") == (shared ? (hub / "flows").generic_string() : ""));
  }
  std::filesystem::current_path(back.was);
  std::filesystem::remove_all(base);
}

#ifndef _WIN32
// A shared hub's people use the hub's files and nothing else of the host's computer: a file setting, a station
// object's file and the flow's own folder must lead into the hub, links followed. The desktop takes any file.
TEST_CASE("a shared scratchpad opens nothing outside its hub") {
  const auto base = std::filesystem::temp_directory_path() /
                    ("pb-page-inside-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::create_directories(base / "hub" / "flows");
  std::filesystem::create_directories(base / "theirs");
  const auto hub = std::filesystem::canonical(base / "hub"), theirs = std::filesystem::canonical(base / "theirs");
  std::ofstream(hub / "data.csv") << "1";
  std::ofstream(theirs / "data.csv") << "1";
  std::filesystem::create_symlink(hub / "data.csv", hub / "same.csv");
  std::filesystem::create_symlink(theirs / "data.csv", hub / "out.csv");
  std::filesystem::create_symlink(theirs / "later.csv", hub / "later.csv");  // to a file a write would make
  std::filesystem::create_directory_symlink(theirs, hub / "elsewhere");
  struct Back {
    std::filesystem::path was = std::filesystem::current_path();
    ~Back() {
      std::filesystem::current_path(was);
      unsetenv("PAPERBOAT_STATION_TOKEN");
    }
  } const back;
  std::filesystem::current_path(hub);

  std::string opened;  // the file the last block or object was made with
  tk::Registry registry = tk::builtins();
  auto reader = tk::define_block<Nothing>(
      "rig", {.type = "reader", .label = "Reader", .params = {{.id = "path", .type = "file"}}});
  reader.make = [&](const tk::Values&, const tk::Config& config) {
    opened = config.at("path");
    return std::make_unique<Nothing>();
  };
  registry.add(std::move(reader));
  auto object = tk::define_object<Thing>(
      "rig",
      {.type = "thing", .label = "Thing", .role = "body", .props = {{.id = "file", .type = "file"}}, .links = {}});
  object.make = [&](const tk::Values& props) {
    opened = std::get<std::string>(props.at("file"));
    return std::make_unique<Thing>();
  };
  registry.add(std::move(object));
  const tk::Catalog catalog = tk::load_descriptor("domain = \"rig\"\nimport = [\"rig\"]\n", registry);
  const core::Station station{.engine = "scratchpad",
                              .catalog = &catalog,
                              .run = {.dt = 0.1, .duration = 0.1, .real_time = false},
                              .opened_folder = true};
  for (const bool shared : {true, false}) {
    INFO((shared ? "shared" : "desktop"));
    if (shared) setenv("PAPERBOAT_STATION_TOKEN", "test-token", 1);
    else unsetenv("PAPERBOAT_STATION_TOKEN");
    std::mutex mutex;
    std::condition_variable got;
    std::vector<std::string> ended;
    core::Session session(station, [&](const std::string& text) {
      std::vector<json> messages;
      receive(messages, text);
      std::lock_guard lock(mutex);
      for (const auto& m : messages)
        if (m.value("type", "") == "run.finished") ended.push_back(m.value("status", ""));
      got.notify_all();
    });
    const auto run = [&](const json& msg) {
      std::size_t had = 0;
      {
        std::lock_guard lock(mutex);
        had = ended.size();
      }
      opened.clear();
      session.on_message(msg.dump());
      std::unique_lock lock(mutex);
      return got.wait_for(lock, std::chrono::seconds(20), [&] { return ended.size() > had; }) ? ended.back() : "";
    };
    const auto reads = [&](const std::string& path, const std::string& flow_file = "") {
      const json block = {{"id", "r"}, {"type", "reader"}, {"params", {{"path", path}}}};
      return run({{"type", "graph.run"},
                  {"flow_file", flow_file},
                  {"graph", {{"nodes", {block}}, {"edges", json::array()}}},
                  {"station", {{"objects", json::array()}}}});
    };
    const std::string refused = shared ? "failed" : "done";

    for (const std::string& path :
         {std::string("data.csv"), std::string("same.csv"), std::string("new.csv"), (hub / "data.csv").string()}) {
      INFO(path);
      CHECK(reads(path) == "done");
      CHECK_FALSE(opened.empty());
    }
    CHECK(reads("data.csv", "flows/a.psf") == "done");
    for (const std::string& path :
         {std::string("../theirs/data.csv"), (theirs / "data.csv").string(), std::string("out.csv"),
          std::string("later.csv"), std::string("elsewhere/data.csv")}) {
      INFO(path);
      CHECK(reads(path) == refused);
      CHECK(opened.empty() == shared);
    }
    CHECK(reads("data.csv", "../theirs/a.psf") == refused);
    CHECK(reads("data.csv", (theirs / "a.psf").string()) == refused);
    // the same through a variable, and through a station object
    CHECK(run({{"type", "graph.run"},
               {"variables", {{{"name", "data"}, {"type", "file"}, {"value", (theirs / "data.csv").string()}}}},
               {"graph",
                {{"nodes", {{{"id", "r"}, {"type", "reader"}, {"params", {{"path", {{"var", "data"}}}}}}}},
                 {"edges", json::array()}}}}) == refused);
    CHECK(opened.empty() == shared);
    const json part = {{"id", "part"}, {"type", "thing"}, {"props", {{"file", (theirs / "data.csv").string()}}}};
    CHECK(run({{"type", "graph.run"},
               {"variables", json::array()},
               {"graph", {{"nodes", json::array()}, {"edges", json::array()}}},
               {"station", {{"objects", {part}}}}}) == refused);
    CHECK(opened.empty() == shared);
  }
  std::filesystem::current_path(back.was);
  std::filesystem::remove_all(base);
}

TEST_CASE("a block that writes a file asks its station where it may") {
  const auto base = std::filesystem::temp_directory_path() /
                    ("pb-page-writes-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  std::filesystem::create_directories(base / "hub" / "packages" / "rig");
  std::filesystem::create_directories(base / "hub" / "made");
  std::filesystem::create_directories(base / "hub" / ".kept");
  std::filesystem::create_directories(base / "hub" / ".paperboat");
  std::filesystem::create_directories(base / "theirs");
  std::ofstream(base / "hub" / ".paperboat" / "hub.toml") << "schema = 3\nid = \"lab\"\nname = \"Lab\"\n";
  const auto hub = std::filesystem::canonical(base / "hub"), theirs = std::filesystem::canonical(base / "theirs");
  std::ofstream(theirs / "data.txt") << "old";
  std::filesystem::create_directory_symlink(hub / "made", hub / "alias");
  std::filesystem::create_directory_symlink(hub / "packages" / "rig", hub / "linked");
  std::filesystem::create_symlink(theirs / "data.txt", hub / "out.txt");
  std::filesystem::create_symlink(theirs / "later.txt", hub / "later.txt");  // to a file a write would make
  struct Back {
    std::filesystem::path was = std::filesystem::current_path();
    ~Back() {
      std::filesystem::current_path(was);
      unsetenv("PAPERBOAT_STATION_TOKEN");
    }
  } const back;
  std::filesystem::current_path(hub);

  tk::Registry registry = tk::builtins();
  registry.add(tk::define_block<Writer>(
      "rig", {.type = "writer", .label = "Writer", .params = {{.id = "path", .type = "file"}}}));
  const tk::Catalog catalog = tk::load_descriptor("domain = \"rig\"\nimport = [\"rig\"]\n", registry);
  const core::Station station{.engine = "scratchpad",
                              .catalog = &catalog,
                              .run = {.dt = 0.1, .duration = 0.1, .real_time = false},
                              .opened_folder = true};
  const auto read = [](const std::filesystem::path& file) {
    std::string text;
    std::ifstream(file) >> text;
    return text;
  };
  for (const bool shared : {true, false}) {
    INFO((shared ? "shared" : "desktop"));
    if (shared) setenv("PAPERBOAT_STATION_TOKEN", "test-token", 1);
    else unsetenv("PAPERBOAT_STATION_TOKEN");
    std::mutex mutex;
    std::condition_variable got;
    std::vector<std::string> ended, errors;
    core::Session session(station, [&](const std::string& text) {
      std::vector<json> messages;
      receive(messages, text);
      std::lock_guard lock(mutex);
      for (const auto& m : messages) {
        if (m.value("type", "") == "run.finished") ended.push_back(m.value("status", ""));
        if (m.value("type", "") == "log" && m.value("level", "") == "error") errors.push_back(m.value("text", ""));
      }
      got.notify_all();
    });
    const auto writes = [&](const std::string& path, const std::string& flow_file = "") {
      std::size_t had = 0;
      {
        std::lock_guard lock(mutex);
        had = ended.size();
        errors.clear();
      }
      const json block = {{"id", "w"}, {"type", "writer"}, {"params", {{"path", path}}}};
      session.on_message(json({{"type", "graph.run"},
                               {"flow_file", flow_file},
                               {"graph", {{"nodes", {block}}, {"edges", json::array()}}},
                               {"station", {{"objects", json::array()}}}})
                             .dump());
      std::unique_lock lock(mutex);
      return got.wait_for(lock, std::chrono::seconds(20), [&] { return ended.size() > had; }) ? ended.back() : "";
    };

    // anyone's to write: a folder of the hub, also by way of a link that stays among them
    CHECK(writes("made/a") == "done");
    CHECK(writes("alias/b") == "done");
    CHECK(writes("a", "made/flow.psf") == "done");
    CHECK(read(hub / "made" / "a.txt") == "new");
    CHECK(read(hub / "made" / "b.txt") == "new");

    // the host's alone, the last two by the extension the block adds to the name
    const std::string refused = shared ? "failed" : "done";
    for (const std::string path : {"packages/rig/a.txt", ".kept/a.txt", "linked/b.txt", "out", "later"}) {
      INFO(path);
      CHECK(writes(path) == refused);
      std::lock_guard lock(mutex);
      CHECK(errors ==
            (shared ? std::vector<std::string>{"w: a shared hub does not save there; choose another folder of the hub"}
                    : std::vector<std::string>{}));
    }
    const std::string written = shared ? "" : "new";
    CHECK(read(hub / "packages" / "rig" / "a.txt") == written);
    CHECK(read(hub / ".kept" / "a.txt") == written);
    CHECK(read(hub / "packages" / "rig" / "b.txt") == written);
    CHECK(read(theirs / "data.txt") == (shared ? "old" : "new"));
    CHECK(read(theirs / "later.txt") == written);
  }
  std::filesystem::current_path(back.was);
  std::filesystem::remove_all(base);
}
#endif

TEST_CASE("a client that reads slowly does not hold up its run, and gets everything in order (#188)") {
  Asked asked;
  std::atomic<int> said{0};
  std::atomic<bool> returned{false};
  Client client;
  core::Session session(std::make_unique<TalkingPage>(asked, 200, 10, said, returned), client.send());
  client.stall(true);
  session.on_message(json({{"type", "graph.run"}, {"graph", {{"nodes", json::array()}}}}).dump());
  const bool ran = soon([&] { return returned.load(); });
  client.stall(false);  // whatever happened, so the session can end
  CHECK(ran);
  REQUIRE(client.finishes());
  std::vector<int> all(200);
  std::iota(all.begin(), all.end(), 0);
  CHECK(client.lines() == all);
  std::lock_guard lock(client.mutex);
  CHECK(client.got.back()["type"] == "run.finished");
}

TEST_CASE("what the server says to every page never waits for one that reads nothing") {
  Asked asked;
  Client client;
  core::Session session(std::make_unique<CannedPage>(asked), client.send());
  client.stall(true);
  auto told = std::async(std::launch::async, [&] {
    session.engine_event({{"event", "engine.starting"}, {"engine", "podman"}});
    for (int n = 1; n <= 500; ++n)
      session.send_message(
          {{"type", "variables.remote"}, {"source", "julix"}, {"variables", json::array({{{"n", n}}})}});
    session.toolkits_changed({{"id", "control"}, {"action", "installed"}});
  });
  const bool on = told.wait_for(std::chrono::seconds(5)) == std::future_status::ready;
  client.stall(false);  // whatever happened, so the session can end
  CHECK(on);
  told.get();
  // it reads again: the news in order, of the shared variables the newest alone (and one that was on its way)
  const auto heard = [&](const char* type) {
    std::lock_guard lock(client.mutex);
    std::vector<json> out;
    for (const json& m : client.got)
      if (m.value("type", "") == type) out.push_back(m);
    return out;
  };
  const auto status = [&] {
    const auto all = heard("toolkits.status");
    return !all.empty() && all.back().contains("changed");
  };
  REQUIRE(soon(status));
  CHECK(heard("engine.event").size() == 1);
  const auto lists = heard("variables.remote");
  REQUIRE(!lists.empty());
  CHECK(lists.size() <= 2);
  CHECK(lists.back()["variables"][0]["n"] == 500);
}

TEST_CASE("a run waits for a client only once 64 MiB are unsent, and stopping it ends the wait (#188)") {
  Asked asked;
  std::atomic<int> said{0};
  std::atomic<bool> returned{false};
  Client client;
  core::Session session(std::make_unique<TalkingPage>(asked, 100, 1024 * 1024, said, returned), client.send());
  client.stall(true);
  session.on_message(json({{"type", "graph.run"}, {"graph", {{"nodes", json::array()}}}}).dump());
  const bool filled = soon([&] { return said.load() >= 63; });
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  const int waiting_at = said.load();
  const bool waited = !returned.load();
  session.on_message(json({{"type", "run.cancel"}}).dump());
  const bool stopped = soon([&] { return returned.load(); });
  client.stall(false);
  CHECK(filled);
  CHECK(waited);
  CHECK(waiting_at < 70);
  CHECK(stopped);
  REQUIRE(client.finishes());
}

namespace {

// A station's own page as Paperboat's station host has a module's: it never rebuilds.
class HostedPage final : public core::Page {
 public:
  explicit HostedPage(const core::Station& station) : page_(core::native_page(station)), info_(page_->info()) {
    info_.rebuilds = false;
  }
  const core::PageInfo& info() const override { return info_; }
  core::PageHello hello() override { return page_->hello(); }
  std::vector<json> show(const json& station, const json& variables, bool report) override {
    return page_->show(station, variables, report);
  }
  json values(const json& variables) override { return page_->values(variables); }
  json analyse(const json& request, const json& station, const json& variables) override {
    return page_->analyse(request, station, variables);
  }
  core::FlowStart flow_start(const json& psf) override { return page_->flow_start(psf); }
  std::string run(const std::string& id, const json& graph, const json& station, const json& variables,
                  const json& settings, const core::Emit& emit, const core::Records& records, const core::LiveRun& live,
                  const std::stop_token& stop) override {
    return page_->run(id, graph, station, variables, settings, emit, records, live, stop);
  }

 private:
  std::unique_ptr<core::Page> page_;
  core::PageInfo info_;
};

// A station's own block that looks at the keys and doesn't say it is interactive.
struct Any final : tk::Block {
  static constexpr bool values_ports = true;
  tk::Values step(const tk::Context& ctx, const tk::Values&) override {
    return {{"y", ctx.keys_down && !ctx.keys_down->empty() ? 1.0 : 0.0}};
  }
};

}  // namespace

TEST_CASE("a key takes the guaranteed mark from a run only when one of its blocks looks at the keys") {
  const ScopedHome home;  // every run's results are read: other tests' runs would clear them
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    r.add(tk::define_block<Any>("rig", {.type = "any_key", .label = "Any key", .outputs = {{"y"}}}));
    return r;
  }();
  static const tk::Catalog catalog =
      tk::load_descriptor("domain = \"rig\"\nimport = [\"base\", \"math\", \"board\", \"rig\"]\n", registry);
  const core::Station station{
      .engine = "test", .catalog = &catalog, .run = {.dt = 0.01, .duration = 0.3, .real_time = true, .speed = 1}};
  std::mutex mutex;
  std::condition_variable got;
  std::vector<json> heard;
  core::Session session(std::make_unique<HostedPage>(station), [&](const std::string& text) {
    std::lock_guard lock(mutex);
    receive(heard, text);
    got.notify_all();
  });
  const auto await = [&](const std::string& type) {
    std::unique_lock lock(mutex);
    json found;
    REQUIRE(got.wait_for(lock, std::chrono::seconds(20), [&] {
      const auto it = std::ranges::find_if(heard, [&](const json& m) { return m.value("type", "") == type; });
      if (it != heard.end()) found = *it;
      return it != heard.end();
    }));
    return found;
  };
  const auto arrow = [&](bool down) {
    session.on_message(json{{"type", "input"}, {"key", "ArrowUp"}, {"down", down}}.dump());
  };
  // a run of `source` on a Display, with an arrow key held as it goes when `pressed`: whether it is guaranteed
  const auto guaranteed = [&](const json& source, bool pressed) {
    {
      std::lock_guard lock(mutex);
      heard.clear();
    }
    const json graph = {
        {"nodes", {source, {{"id", "see"}, {"type", "display"}}}},
        {"edges", {{{"from", {source["id"], source["id"] == "w" ? "pressed" : "y"}}, {"to", {"see", "in"}}}}}};
    session.on_message(json{{"type", "graph.run"}, {"graph", graph}}.dump());
    await("signal");
    if (pressed) arrow(true);
    const json finished = await("run.finished");
    CHECK(finished.at("status") == "done");
    return finished.at("results").at("guaranteed").get<bool>();
  };
  const json one = {{"id", "one"}, {"type", "constant"}, {"params", {{"value", 1}}}};
  const json w = {{"id", "w"}, {"type", "key"}, {"params", {{"key", "KeyW"}}}};
  CHECK(guaranteed(one, false));
  CHECK(guaranteed(w, false));
  CHECK(guaranteed(one, true));  // nothing there hears a key
  CHECK_FALSE(guaranteed(w, false));  // the arrow is still down: the Key could have heard it
  arrow(false);
  CHECK_FALSE(guaranteed(w, true));
  arrow(false);
  CHECK(guaranteed({{"id", "any"}, {"type", "any_key"}}, false));
  CHECK_FALSE(guaranteed({{"id", "any"}, {"type", "any_key"}}, true));
}
