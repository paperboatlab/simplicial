// The page's target.* messages on a board that isn't there (fake_board.hpp): write, build, send and follow, upload and
// end, and each refusal.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <paperboat/pbr/results.hpp>

#include "fake_board.hpp"
#include "flow_run.hpp"
#include "motor_rig.hpp"
#include "paperboat/core/page.hpp"
#include "paperboat/core/run.hpp"
#include "paperboat/board_run/board_session.hpp"
#include "paperboat/core/results.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
namespace fs = std::filesystem;
using core::json;
using flow_run::node;
using flow_run::wire;
using namespace std::chrono_literals;

namespace {

const core::Station& station() {
  static const tk::Catalog catalog = tk::load_descriptor(
      "domain = \"f\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"board\"]\n", tk::builtins());
  static const core::Station s{
      .engine = "test", .catalog = &catalog, .run = {.dt = 0.01, .duration = 0.05, .real_time = false}};
  return s;
}

// A constant through a gain to a scope: one signal, and two values (the constant and the gain).
json flow_of(const json& k = 2.0) {
  return {{"nodes",
           {node("one", "constant", {{"value", 1.0}}), node("amp", "gain", {{"k", k}}),
            node("seen", "scope", {{"inputs", 1}})}},
          {"edges", {wire("one.y", "amp.u"), wire("amp.y", "seen.a")}},
          {"flow", "signal"}};
}

// A held Switch, a Slider, a Choice and a key, each into a Scope.
json worked_flow() {
  return {
      {"nodes",
       {node("go", "switch", {{"mode", "momentary"}}), node("speed", "slider", {{"step", "0.5"}, {"initial", 2}}),
        node("gear", "choice", {{"options", "slow, normal, fast"}}), node("brake", "key", {{"key", "space"}}),
        node("seen", "scope", {{"inputs", 4}})}},
      {"edges",
       {wire("go.y", "seen.a"), wire("speed.y", "seen.b"), wire("gear.y", "seen.c"), wire("brake.pressed", "seen.d")}},
      {"flow", "signal"}};
}

// What the state says when no port is there; a Mac may also ask whether the accessory may connect.
#ifdef __APPLE__
const std::string kNoBoard = "No Mk2 is plugged in; check the cable, many only charge, and press Allow if the Mac asks";
#else
const std::string kNoBoard = "No Mk2 is plugged in; check the cable, many only charge";
#endif

struct Rig {
  fake_board::Package package;
  std::shared_ptr<fake_board::Board> board = std::make_shared<fake_board::Board>();
  std::vector<core::FoundBoard> plugged = {{"/dev/ttyACM0", "1209:0001", ""}};  // the target names it
  core::PortError open_as = core::PortError::none;
  std::mutex mutex;
  std::vector<json> said;
  std::vector<std::string> console;
  std::function<void(const std::string&, json)> written;  // called with the settings a run's program is written with
  std::function<void(const json&)> heard;  // called as a message goes to the page, on the thread that says it
  std::atomic<bool> no_right{false};       // the computer stands in the way of the board
  std::string holder;                      // the program that has its port open
  std::atomic<int> counted{0}, ran_out{0};  // jobs counted now, and how often the last one stopped being
  std::atomic<int> sending{0};              // programs being sent now
  std::atomic<std::uint32_t> speed{0};     // the speed its port was last opened at
  std::function<core::OpenedLine()> terminal;  // the line an emulated board is given
  std::unique_ptr<core::BoardSession> session;

  Rig() {
    board->sketch = package.tools / "program.cpp";
    core::BoardHost host;
    host.emit = [this](const json& m) {
      {
        std::lock_guard lock(mutex);
        said.push_back(m);
      }
      if (heard) heard(m);
    };
    host.log = [this](const std::string&, const std::string& text) {
      std::lock_guard lock(mutex);
      console.push_back(text);
    };
    host.targets = [this] { return std::vector<tk::Target>{package.target()}; };
    host.written = [this](const std::string& run, json settings) {
      if (written) written(run, std::move(settings));
    };
    host.boards = [this] { return plugged; };
    host.open = [this](const std::string&, std::uint32_t baud) {
      speed = baud;
      core::OpenedPort opened;
      opened.error = open_as;
      if (open_as == core::PortError::none) opened.port = std::make_unique<fake_board::Port>(board);
      return opened;
    };
    host.line = [this] { return terminal ? terminal() : core::OpenedLine{nullptr, {}, "none here"}; };
    host.counted = [this] {
      ++counted;
      return std::shared_ptr<void>(nullptr, [this](void*) {
        if (--counted == 0) ++ran_out;
      });
    };
    host.sending = [this] {
      ++sending;
      return std::shared_ptr<void>(nullptr, [this](void*) { --sending; });
    };
    host.in_the_way = [this](const core::FoundBoard&) -> std::optional<core::Hindrance> {
      if (no_right) return core::Hindrance{"rights", "Your account may not use the port.", "sudo allow"};
      return std::nullopt;
    };
    host.holder = [this](const std::string&) { return holder; };
    host.tools = package.tools;
    host.remembered = package.root / "boards.json";
    session = std::make_unique<core::BoardSession>(std::move(host));
  }

  core::BoardJob job(core::BoardJob::Kind kind, const json& graph = flow_of()) {
    core::BoardJob job;
    job.kind = kind;
    job.on = "blocks-for-rover/mk2";
    job.graph = graph;
    job.variables = json::array();
    job.settings = station().run;
    job.id = "run-7";
    job.name = "motor speed";
    job.beside = package.flows;
    job.spec = &station();
    return job;
  }

  std::vector<json> all(const std::string& type) {
    std::lock_guard lock(mutex);
    std::vector<json> out;
    for (const json& m : said)
      if (m["type"] == type) out.push_back(m);
    return out;
  }
  // The states said, without their repeats.
  std::vector<std::string> states() {
    std::vector<std::string> out;
    for (const json& m : all("target.state"))
      if (const std::string state = m["state"]; out.empty() || out.back() != state) out.push_back(state);
    return out;
  }
  bool until(const std::function<bool()>& what) {
    for (int i = 0; i < 2000; ++i) {
      if (what()) return true;
      std::this_thread::sleep_for(5ms);
    }
    return false;
  }
  json done() {  // the last state, once nothing is under way
    REQUIRE(until([&] { return !session->busy(); }));
    session->stop();  // the session is free a moment before its thread has said that state
    const std::vector<json> states = all("target.state");
    REQUIRE(!states.empty());
    return states.back();
  }
};

}  // namespace

