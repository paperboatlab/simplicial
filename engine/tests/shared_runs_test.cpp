// Runs that others watch (shared_runs.hpp): two connections that show a flow see one run of it, anyone there may
// stop it and only its starter's person may change it, it outlives a lost connection for a while, and what another
// flow holds never reaches it. Sessions as the server makes them, without its sockets.

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "paperboat/core/run_log.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "received.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
namespace fs = std::filesystem;
using json = nlohmann::json;
using namespace std::chrono_literals;

namespace {

// A Variable block on a Display: what the run holds of `k` is what it shows.
const tk::Catalog& catalog() {
  static const tk::Catalog c = tk::load_descriptor(R"(domain = "shared"
import = ["base", "math", "board"]
[[variables]]
name = "k"
value = 1
max = 100
tunable = true
[graph]
nodes = [{ id = "live", type = "variable", params = { name = "k" } }, { id = "see", type = "display" }]
edges = [{ from = ["live", "y"], to = ["see", "in"] }]
)");
  return c;
}

const core::Station& station() {
  static const core::Station s{.engine = "test",
                               .catalog = &catalog(),
                               .run = {.dt = 0.01, .duration = 30, .emit_every = 1, .real_time = true, .speed = 1}};
  return s;
}

json variables(double k) {
  return json::array({{{"name", "k"}, {"type", "number"}, {"value", k}, {"max", 100}, {"tunable", true}}});
}

// One connection of the station's: what it heard, and what it says.
class Connection {
 public:
  Connection(core::SharedRuns& runs, std::string id, core::Person person) : runs_(runs), id_(std::move(id)) {
    session_ = std::shared_ptr<core::Session>(
        new core::Session(station(),
                          [this](const std::string& text) {
                            while (stalled_) std::this_thread::sleep_for(1ms);  // a socket that takes nothing for now
                            std::lock_guard lock(mutex_);
                            receive(got_, text);
                          },
                          {}, {}, {.runs = &runs_, .connection = id_, .person = std::move(person)}),
        [this](core::Session* gone) {  // as the server does: never on the thread that let go of it
          std::lock_guard lock(mutex_);
          ending_.emplace_back([gone] { delete gone; });
        });
  }
  ~Connection() {
    stalled_ = false;
    session_.reset();
    ending_.clear();  // joins
  }

  void stall(bool stalled) { stalled_ = stalled; }
  void say(const json& message) { session_->on_message(message.dump()); }
  void show(const std::string& flow) { say({{"type", "flow.watch"}, {"flow", flow}}); }
  // the flow it shows, saved under another name
  void save_as(const std::string& flow) { say({{"type", "flow.watch"}, {"flow", flow}, {"renamed", true}}); }
  void run(const std::string& flow, const json& graph = json::parse(catalog().graph)) {
    say({{"type", "graph.run"}, {"graph", graph}, {"flow_file", flow}});
  }
  // The socket closes, as the server takes it.
  void close() {
    session_->close();
    runs_.keep(id_, std::move(session_));
  }

  std::vector<json> heard(const std::string& type) const {
    std::lock_guard lock(mutex_);
    std::vector<json> out;
    for (const auto& m : got_)
      if (m.value("type", "") == type) out.push_back(m);
    return out;
  }
  std::size_t count() const {
    std::lock_guard lock(mutex_);
    return got_.size();
  }
  json at(std::size_t i) const {
    std::lock_guard lock(mutex_);
    return got_.at(i);
  }
  // The first message of `type` that `fits`, within 10 s.
  std::optional<json> wait(
      const std::string& type, const std::function<bool(const json&)>& fits = [](const json&) { return true; }) const {
    const auto until = std::chrono::steady_clock::now() + 10s;
    while (std::chrono::steady_clock::now() < until) {
      for (const auto& m : heard(type))
        if (fits(m)) return m;
      std::this_thread::sleep_for(5ms);
    }
    return std::nullopt;
  }
  // The last value the run showed on the Display, after some more of it.
  double shows() const {
    const auto before = heard("signal").size();
    const auto until = std::chrono::steady_clock::now() + 10s;
    while (heard("signal").size() < before + 30 && std::chrono::steady_clock::now() < until)
      std::this_thread::sleep_for(5ms);
    const auto signals = heard("signal");
    return signals.empty() ? -1 : signals.back().at("v").get<double>();
  }