TEST_CASE("A board's state says what is plugged in, and takes a flow's port only for one of this computer's") {
  Rig rig;
  rig.plugged.push_back({"/dev/ttyACM1", "046d:c52b", ""});  // no target's and no serial chip: something else
  rig.plugged.push_back({"/dev/ttyUSB0", "1a86:7523", "USB serial (CH340)"});
  rig.session->watch("blocks-for-rover/mk2", "");
  REQUIRE(rig.until([&] { return !rig.all("target.state").empty(); }));
  json state = rig.all("target.state").back();
  CHECK(state["state"] == "ready");
  CHECK(state["plugged"] == true);
  CHECK(state["port"] == "/dev/ttyACM0");  // by its numbers, not the chip that could be anything
  CHECK(state["ports"] == json::parse(R"x([{"port":"/dev/ttyACM0","name":"Rover Mk2","board":true},
                                          {"port":"/dev/ttyUSB0","name":"USB serial (CH340)","board":false}])x"));
  rig.session->watch("blocks-for-rover/mk2", "/dev/ttyUSB0");
  CHECK(rig.all("target.state").back()["port"] == "/dev/ttyUSB0");
  rig.session->watch("blocks-for-rover/mk2", "/dev/sda");  // somebody else's text: only compared
  CHECK(rig.all("target.state").back()["plugged"] == false);
  CHECK(rig.board->opens == 0);

  // and again when it changes, not otherwise
  rig.session->watch("blocks-for-rover/mk2", "");
  const std::size_t before = rig.all("target.state").size();
  std::this_thread::sleep_for(1300ms);
  CHECK(rig.all("target.state").size() == before);
  rig.plugged.clear();
  REQUIRE(rig.until([&] { return rig.all("target.state").back()["plugged"] == false; }));
  CHECK(rig.all("target.state").back()["refused"] == json({{"why", "unplugged"}, {"text", kNoBoard}}));
  rig.plugged = {{"/dev/ttyUSB0", "1a86:7523", "USB serial (CH340)"}};  // a copy, which isn't found by itself
  REQUIRE(rig.until([&] {
    const json last = rig.all("target.state").back();
    return last.contains("refused") &&
           last["refused"]["text"].get<std::string>().find("choose its port") != std::string::npos;
  }));
}

TEST_CASE("What stands in the way of a board is said until it is gone, with the command that clears it") {
  Rig rig;
  rig.no_right = true;
  rig.session->watch("blocks-for-rover/mk2", "");
  REQUIRE(rig.until([&] { return !rig.all("target.state").empty(); }));
  const json standing = {{"why", "rights"}, {"text", "Your account may not use the port."}, {"command", "sudo allow"}};
  CHECK(rig.all("target.state").back()["refused"] == standing);
  CHECK(rig.board->opens == 0);  // nothing is opened to find out

  // a job that meets it says the same, command and all
  rig.open_as = core::PortError::no_right;
  rig.session->start(rig.job(core::BoardJob::Kind::run));
  CHECK(rig.done()["refused"] == standing);

  // and once the command has run, a state without it follows by itself
  rig.no_right = false;
  REQUIRE(rig.until([&] { return !rig.all("target.state").back().contains("refused"); }));
}

TEST_CASE("A port in use is met by a job, not watched, and stays said until the next one") {
  Rig rig;
  rig.holder = "serial-monitor";
  rig.session->watch("blocks-for-rover/mk2", "");
  REQUIRE(rig.until([&] { return !rig.all("target.state").empty(); }));
  CHECK_FALSE(rig.all("target.state").back().contains("refused"));
  rig.session->start(rig.job(core::BoardJob::Kind::run));
  const json busy = {{"why", "busy"}, {"text", "serial-monitor holds /dev/ttyACM0: close it there"}};
  CHECK(rig.done()["refused"] == busy);
  CHECK(rig.board->opens == 0);  // nothing is sent into another program's line
  // what the watch says meanwhile carries it
  rig.plugged.push_back({"/dev/ttyUSB0", "1a86:7523", "USB serial (CH340)"});
  rig.session->watch("blocks-for-rover/mk2", "");
  CHECK(rig.all("target.state").back()["refused"] == busy);
  // the next job clears it with its first state
  rig.holder.clear();
  const std::size_t before = rig.all("target.state").size();
  rig.session->start(rig.job(core::BoardJob::Kind::upload));
  CHECK_FALSE(rig.done().contains("refused"));
  for (std::size_t i = before; i < rig.all("target.state").size(); ++i)
    CHECK_FALSE(rig.all("target.state")[i].contains("refused"));
}

TEST_CASE("A board's port is opened at the speed its file says, else at the line's own") {
  Rig rig;
  rig.session->start(rig.job(core::BoardJob::Kind::upload));
  rig.done();
  CHECK(rig.speed == sbp::BAUD);
  Rig other;
  other.package.more = "baud = 115200\n";
  other.session->start(other.job(core::BoardJob::Kind::run));
  REQUIRE(other.until([&] { return other.speed == 115200; }));
  other.session->stop();
  other.done();
}

TEST_CASE("A run writes, builds, sends and follows the board, and what it shows comes as any run's") {
  Rig rig;
  rig.session->watch("blocks-for-rover/mk2", "");
  core::BoardJob job = rig.job(core::BoardJob::Kind::run);
  job.settings.keep = true;
  job.settings.solver = "rk45";  // gives way to a solver with fixed steps
  rig.session->start(job);
  const json last = rig.done();
  CHECK(last["state"] == "ready");
  CHECK_FALSE(last.contains("refused"));
  CHECK(last["size"] == json({{"flash", 1020}, {"ram", 320}}));
  CHECK(rig.states() == std::vector<std::string>{"ready", "writing", "building", "sending", "running", "ready"});
  const std::vector<json> states = rig.all("target.state");
  const auto running = std::ranges::find_if(states, [](const json& m) { return m["state"] == "running"; });
  REQUIRE(running != states.end());
  CHECK((*running)["live"] == json::parse(R"([{"node":"one","setting":"value"},{"node":"amp","setting":"k"}])"));

  const std::vector<json> started = rig.all("run.started"), finished = rig.all("run.finished");
  REQUIRE(started.size() == 1);
  CHECK(started[0]["run"] == "run-7");
  CHECK(started[0]["duration"] == 0.05);
  REQUIRE(finished.size() == 1);
  CHECK(finished[0]["status"] == "done");
  const std::vector<json> signals = rig.all("signal");
  REQUIRE(!signals.empty());
  CHECK(signals.front()["node"] == "seen");
  CHECK(signals.front()["t"] == 0.0);
  CHECK(signals.front()["v"] == 0.5);
  CHECK(signals.front()["port"] == "a");
  for (const json& s : signals) CHECK(s["t"].get<double>() <= 0.055);  // none beyond the run's duration
  // how far it is, as a run on this computer says it: the page's clock is the run's length times this
  const std::vector<json> progress = rig.all("run.progress");
  REQUIRE(!progress.empty());
  double far = 0;
  for (const json& p : progress) {
    CHECK(p["run"] == "run-7");
    CHECK(p["fraction"].get<double>() >= far);
    far = p["fraction"].get<double>();
  }
  CHECK(far == 1.0);
  CHECK(rig.board->stops >= 1);  // the outputs go off
  CHECK(rig.console.empty());
  CHECK(fs::exists(rig.package.flows / "motor_speed" / "motor_speed.ino"));
  CHECK(rig.package.calls().back().starts_with("rover-send -P /dev/ttyACM0 "));
}

TEST_CASE("A run on the board keeps its results, which name the board and hold only what it sent") {
  Rig rig;
  std::vector<json> page;
  std::vector<std::string> warned;
  core::MessageResults results([&](const json& m) { page.push_back(m); },
                               [&](const std::string& why) { warned.push_back(why); });
  rig.heard = [&](const json& m) { results.says(m); };
  rig.written = [&](const std::string& run, json settings) { results.written(run, std::move(settings)); };
  rig.board->lost = {2};
  core::BoardJob job = rig.job(core::BoardJob::Kind::run);
  job.settings.solver = "rk45";  // the program steps with a solver of fixed steps, and the file says that one
  results.next({.run = job.id,
                .engine = "test",
                .graph = job.graph,
                .settings = core::settings_json(job.settings),
                .spool = rig.package.root / "kept"});
  rig.session->start(job);
  rig.done();

  std::vector<double> sent;
  json finished;
  for (const json& m : page) {
    if (m["type"] == "signal") sent.push_back(m["t"]);
    if (m["type"] == "run.finished") finished = m;
  }
  REQUIRE(finished.contains("results"));
  CHECK(finished["results"]["guaranteed"] == false);
  CHECK(finished["results"]["signals"] == 1);
  CHECK(warned.empty());

  const auto kept =
      paperboat::pbr::Results::open(rig.package.root / "kept" / finished["results"]["run"].get<std::string>());
  const auto& solver = kept.manifest().at("results").at("solver");
  CHECK(solver.string_or("on") == job.on);
  CHECK(solver.string_or("name") == "rk4");
  CHECK(solver.at("speed").as_int() == 1);
  CHECK_FALSE(solver.contains("refine"));
  CHECK_FALSE(solver.contains("output_step"));
  REQUIRE(kept.tables.size() == 1);
  const auto columns = kept.columns(kept.tables.front()->string_or("id"));
  REQUIRE(columns.size() == 2);
  std::vector<double> times;
  for (const auto& t : columns.front().values) times.push_back(std::get<double>(t));
  CHECK(times == sent);
  // the step whose signals the board left out is no row: nothing stands in for it
  REQUIRE(times.size() > 3);
  CHECK(times[1] == 0.01);
  CHECK(times[2] == 3 * 0.01);
}

TEST_CASE("A number changes while the board runs, from its block or from the flow's variables") {
  Rig rig;
  const json variables = json::parse(R"([{"name":"g","type":"number","value":3,"tunable":true}])");
  core::BoardJob job = rig.job(core::BoardJob::Kind::run, flow_of({{"var", "g"}}));
  job.variables = variables;
  job.settings.duration = 0;  // until it is stopped
  rig.session->start(job);
  REQUIRE(rig.until([&] { return !rig.all("signal").empty(); }));

  CHECK(rig.session->set("one", "value", 4.0));
  CHECK_FALSE(rig.session->set("seen", "inputs", 2.0));  // not a value of the program
  json next = variables;
  next[0]["value"] = 5;
  rig.session->variables(next);
  REQUIRE(rig.until([&] {
    std::lock_guard lock(rig.board->mutex);
    return rig.board->sets.size() >= 2;
  }));
  {
    std::lock_guard lock(rig.board->mutex);
    CHECK(rig.board->sets[0] == std::pair{0, 4.0f});
    CHECK(rig.board->sets[1] == std::pair{1, 5.0f});  // the gain, and the constant left as target.set made it
  }
  CHECK(rig.session->run() == "run-7");
  REQUIRE(rig.session->cancel());
  const json last = rig.done();
  CHECK_FALSE(last.contains("refused"));
  CHECK(rig.all("run.finished").back()["status"] == "cancelled");
  CHECK_FALSE(rig.session->set("one", "value", 1.0));
}

TEST_CASE("A variable changed while the program is built reaches the board as the run starts") {
  Rig rig;
  const json variables = json::parse(R"([{"name":"g","type":"number","value":3,"tunable":true}])");
  core::BoardJob job = rig.job(core::BoardJob::Kind::run, flow_of({{"var", "g"}}));
  job.variables = variables;
  job.settings.duration = 0;
  rig.heard = [&](const json& m) {
    if (m["type"] != "target.state" || m["state"] != "building") return;
    json next = variables;
    next[0]["value"] = 5;
    rig.session->variables(next);
  };
  rig.session->start(job);
  REQUIRE(rig.until([&] {
    std::lock_guard lock(rig.board->mutex);
    return !rig.board->sets.empty();
  }));
  {
    std::lock_guard lock(rig.board->mutex);
    CHECK(rig.board->sets == std::vector<std::pair<int, float>>{{1, 5.0f}});
  }
  rig.session->stop();
  CHECK(rig.console.empty());
}