 private:
  core::SharedRuns& runs_;
  std::string id_;
  std::atomic<bool> stalled_ = false;
  mutable std::mutex mutex_;
  std::vector<json> got_;
  std::vector<std::jthread> ending_;
  std::shared_ptr<core::Session> session_;
};

const core::Person ada{.key = "ada", .name = "Ada", .color = 1};
const core::Person bo{.key = "bo", .name = "Bo", .color = 2};

}  // namespace

TEST_CASE("a run keeps its results while it goes or a window shows it, whatever another station runs") {
  const fs::path home = fs::temp_directory_path() / "pb-shared-runs-results";
  fs::remove_all(home);
  const char* before = std::getenv("PAPERBOAT_HOME");
  const std::string was = before ? before : "";
  setenv("PAPERBOAT_HOME", home.c_str(), 1);
  const auto three_short = [] {
    core::SharedRuns there;
    Connection c(there, "c", bo);
    c.show("short.psf");
    for (std::size_t i = 1; i <= 3; ++i) {
      c.say({{"type", "graph.run"},
             {"graph", json::parse(catalog().graph)},
             {"flow_file", "short.psf"},
             {"settings", {{"duration", 0.02}}}});
      REQUIRE(c.wait("run.finished", [&](const json&) { return c.heard("run.finished").size() == i; }));
    }
  };
  fs::path folder;
  const auto kept = [&] { return fs::is_directory(folder); };
  auto here = std::make_unique<core::SharedRuns>();
  auto a = std::make_unique<Connection>(*here, "a", ada), b = std::make_unique<Connection>(*here, "b", bo);
  a->show("long.psf");
  b->show("long.psf");
  a->run("long.psf");
  REQUIRE(b->wait("signal"));
  three_short();  // while it goes
  a->say({{"type", "run.cancel"}});
  const auto finished = b->wait("run.finished");
  REQUIRE(finished);
  REQUIRE(finished->contains("results"));
  const std::string name = finished->at("results").at("run");
  folder = home / "cache" / "pbr" / "spool" / "simplicial" / name;
  CHECK(kept());
  a.reset();  // the window that started it has closed, the other one shows it
  three_short();
  CHECK(kept());

  // the station restarts, and the window tells the new one what it shows
  core::SharedRuns again;
  auto back = std::make_unique<Connection>(again, "b", bo);
  back->say({{"type", "flow.watch"}, {"flow", "long.psf"}, {"results", name}});
  b.reset();
  here.reset();
  three_short();
  CHECK(kept());
  back->show("short.psf");  // it shows another
  three_short();
  CHECK_FALSE(kept());

  back.reset();
  if (before) setenv("PAPERBOAT_HOME", was.c_str(), 1);
  else unsetenv("PAPERBOAT_HOME");
  fs::remove_all(home);
}