TEST_CASE("The Board's controls and a flow's keys work it while it runs on a board") {
  Rig rig;
  core::BoardJob job = rig.job(core::BoardJob::Kind::run, worked_flow());
  job.settings.duration = 0;  // until it is stopped
  rig.heard = [&](const json& m) {  // done while the program is built: taken as the run starts
    if (m["type"] == "target.state" && m["state"] == "building") rig.session->control("speed", 7.3);
  };
  rig.session->start(job);
  // what the board was given of the value that is this block's, in the order it got it
  const auto given = [&](const std::string& node) {
    const std::string sketch = rig.board->program_text();
    const auto from = sketch.find("VALUES[] = {");
    REQUIRE(from != std::string::npos);
    const std::string list = sketch.substr(from + 12, sketch.find('}', from) - from - 12);
    const auto at = list.find("&" + node);
    REQUIRE(at != std::string::npos);
    const auto index = static_cast<int>(std::count(list.begin(), list.begin() + static_cast<std::ptrdiff_t>(at), ','));
    std::vector<float> out;
    std::lock_guard lock(rig.board->mutex);
    for (const auto& [i, v] : rig.board->sets)
      if (i == index) out.push_back(v);
    return out;
  };
  // and what the page was told it has, with each of the board's signals: each value once, as it changed
  const auto shown = [&](const std::string& node) {
    std::vector<double> out;
    for (const json& m : rig.all("signal"))
      if (m["node"] == node && (out.empty() || out.back() != m["v"].get<double>())) out.push_back(m["v"]);
    return out;
  };
  const auto sets = [&] {
    std::lock_guard lock(rig.board->mutex);
    return rig.board->sets.size();
  };
  using Values = std::vector<float>;
  REQUIRE(rig.until([&] { return sets() == 1; }));
  CHECK(given("speed") == Values{7.5f});  // held to the slider's step
  CHECK(rig.until([&] { return !shown("speed").empty() && shown("speed").back() == 7.5; }));
  CHECK(shown("gear") == std::vector<double>{0.0});

  // a tap shorter than the line's answer: the board gets both
  rig.session->key("go", true);
  rig.session->key("go", false);
  REQUIRE(rig.until([&] { return given("go").size() == 2; }));
  CHECK(given("go") == Values{1.0f, 0.0f});
  rig.session->key("gear:2", true);
  rig.session->key("gear:2", false);
  REQUIRE(rig.until([&] { return !given("gear").empty(); }));
  CHECK(given("gear") == Values{2.0f});
  rig.session->key("Space", true);
  REQUIRE(rig.until([&] { return !given("brake").empty(); }));
  rig.session->key("Space", false);
  REQUIRE(rig.until([&] { return given("brake").size() == 2; }));
  CHECK(given("brake") == Values{1.0f, 0.0f});
  // moved on and on: the board ends where the slider does, without a line for each place on the way
  for (const double v : {1.0, 3.0, 4.0, 6.0, 8.0, 99.0}) rig.session->control("speed", v);
  REQUIRE(rig.until([&] { return given("speed").back() == 10.0f; }));
  CHECK(given("speed").size() <= 4);  // after the 7.5: the one under way, the first behind it and the newest
  CHECK_FALSE(rig.session->set("speed", "y", 1.0));  // worked on the Board, not one of target.set's
  const std::vector<json> states = rig.all("target.state");
  const auto running = std::ranges::find_if(states, [](const json& m) { return m["state"] == "running"; });
  REQUIRE(running != states.end());
  CHECK((*running)["live"] == json::array());

  REQUIRE(rig.session->cancel());
  CHECK_FALSE(rig.done().contains("refused"));
  const std::size_t all = sets();
  rig.session->control("speed", 1);  // no run: nothing to work
  rig.session->key("go", true);
  CHECK(sets() == all);
  CHECK(rig.console.empty());
}

TEST_CASE("A board's run says what the formulas typed into its Board blocks came to, as a computer's does") {
  Rig rig;
  json graph = worked_flow();
  graph["nodes"][1]["params"]["to"] = {{"expr", "2 * 3"}};
  rig.session->start(rig.job(core::BoardJob::Kind::run, graph));
  CHECK_FALSE(rig.done().contains("refused"));
  const std::vector<json> started = rig.all("run.started");
  REQUIRE(started.size() == 1);
  CHECK(started[0]["formulas"] == json({{"speed", {{"to", 6.0}}}}));
}

TEST_CASE("An upload keeps each control at what was confirmed, and refuses one the flow hasn't") {
  Rig rig;
  core::BoardJob job = rig.job(core::BoardJob::Kind::upload, worked_flow());
  job.confirmed = {{"speed", 7.3}, {"gear", 2}};
  rig.session->start(job);
  CHECK_FALSE(rig.done().contains("refused"));
  CHECK_THAT(rig.board->program_text(), Catch::Matchers::ContainsSubstring("static const float speed = 7.5f;"));
  CHECK_THAT(rig.board->program_text(), Catch::Matchers::ContainsSubstring("static const float gear_y = 2.0f;"));
  job.confirmed = {{"pump", 1}};
  rig.session->start(job);
  CHECK(rig.done()["refused"] == json({{"why", "flow"}, {"text", "the flow has no control called \"pump\""}}));
}

TEST_CASE("Each board job is counted from its start until it is over, and one that takes another's place overlaps it") {
  Rig rig;
  std::vector<int> at_building_and_sending;
  rig.heard = [&](const json& m) {
    if (m["type"] == "target.state" && (m["state"] == "building" || m["state"] == "sending"))
      at_building_and_sending.push_back(rig.counted);
  };
  for (const auto kind : {core::BoardJob::Kind::upload, core::BoardJob::Kind::end}) {
    rig.session->start(rig.job(kind));
    rig.done();
    CHECK(rig.counted == 0);
  }
  CHECK(at_building_and_sending == std::vector<int>{1, 1, 1, 1});
  CHECK(rig.ran_out == 2);

  core::BoardJob forever = rig.job(core::BoardJob::Kind::run);
  forever.settings.duration = 0;
  rig.session->start(forever);
  REQUIRE(rig.until([&] { return !rig.all("signal").empty(); }));
  CHECK(rig.counted == 1);  // while it runs
  rig.session->start(rig.job(core::BoardJob::Kind::upload));
  rig.done();
  CHECK(rig.counted == 0);
  CHECK(rig.ran_out == 3);  // not between the two
}

TEST_CASE("A program being sent is said to be, for as long as the send takes") {
  Rig rig;
  std::vector<std::pair<std::string, int>> seen;
  rig.heard = [&](const json& m) {
    if (m["type"] == "target.state") seen.emplace_back(m["state"].get<std::string>(), rig.sending.load());
  };
  for (const auto kind : {core::BoardJob::Kind::upload, core::BoardJob::Kind::end}) {
    seen.clear();
    rig.session->start(rig.job(kind));
    rig.done();
    CHECK(rig.sending == 0);
    for (const auto& [state, held] : seen) CHECK(held == (state == "sending" ? 1 : 0));
    CHECK(std::ranges::count(seen, std::pair<std::string, int>{"sending", 1}) == 1);
  }
}

TEST_CASE("An upload leaves the board running alone, remembered until it is ended") {
  Rig rig;
  rig.session->start(rig.job(core::BoardJob::Kind::upload));
  json last = rig.done();
  CHECK_FALSE(last.contains("refused"));
  CHECK(last["uploaded"].get<long long>() > 0);
  CHECK(rig.all("run.started").empty());
  CHECK(rig.board->opens == 1);  // opened once, to see that it can be, before the send
  CHECK_THAT(fake_board::text_of(rig.package.tools / "program.cpp"), Catch::Matchers::ContainsSubstring("ALONE"));

  core::BoardJob end = rig.job(core::BoardJob::Kind::end);
  end.spec = nullptr;  // no flow is written for it
  rig.session->start(end);
  last = rig.done();
  CHECK_FALSE(last.contains("refused"));
  CHECK_FALSE(last.contains("uploaded"));
  CHECK_THAT(fake_board::text_of(rig.package.tools / "program.cpp"),
             Catch::Matchers::ContainsSubstring("nothing runs"));
}

TEST_CASE("While a program is being sent, the state says how far, as the sender's bars have it") {
  Rig rig;
  std::ofstream(rig.package.tools / "bars").put('\n');
  rig.session->start(rig.job(core::BoardJob::Kind::upload));
  CHECK_FALSE(rig.done().contains("sent"));
  std::vector<double> sent;
  for (const json& state : rig.all("target.state")) {
    CHECK(state.contains("sent") == (state["state"] == "sending"));
    if (state.contains("sent")) sent.push_back(state["sent"].get<double>());
  }
  REQUIRE(sent.size() > 2);
  CHECK(sent.front() == 0);
  CHECK(std::ranges::is_sorted(sent));
  CHECK(sent.back() == 1);
}

TEST_CASE("A board job that can't be done is refused in one sentence, with why") {
  Rig rig;
  core::BoardJob job = rig.job(core::BoardJob::Kind::run);
  const auto refused = [&] {
    rig.session->start(job);
    const json last = rig.done();
    CHECK(last["state"] == "ready");
    REQUIRE(last.contains("refused"));
    CHECK(rig.all("run.started").empty());
    return last["refused"];
  };
  SECTION("no board") {
    rig.plugged.clear();
    CHECK(refused() == json({{"why", "unplugged"}, {"text", kNoBoard}}));
  }
  SECTION("a flow's port that is none of this computer's") {
    job.port = "/dev/sda";
    CHECK(refused() ==
          json({{"why", "unplugged"}, {"text", "The flow's port isn't one of this computer's serial ports"}}));
  }
  SECTION("a package that isn't here") {
    job.on = "other-boards/mega";
    CHECK(refused() == json({{"why", "package"},
                             {"text", "other-boards/mega isn't on this computer: install the package other-boards"}}));
  }
  SECTION("a block that can't go on a board") {
    job.graph["nodes"].push_back(node("t", "now"));
    const json no = refused();
    CHECK(no["why"] == "block");
    CHECK(no["node"] == "t");
  }
  SECTION("a flow that can't") {
    job.settings.dt = 0.0005;
    CHECK(refused()["why"] == "flow");
  }
  SECTION("a tool that isn't there") {
    fs::remove_all(rig.package.tools / "rover-send");
    CHECK(refused()["why"] == "tools");
  }
  SECTION("too big, and nothing is sent") {
    rig.package.sizes(40000, 0, 0);
    CHECK(refused()["why"] == "size");
    CHECK(rig.board->opens == 0);
  }
  SECTION("a port another program holds") {
    rig.open_as = core::PortError::busy;
    CHECK(refused() == json({{"why", "busy"}, {"text", "Another program holds /dev/ttyACM0: close it there"}}));
  }
  SECTION("a port this account may not use") {
    rig.open_as = core::PortError::no_right;
    CHECK(refused()["why"] == "rights");
  }
  SECTION("a send that fails, its lines for the Console") {
    fake_board::write(rig.package.tools / "unplugged", "");
    CHECK(refused()["why"] == "send");
    CHECK(rig.console.back() == "rover-send: ser_open(): can't open device");
  }
  SECTION("a library of another version of the line") {
    rig.board->line = sbp::VERSION + 1;
    CHECK(
        refused() ==
        json({{"why", "send"},
              {"text", "the library of blocks-for-rover/mk2 speaks another version of the line: update the package"}}));
  }
}