TEST_CASE("everyone who shows a flow sees the one run of it") {
  core::SharedRuns runs;
  Connection a(runs, "a", ada), b(runs, "b", bo), elsewhere(runs, "c", bo);
  CHECK(a.wait("hello")->at("person") != b.wait("hello")->at("person"));
  a.show("swing.psf");
  b.show("swing.psf");
  elsewhere.show("balance.psf");
  a.run("swing.psf");

  const auto started = b.wait("run.started");
  REQUIRE(started);
  const std::string run = started->at("run");
  CHECK(started->at("flow") == "swing.psf");
  CHECK(started->at("duration") == station().run.duration);
  CHECK(started->at("by") == json{{"person", a.wait("hello")->at("person")}, {"name", "Ada"}, {"color", 1}});
  REQUIRE(b.wait("signal"));
  CHECK(b.wait("signal")->at("run") == run);
  CHECK(a.wait("signal")->at("run") == run);  // its starter hears which run too
  CHECK(b.wait("scene", [&](const json& m) { return m.value("run", "") == run; }));  // after the one on connecting

  b.run("swing.psf");  // the flow has its run: nothing starts
  // one who comes late hears whose run it is before any of it
  Connection late(runs, "d", bo);
  const auto from = late.count();
  late.show("swing.psf");
  REQUIRE(late.wait("signal"));
  CHECK(late.at(from).at("type") == "run.started");
  CHECK(late.at(from).at("run") == run);
  CHECK(b.heard("run.started").size() == 1);
  CHECK(b.heard("run.queued").empty());

  CHECK(elsewhere.heard("run.started").empty());
  CHECK(elsewhere.heard("signal").empty());
}

TEST_CASE("anyone who shows a flow may stop its run, only its starter's person may change it") {
  core::SharedRuns runs;
  Connection a(runs, "a", ada), other_window(runs, "a2", ada), b(runs, "b", bo), elsewhere(runs, "c", bo);
  a.show("swing.psf");
  b.show("swing.psf");
  elsewhere.show("balance.psf");
  a.run("swing.psf");
  const std::string run = b.wait("run.started").value().at("run");
  REQUIRE(b.wait("signal"));

  b.say({{"type", "run.speed"}, {"run", run}, {"speed", 4}});  // not Bo's to change
  other_window.say({{"type", "run.speed"}, {"run", run}, {"speed", 2}});  // Ada's, from anywhere
  REQUIRE(b.wait("run.speed"));
  CHECK(a.wait("run.speed")->at("speed") == 2.0);
  CHECK(b.heard("run.speed").size() == 1);

  elsewhere.say({{"type", "run.cancel"}, {"run", run}});  // doesn't show the flow
  CHECK(b.shows() == 1.0);
  CHECK(b.heard("run.finished").empty());
  b.say({{"type", "run.cancel"}, {"run", run}});
  for (const Connection* c : {&a, &b}) {
    const auto finished = c->wait("run.finished");
    REQUIRE(finished);
    CHECK(finished->at("status") == "cancelled");
    CHECK(finished->at("stopped_by").at("name") == "Bo");
  }

  // the flow is free again, and Bo's run is Bo's
  b.run("swing.psf");
  const auto again = a.wait("run.started", [&](const json& m) { return m.at("run") != run; });
  REQUIRE(again);
  CHECK(again->at("by").at("name") == "Bo");
}

TEST_CASE("a run's keys come from any window of its starter's, and one held there is let go as the run ends") {
  core::SharedRuns runs;
  Connection a(runs, "a", ada), other_window(runs, "a2", ada), b(runs, "b", bo);
  for (Connection* c : {&a, &other_window, &b}) c->show("drive.psf");
  // the W key on a Display
  const json drive = {
      {"nodes",
       {{{"id", "key"}, {"type", "key"}, {"params", {{"key", "KeyW"}}}}, {{"id", "see"}, {"type", "display"}}}},
      {"edges", {{{"from", {"key", "pressed"}}, {"to", {"see", "in"}}}}}};
  const auto w = [](const std::string& run, bool down) {
    return json{{"type", "input"}, {"run", run}, {"key", "KeyW"}, {"down", down}};
  };
  a.run("drive.psf", drive);
  const std::string run = b.wait("run.started").value().at("run");
  REQUIRE(b.wait("signal"));

  b.say(w(run, true));  // not Bo's to press
  CHECK(b.shows() == 0.0);

  other_window.say(w(run, true));
  CHECK(b.shows() == 1.0);
  other_window.say(w(run, false));
  CHECK(b.shows() == 0.0);
  other_window.say(w(run, true));
  CHECK(b.shows() == 1.0);
  a.say({{"type", "run.cancel"}, {"run", run}});
  REQUIRE(b.wait("run.finished"));
  a.run("drive.psf", drive);
  REQUIRE(b.wait("run.started", [&](const json& m) { return m.at("run") != run; }));
  CHECK(b.shows() == 0.0);
}