TEST_CASE("What ends a run on the board is said") {
  Rig rig;
  core::BoardJob job = rig.job(core::BoardJob::Kind::run);
  job.settings.duration = 0;
  SECTION("a late step, with Late step set to Stop") {
    job.settings.stop_when_late = true;
    rig.board->stops_by_itself = sbp::LATE;
    rig.session->start(job);
    const json last = rig.done();
    CHECK(last["refused"]["why"] == "stopped");
    CHECK(rig.all("run.finished").back()["status"] == "failed");
  }
  SECTION("the board started again") {
    rig.session->start(job);
    REQUIRE(rig.until([&] { return !rig.all("signal").empty(); }));
    {
      std::lock_guard lock(rig.board->mutex);
      rig.board->restart();
    }
    const json last = rig.done();
    CHECK(last["refused"] == json({{"why", "stopped"},
                                   {"text",
                                    "the Mk2 started again in the middle of the run: does what hangs on it "
                                    "take more current than USB gives?"}}));
    CHECK(rig.all("run.finished").back()["status"] == "failed");
    std::lock_guard lock(rig.board->mutex);
    CHECK(rig.board->goes == 1);  // not told to go again
    CHECK(rig.board->stops == 1);
    CHECK_FALSE(rig.board->running);
  }
  SECTION("the cable out") {
    rig.session->start(job);
    REQUIRE(rig.until([&] { return !rig.all("signal").empty(); }));
    {
      std::lock_guard lock(rig.board->mutex);
      rig.board->gone = true;
    }
    const json last = rig.done();
    CHECK(last["refused"]["why"] == "lost");
    CHECK(rig.all("run.finished").back()["status"] == "failed");
  }
}

namespace {

const core::Station& rig_station() {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    motor_rig::add(r);
    return r;
  }();
  static const tk::Catalog catalog = tk::load_descriptor(
      "domain = \"rigs\"\nimport = [\"base\", \"math\", \"signal\", \"board\", \"pins\"]\n", registry);
  static const core::Station s{
      .engine = "rigs", .catalog = &catalog, .run = {.dt = 0.01, .duration = 0.2, .real_time = false}};
  return s;
}

const json kRigObjects = {{"objects", {{{"id", "rig"}, {"type", "motor_rig"}}}}};

// A P controller of the shaft's speed, wired straight to the rig's pins, with a Scope on what it reads and one on what
// only the model has: the shaft's speed, with a push on the shaft.
json rig_flow() {
  return {{"nodes",
           {node("want", "constant", {{"value", 0.4}}), node("sum", "sum", {{"signs", "+-"}}),
            node("gain", "gain", {{"k", 1}}), node("rig", "motor_rig"), node("scope", "scope", {{"inputs", 3}}),
            node("push", "constant", {{"value", 2}}), node("shaft", "scope", {{"inputs", 1}})}},
          {"edges",
           {wire("want.y", "sum.a"), wire("rig.A0", "sum.b"), wire("sum.y", "gain.u"), wire("gain.y", "rig.D9"),
            wire("rig.A0", "scope.a"), wire("rig.D2", "scope.b"), wire("sum.y", "scope.c"), wire("push.y", "rig.load"),
            wire("rig.speed", "shaft.a")}},
          {"flow", "signal"}};
}

// What rig_flow()'s program does, on the stand-in board: the duty from A0, and its Scope.
fake_board::Board::Step p_controller(const std::map<std::string, float>& pins) {
  const float speed = pins.at("A0"), error = 0.4f - speed;
  return {.written = {std::clamp(error, 0.0f, 1.0f)}, .signals = {speed, pins.at("D2"), error}};
}

// The samples of each signal: "scope.a".
std::map<std::string, std::vector<double>> samples(const std::vector<json>& messages) {
  std::map<std::string, std::vector<double>> out;
  for (const json& m : messages)
    out[m.at("node").get<std::string>() + "." + m.value("port", "in")].push_back(m.at("v").get<double>());
  return out;
}

struct ModelRig : Rig {
  ModelRig() {
    package.rig_pins = true;
    board->program_step = p_controller;
  }
  std::unique_ptr<core::Page> page = core::native_page(rig_station());
  core::BoardJob model_job() {
    core::BoardJob out = job(core::BoardJob::Kind::run, rig_flow());
    out.station = kRigObjects;
    out.spec = &rig_station();
    out.page = page.get();
    out.settings = rig_station().run;
    return out;
  }
};

}  // namespace

TEST_CASE(
    "A run with a model behind the pins steps the model and the board in turn, and shows what a simulation does") {
  std::vector<json> simulated;
  const core::Emit kept = [&](const json& m) {
    if (m.value("type", "") == "signal") simulated.push_back(m);
  };
  REQUIRE(core::run("sim", rig_flow(), kRigObjects, rig_station(), kept, [] { return tk::KeySet{}; }, {}) == "done");

  ModelRig rig;
  json recorded;  // the settings its results keep
  rig.written = [&](const std::string&, json settings) { recorded = std::move(settings); };
  core::BoardJob job = rig.model_job();
  job.settings.solver = "rk45";  // the model is computed here, with the flow's own solver
  job.settings.keep = true;
  job.beside = rig.package.flows;
  job.name = "rig";
  rig.session->start(job);
  const json last = rig.done();
  CHECK_FALSE(last.contains("refused"));
  CHECK(recorded["solver"] == "rk45");
  CHECK(recorded["on"] == job.on);
  CHECK_FALSE(recorded.contains("behind"));
  const std::vector<json> finished = rig.all("run.finished"), started = rig.all("run.started");
  REQUIRE(started.size() == 1);
  CHECK(started[0]["run"] == "run-7");
  CHECK(started[0]["duration"] == 0.2);
  REQUIRE(finished.size() == 1);
  CHECK(finished[0]["status"] == "done");

  const auto board = samples(rig.all("signal")), here = samples(simulated);
  for (const char* port : {"scope.a", "scope.b", "scope.c", "shaft.a"}) {
    REQUIRE(board.at(port).size() == here.at(port).size());
    for (std::size_t i = 0; i < here.at(port).size(); ++i) {
      INFO(port << " " << i);
      CHECK_THAT(board.at(port)[i], Catch::Matchers::WithinAbs(here.at(port)[i], 1e-4));
    }
  }
  CHECK(board.at("scope.a").back() > 0.1);  // the loop closes: the shaft turns

  std::lock_guard lock(rig.board->mutex);
  // before go, one that waits for the board, twenty that time the line and one that says how the steps go; then a set
  // of values a step
  const std::vector<std::uint32_t>& steps = rig.board->pin_steps;
  REQUIRE(steps.size() >= 43);
  CHECK(std::ranges::count(steps, 0u) >= 23);
  for (std::uint32_t k = 1; k <= 20; ++k) CHECK(std::ranges::find(steps, k) != steps.end());
  CHECK(rig.board->goes == 1);
  CHECK(rig.board->stops == 1);
  CHECK(rig.board->program_text().find("simplicial_pins[] = {2, ") != std::string::npos);
  // the sketch kept beside the flow is the one that runs by itself, with the real pins behind it
  std::ifstream beside(rig.package.flows / "rig" / "rig.ino");
  const std::string sketch(std::istreambuf_iterator<char>(beside), {});
  CHECK(sketch.find("void loop()") != std::string::npos);
  CHECK(sketch.find("simplicial_pins[]") == std::string::npos);
}