TEST_CASE("a Slider's number comes from any window of its starter's, and every run starts where the block says") {
  core::SharedRuns runs;
  Connection a(runs, "a", ada), other_window(runs, "a2", ada), b(runs, "b", bo);
  for (Connection* c : {&a, &other_window, &b}) c->show("drive.psf");
  const json drive = {{"nodes",
                       {{{"id", "gas"}, {"type", "slider"}, {"params", {{"step", "0.5"}, {"initial", 2}}}},
                        {{"id", "see"}, {"type", "display"}}}},
                      {"edges", {{{"from", {"gas", "y"}}, {"to", {"see", "in"}}}}}};
  const auto gas = [](const std::string& run, double value) {
    return json{{"type", "input"}, {"run", run}, {"key", "gas"}, {"value", value}};
  };
  a.run("drive.psf", drive);
  const std::string run = b.wait("run.started").value().at("run");
  REQUIRE(b.wait("signal"));
  CHECK(b.shows() == 2.0);

  b.say(gas(run, 8));  // not Bo's to move
  CHECK(b.shows() == 2.0);

  a.say(gas(run, 7.6));  // its own window's: onto a step
  CHECK(b.shows() == 7.5);
  other_window.say(gas(run, 40));  // and into the range
  CHECK(b.shows() == 10.0);
  a.say({{"type", "run.cancel"}, {"run", run}});
  REQUIRE(b.wait("run.finished"));
  a.run("drive.psf", drive);
  REQUIRE(b.wait("run.started", [&](const json& m) { return m.at("run") != run; }));
  CHECK(b.shows() == 2.0);
}

TEST_CASE("a run goes on for a while after its starter's connection, and while its person shows the flow") {
  core::SharedRuns runs(2s);
  Connection a(runs, "a", ada), b(runs, "b", bo);
  a.show("swing.psf");
  b.show("swing.psf");
  a.run("swing.psf");
  REQUIRE(b.wait("signal"));

  SECTION("nobody of theirs comes back: it stops") {
    a.close();
    CHECK(b.shows() == 1.0);  // it still goes
    CHECK(b.heard("run.finished").empty());
    const auto finished = b.wait("run.finished");
    REQUIRE(finished);
    CHECK(finished->at("status") == "cancelled");
    CHECK_FALSE(finished->contains("stopped_by"));
  }
  SECTION("a reload holds it") {
    // made first: making one takes a while on a busy machine
    Connection again(runs, "a2", ada), late(runs, "d", bo);
    a.close();
    const auto gone = b.wait("run.starter");  // the others hear it, and in how long it stops
    REQUIRE(gone);
    CHECK(gone->at("stops_in") > 0.0);
    CHECK(gone->at("stops_in") <= 2.0);
    late.show("swing.psf");
    CHECK(late.wait("run.starter", [](const json& m) { return m.contains("stops_in"); }));
    again.show("swing.psf");
    CHECK(again.wait("run.started"));
    CHECK(b.wait("run.starter", [](const json& m) { return !m.contains("stops_in"); }));
    std::this_thread::sleep_for(3s);
    CHECK(b.heard("run.finished").empty());
    again.show("balance.psf");  // left again
    CHECK(b.wait("run.finished"));
  }
}

TEST_CASE("signing out ends a person's run at once") {
  core::SharedRuns runs;  // 30 s of grace: not what ends it here
  Connection a(runs, "a", ada), b(runs, "b", bo);
  a.show("swing.psf");
  b.show("swing.psf");
  a.run("swing.psf");
  REQUIRE(b.wait("signal"));
  a.close();
  runs.revoke("bo");  // another's sign-out is nothing to it
  CHECK(b.shows() == 1.0);
  CHECK(b.heard("run.finished").empty());
  runs.revoke("ada");
  const auto finished = b.wait("run.finished");
  REQUIRE(finished);
  CHECK(finished->at("status") == "cancelled");
}

TEST_CASE("what another flow holds never reaches a run") {
  core::SharedRuns runs;
  Connection a(runs, "a", ada), b(runs, "b", bo);
  a.show("swing.psf");
  b.show("swing.psf");
  a.run("swing.psf");
  REQUIRE(b.wait("signal"));

  a.show("balance.psf");
  a.say({{"type", "variables.set"}, {"variables", variables(10)}});
  CHECK(b.shows() == 1.0);

  // a watcher's own list is theirs: the run keeps its own, and keeps the scene
  const auto scenes = b.heard("scene").size();
  b.say({{"type", "variables.set"}, {"variables", variables(20)}});
  CHECK(b.shows() == 1.0);
  CHECK(b.heard("scene").size() == scenes);

  a.show("swing.psf");  // back on its flow: an edit tunes it again
  a.say({{"type", "variables.set"}, {"variables", variables(5)}});
  CHECK(b.shows() == 5.0);
}

TEST_CASE("a flow saved under another name while it runs keeps its run, and its edits reach it") {
  core::SharedRuns runs;
  Connection a(runs, "a", ada), b(runs, "b", bo);
  a.show("swing.psf");
  b.show("faster.psf");
  a.run("swing.psf");
  REQUIRE(a.wait("signal"));
  a.save_as("faster.psf");
  CHECK(b.wait("run.started"));  // the run of the flow Bo shows, now
  CHECK(b.wait("signal"));
  a.say({{"type", "variables.set"}, {"variables", variables(5)}});
  CHECK(b.shows() == 5.0);
}

TEST_CASE("an unsaved flow's run is its own connection's, and another flow's variables don't reach it either") {
  core::SharedRuns runs;
  Connection a(runs, "a", ada), b(runs, "b", bo);
  a.show("");
  b.show("");
  a.run("");
  REQUIRE(a.wait("signal"));
  CHECK(b.heard("run.started").empty());
  CHECK_FALSE(a.wait("signal")->contains("run"));
  a.show("balance.psf");
  a.say({{"type", "variables.set"}, {"variables", variables(10)}});
  CHECK(a.shows() == 1.0);
}

TEST_CASE("one who comes late gets the run so far, and after its end the flow's last run") {
  core::SharedRuns runs;
  Connection a(runs, "a", ada), b(runs, "b", bo);
  a.show("swing.psf");
  a.run("swing.psf");
  REQUIRE(a.wait("signal", [](const json& m) { return m.at("t") > 0.5; }));
  b.show("swing.psf");
  const auto first = b.wait("signal");
  REQUIRE(first);
  CHECK(first->at("t") < 0.05);  // from its start
  CHECK(b.wait("signal", [](const json& m) { return m.at("t") > 0.7; }));  // and on
  CHECK(b.heard("run.started").size() == 1);
  a.say({{"type", "run.cancel"}});
  REQUIRE(b.wait("run.finished"));
  CHECK_FALSE(b.wait("run.finished")->contains("past"));  // it was there when the run ended

  Connection later(runs, "c", bo);
  later.show("swing.psf");
  REQUIRE(later.wait("run.finished"));
  CHECK(later.wait("run.finished")->value("past", false));  // over before it came
  CHECK(later.wait("run.started")->at("run") == b.wait("run.started")->at("run"));
  CHECK(later.wait("signal")->at("t") < 0.05);
  const auto had = later.count();
  later.show("swing.psf");  // said again: nothing again
  CHECK(later.count() == had);
}