TEST_CASE("No answer a board sent before go is taken for step 0's, however late it comes") {
  std::vector<json> simulated;
  const core::Emit kept = [&](const json& m) {
    if (m.value("type", "") == "signal") simulated.push_back(m);
  };
  REQUIRE(core::run("sim", rig_flow(), kRigObjects, rig_station(), kept, [] { return tk::KeySet{}; }, {}) == "done");

  ModelRig rig;
  rig.board->starts_after = 4;
  SECTION("a board that answers at once when it is up") {}
  SECTION("a slow board") { rig.board->apart = 40ms; }
  // what it answers before go is of the zeros it was sent: marked, so that one taken for step 0's answer shows
  rig.board->program_step = [&board = *rig.board](const std::map<std::string, float>& pins) {
    fake_board::Board::Step made = p_controller(pins);
    if (!board.running) std::ranges::fill(made.signals, -1.0f);
    return made;
  };
  for (int run = 1; run <= 2; ++run) {  // the second run in a row starts as the first does
    INFO("run " << run);
    const std::size_t before = rig.all("signal").size();
    rig.session->start(rig.model_job());
    CHECK_FALSE(rig.done().contains("refused"));

    const std::vector<json> said = rig.all("signal");
    const auto board = samples({said.begin() + static_cast<std::ptrdiff_t>(before), said.end()}),
               here = samples(simulated);
    for (const char* port : {"scope.a", "scope.b", "scope.c"}) {
      REQUIRE(board.at(port).size() == here.at(port).size());
      for (std::size_t i = 0; i < here.at(port).size(); ++i) {
        INFO(port << " " << i);
        CHECK_THAT(board.at(port)[i], Catch::Matchers::WithinAbs(here.at(port)[i], 1e-4));
      }
    }
  }
}

TEST_CASE("A library without the lines for a model behind the pins is said to need its package's update") {
  ModelRig rig;
  rig.board->says_pins = false;
  rig.session->start(rig.model_job());
  const json last = rig.done();
  REQUIRE(last.contains("refused"));
  CHECK(last["refused"]["why"] == "package");
  CHECK(last["refused"]["text"] ==
        "the library of blocks-for-rover/mk2 can't run a model behind its pins: update the package");
  CHECK(rig.all("run.started").empty());
}

TEST_CASE("A board that stops in the middle of a run with a model ends it, and says why") {
  ModelRig rig;
  rig.board->ends_at = 5;
  rig.session->start(rig.model_job());
  const json last = rig.done();
  REQUIRE(last.contains("refused"));
  CHECK(last["refused"]["why"] == "stopped");
  const std::vector<json> finished = rig.all("run.finished");
  REQUIRE(finished.size() == 1);
  CHECK(finished[0]["status"] == "failed");
}

namespace {

// The stand-in board on an emulated board's line: there once the emulator has started.
struct Emulated final : core::BoardPort {
  fake_board::Port port;
  fs::path log;
  Emulated(std::shared_ptr<fake_board::Board> board, fs::path said) : port(std::move(board)), log(std::move(said)) {}
  int read(std::uint8_t* to, int n, std::chrono::milliseconds wait) override {
    if (fake_board::text_of(log).find("rover-emu ") != std::string::npos) return port.read(to, n, wait);
    std::this_thread::sleep_for(std::min(wait, 2ms));
    return 0;
  }
  bool write(const std::uint8_t* data, int n) override { return port.write(data, n); }
};

// A line on which nothing is ever said.
struct DeadAir final : core::BoardPort {
  int read(std::uint8_t*, int, std::chrono::milliseconds wait) override {
    std::this_thread::sleep_for(std::min(wait, 2ms));
    return 0;
  }
  bool write(const std::uint8_t*, int) override { return true; }
};

// A rig whose board has an emulator, and the stand-in board at the end of its line.
struct EmulatedRig : ModelRig {
  std::atomic<int> lines{0};
  EmulatedRig() {
    package.emulator = true;
    plugged.clear();
    open_as = core::PortError::no_right;  // no port of this computer's is opened
    terminal = [this] {
      ++lines;
      return core::OpenedLine{std::make_unique<Emulated>(board, package.tools / "log"), "/dev/pts/9", {}};
    };
  }
  core::BoardJob emulated_job() {
    core::BoardJob out = model_job();
    out.settings.emulated = true;
    return out;
  }
  std::string log_of_tools() const { return fake_board::text_of(package.tools / "log"); }
};

}  // namespace

TEST_CASE("A run on an emulated board starts the emulator at the end of the line, and ends it") {
  EmulatedRig rig;
  rig.session->start(rig.emulated_job());
  const json last = rig.done();
  INFO(last.dump());
  CHECK_FALSE(last.contains("refused"));
  CHECK(last["plugged"] == true);  // nothing to plug in
  CHECK_FALSE(last.contains("port"));
  REQUIRE(rig.all("run.finished").size() == 1);
  CHECK(rig.all("run.finished")[0]["status"] == "done");
  CHECK(rig.lines == 1);
  const std::string log = rig.log_of_tools();
  CHECK(log.find("rover-emu ") != std::string::npos);
  CHECK(log.find(".hex /dev/pts/9\n") != std::string::npos);
  CHECK(log.find("rover-emu ended") != std::string::npos);
  CHECK(log.find("rover-send") == std::string::npos);  // nothing is sent
  CHECK_FALSE(fs::exists(rig.package.root / "boards.json"));  // and nothing is kept as on a board
}