TEST_CASE("a slow one gets no more for a while, then what it missed, and the run never waits for it") {
  core::SharedRuns runs(30s, /*unsent=*/2000);
  Connection a(runs, "a", ada), b(runs, "b", bo);
  a.show("swing.psf");
  b.show("swing.psf");
  b.stall(true);
  a.run("swing.psf");
  CHECK(a.wait("signal", [](const json& m) { return m.at("t") > 1.0; }));
  b.stall(false);
  CHECK(b.wait("signal", [](const json& m) { return m.at("t") > 1.2; }));
  a.say({{"type", "run.cancel"}});
  REQUIRE(b.wait("run.finished"));
  CHECK(b.heard("run.started").size() == 1);  // not from the start again
  std::set<std::pair<std::string, double>> samples;
  for (const auto& m : b.heard("signal"))
    CHECK(samples.emplace(m.value("node", "") + "\n" + m.value("port", ""), m.at("t").get<double>()).second);
  CHECK(b.at(b.count() - 1).at("type") == "run.finished");  // it ends as the run did
}

TEST_CASE("one that fell behind and hears of the end afterwards was there for it") {
  core::SharedRuns runs(30s, /*unsent=*/2000);
  Connection a(runs, "a", ada), b(runs, "b", bo);
  a.show("swing.psf");
  b.show("swing.psf");
  b.stall(true);
  a.run("swing.psf");
  REQUIRE(a.wait("signal", [](const json& m) { return m.at("t") > 1.0; }));
  a.say({{"type", "run.cancel"}});
  REQUIRE(a.wait("run.finished"));
  b.stall(false);
  REQUIRE(b.wait("run.finished"));
  CHECK_FALSE(b.wait("run.finished")->contains("past"));
}

TEST_CASE("what is kept of a run covers the whole of it, more coarsely as it grows") {
  core::RunLog log({.points = 8, .frames = 4, .lines = 3});
  log.add({{"type", "run.queued"}, {"run", "run-1"}});
  log.add({{"type", "run.started"}, {"run", "run-1"}});
  for (int i = 0; i < 100; ++i) {
    log.add({{"type", "signal"}, {"node", "see"}, {"t", i}, {"v", i}});
    const json moved = {{"id", i % 3 == 0 ? "cart" : "pole"}, {i % 2 == 0 ? "x" : "y", i}};
    log.add({{"type", "scene.patch"}, {"t", i}, {"entities", json::array({moved})}});
    log.add({{"type", "log"}, {"text", std::to_string(i)}});
    log.add({{"type", "run.progress"}, {"fraction", i / 100.0}});
  }
  std::map<std::string, std::vector<json>> kept;
  json scene = json::object();
  for (const auto& m : log.messages()) {
    kept[m->at("type")].push_back(*m);
    if (m->at("type") == "scene.patch")
      for (const auto& e : m->at("entities")) scene[e.at("id").get<std::string>()].update(e);
  }
  CHECK(kept["run.queued"].empty());
  CHECK(kept["run.started"].size() == 1);
  REQUIRE(kept["signal"].size() >= 4);
  CHECK(kept["signal"].size() <= 9);
  CHECK(kept["signal"].front().at("t") == 0);
  CHECK(kept["signal"].back().at("t") == 99);  // what it reads now
  CHECK(kept["scene.patch"].size() <= 4);
  CHECK(scene["cart"] == json{{"id", "cart"}, {"x", 96}, {"y", 99}});  // as after every move
  CHECK(scene["pole"] == json{{"id", "pole"}, {"x", 98}, {"y", 97}});
  REQUIRE(kept["log"].size() == 3);
  CHECK(kept["log"].front().at("text") == "97");
  REQUIRE(kept["run.progress"].size() == 1);
  CHECK(kept["run.progress"].front().at("fraction") == 0.99);
  const auto place = log.said();
  CHECK(log.messages(place).empty());
  log.add({{"type", "log"}, {"text", "more"}});
  REQUIRE(log.messages(place).size() == 1);
  CHECK(log.messages(place).front()->at("text") == "more");
}