TEST_CASE("An emulator that ends by itself ends the run, and its words are in the Console") {
  EmulatedRig rig;
  fake_board::write(rig.package.tools / "broken", "");
  rig.terminal = [] { return core::OpenedLine{std::make_unique<DeadAir>(), "/dev/pts/9", {}}; };
  rig.session->start(rig.emulated_job());
  const json last = rig.done();
  REQUIRE(last.contains("refused"));
  CHECK(last["refused"]["why"] == "lost");
  CHECK(last["refused"]["text"] == "the emulated Mk2 stopped: see the Console");
  std::lock_guard lock(rig.mutex);
  CHECK(std::ranges::find(rig.console, "rover-emu: no such chip") != rig.console.end());
}

TEST_CASE("A run on an emulated board with nothing behind its pins says once which blocks read 0") {
  EmulatedRig rig;
  const auto notes = [&](core::BoardJob job) {
    {
      std::lock_guard lock(rig.mutex);
      rig.said.clear();
    }
    job.settings.emulated = true;
    rig.session->start(std::move(job));
    const json last = rig.done();
    INFO(last.dump());
    CHECK_FALSE(last.contains("refused"));
    std::vector<json> out;
    for (const json& m : rig.all("log"))
      if (m["level"] == "warn") out.push_back(m);
    return out;
  };
  // a station with no ports for the flow's pins: the encoder reads two pins and is named once
  const json on_pin_blocks = {
      {"nodes",
       {node("want", "constant", {{"value", 40}}), node("sum", "sum", {{"signs", "+-"}}),
        node("gain", "gain", {{"k", 0.01}}), node("pwm", "pwm_out", {{"pin", "D9"}}),
        node("shaft", "encoder", {{"a", "D2"}, {"b", "D3"}}), node("dial", "analog_in", {{"pin", "A0"}}),
        node("scope", "scope", {{"inputs", 3}})}},
      {"edges",
       {wire("want.y", "sum.a"), wire("shaft.speed", "sum.b"), wire("sum.y", "gain.u"), wire("gain.y", "pwm.u"),
        wire("shaft.speed", "scope.a"), wire("dial.y", "scope.b"), wire("shaft.angle", "scope.c")}},
      {"flow", "signal"}};
  core::BoardJob alone = rig.job(core::BoardJob::Kind::run, on_pin_blocks);
  alone.spec = &rig_station();  // its blocks, with none of the objects on it
  const std::vector<json> said = notes(alone);
  REQUIRE(said.size() == 1);
  const std::string text = said[0]["text"];
  CHECK_THAT(text, Catch::Matchers::ContainsSubstring(": nothing is behind the emulated Mk2's pins, so they read 0"));
  CHECK_THAT(text, Catch::Matchers::ContainsSubstring("shaft"));
  CHECK_THAT(text, Catch::Matchers::ContainsSubstring("dial"));
  CHECK(text.find("shaft") == text.rfind("shaft"));
  CHECK_THAT(text, !Catch::Matchers::ContainsSubstring("pwm"));  // it writes its pin
  CHECK((said[0]["node"] == "shaft" || said[0]["node"] == "dial"));

  CHECK(notes(rig.job(core::BoardJob::Kind::run)).empty());  // a flow that reads no pin
  CHECK(notes(rig.model_job()).empty());  // a model is behind them
}

TEST_CASE("What an emulated board can't do is refused in one sentence") {
  EmulatedRig rig;
  const auto refusal = [&](core::BoardJob job) {
    rig.session->start(std::move(job));
    const json last = rig.done();
    REQUIRE(last.contains("refused"));
    return last["refused"]["text"].get<std::string>();
  };
  core::BoardJob upload = rig.emulated_job();
  upload.kind = core::BoardJob::Kind::upload;
  CHECK(refusal(upload) == "an emulated board keeps no program: Upload is for a real one");
  core::BoardJob real = rig.emulated_job();
  real.settings.behind = "real";
  CHECK(refusal(real) == "an emulated board has no real pins: choose Model");
  rig.package.emulator = false;
  CHECK(refusal(rig.emulated_job()) == "the Mk2 has no emulator");
}

TEST_CASE("A station that is only described runs no model behind a board's pins, and is refused before a build") {
  // the rig's station as a page that serves it from its module has it: its blocks from its catalog message alone
  static tk::Registry ours = tk::builtins();
  static const tk::Catalog described = tk::described_catalog(tk::catalog_message(*rig_station().catalog), ours);
  static const core::Station spec{.engine = "rigs", .catalog = &described, .run = rig_station().run};
  // ... and as a host has it whose module was built before it could run the model
  static const tk::Catalog old = [] {
    tk::Catalog out = tk::described_catalog(tk::catalog_message(*rig_station().catalog), ours);
    out.behind_pins = tk::BehindPins::export_again;
    return out;
  }();
  static const core::Station exported_before{.engine = "rigs", .catalog = &old, .run = rig_station().run};
  const auto refused = [](Rig& rig, core::BoardJob job, const core::Station& of) {
    job.spec = &of;
    rig.session->start(std::move(job));
    const json last = rig.done();
    REQUIRE(last.contains("refused"));
    CHECK(last["refused"]["why"] == "flow");
    CHECK(rig.board->program_text().empty());  // nothing was built or sent
    CHECK(rig.all("run.started").empty());
    return last["refused"]["text"].get<std::string>();
  };
  ModelRig plugged;
  CHECK(refused(plugged, plugged.model_job(), spec) ==
        "this station can't run its model behind a board's pins yet: choose Real pins");
  EmulatedRig emulated;  // which has no real pins to choose
  CHECK(refused(emulated, emulated.emulated_job(), spec) ==
        "this station can't run its model on an emulated board yet");
  CHECK(emulated.lines == 0);
  ModelRig again;
  CHECK(refused(again, again.model_job(), exported_before) ==
        "export this station again to run its model behind a board's pins, or choose Real pins");
  EmulatedRig emulated_again;
  CHECK(refused(emulated_again, emulated_again.emulated_job(), exported_before) ==
        "export this station again to run its model on an emulated board");
}
