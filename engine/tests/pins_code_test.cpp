// The pin blocks' C++ in a written program (core/codegen.hpp): built with this computer's compiler against the board's
// own header (board/simplicial.h), with board/host_board.cpp playing the board. The pins and sensors give, step by step,
// what the simulation's stand-ins give, and the program must do what the simulation does: the same signals, and on the
// pins what the output blocks' stand-ins show. BLOCKS_PROGRAMS names a folder: the programs the emulator runs
// (tests/test_sim.cpp at the repository's root) are written into it.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <unistd.h>  // mkdtemp, where a Mac declares it

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "paperboat/boards/board_build.hpp"
#include "paperboat/core/codegen.hpp"
#include "paperboat/core/executor.hpp"
#include "paperboat/toolkit/target.hpp"
#include "paperboat/toolkit/wasm_plugin.hpp"
#include "rig.hpp"

namespace core = paperboat::core;
using rig::flow;
using rig::json;
using rig::node;
using rig::scope;
using rig::Wires;

namespace {

constexpr double kStep = 0.01;

core::Station station(const rig::tk::Catalog& catalog, const std::string& solver) {
  core::Station s{.engine = "test", .catalog = &catalog, .run = {.dt = kStep, .duration = 2, .real_time = false}};
  s.run.solver = solver;
  return s;
}

// What each scope showed at each step of the simulation.
using Shown = std::map<std::string, std::vector<double>>;

Shown simulate(const json& graph, const core::Station& spec) {
  Shown shown;
  std::string errors;
  const std::stop_source stop;
  core::Run run(
      "r", spec, spec.run,
      [&](const json& m) {
        if (m["type"] == "signal") {
          const double t = m["t"].get<double>(), k = std::round(t / kStep);
          if (std::abs(t - k * kStep) <= 1e-9) shown[m["node"].get<std::string>()].push_back(m["v"].get<double>());
        }
        if (m["type"] == "log" && m["level"] == "error") errors += m["text"].get<std::string>() + "\n";
      },
      [] { return rig::tk::KeySet{}; }, stop.get_token());
  run.keep_whole_steps();  // as a board takes them
  const std::string status = run.go(graph, nullptr, nullptr);
  INFO(errors);
  REQUIRE(status == "done");
  return shown;
}

std::string quoted(const std::filesystem::path& path) { return "'" + path.string() + "'"; }

std::string read(const std::filesystem::path& path) {
  std::ostringstream out;
  out << std::ifstream(path).rdbuf();
  return out.str();
}

void shell(const std::string& command, const std::filesystem::path& log) {
  const int status = std::system((command + " > " + quoted(log) + " 2>&1").c_str());
  INFO(command);
  INFO(read(log));
  REQUIRE(status == 0);
}

struct Ran {
  std::vector<std::string> setup;                    // what was asked of the board before the first step
  std::vector<std::map<std::string, double>> steps;  // what host_board printed after each
};

// The program built as the Arduino app builds it (gnu++11) and as C++17, warnings as errors and no C++ library, then
// run with `table` for `steps` steps.
Ran build_and_run(const std::string& sketch, const std::map<std::string, std::vector<double>>& table, long steps) {
  std::string name = (std::filesystem::temp_directory_path() / "blocks-for-arduino-XXXXXX").string();
  REQUIRE(mkdtemp(name.data()));
  const std::filesystem::path dir = name, board = BLOCKS_BOARD_DIR, tests = BLOCKS_TESTS_DIR;
  std::ofstream(dir / "sketch.cpp") << sketch;
  {
    std::ofstream out(dir / "table");
    out.precision(9);
    for (const auto& [input, values] : table) {
      out << input;
      for (const double v : values) out << ' ' << static_cast<float>(v);
      out << '\n';
    }
  }
  INFO(sketch);
  const std::string cxx = quoted(PAPERBOAT_CXX) + " -O2 -ffp-contract=off -I" + quoted(board);
  for (const char* standard : {"c++17", "gnu++11"})
    shell(cxx + " -std=" + standard + " -Wall -Wextra -Werror -Wno-unused-variable -Wdouble-promotion -nostdinc++ -I" +
              quoted(PAPERBOAT_PROGRAM_DIR) + " -c " + quoted(dir / "sketch.cpp") + " -o " + quoted(dir / "sketch.o"),
          dir / "log");
  shell(cxx + " -std=c++17 " + quoted(dir / "sketch.o") + " " + quoted(tests / "board" / "host_board.cpp") + " -o " +
            quoted(dir / "program"),
        dir / "log");
  shell(quoted(dir / "program") + " " + quoted(dir / "table") + " " + std::to_string(steps), dir / "out");
  Ran ran;
  std::ifstream out(dir / "out");
  for (std::string line; std::getline(out, line);) {
    if (line.starts_with("setup ")) {
      ran.setup.push_back(line.substr(6));
      continue;
    }
    auto& step = ran.steps.emplace_back();
    std::istringstream words(line);
    for (std::string word; words >> word;) {
      const auto eq = word.find('=');
      step[word.substr(0, eq)] = std::strtod(word.c_str() + eq + 1, nullptr);
    }
  }
  std::filesystem::remove_all(dir);
  return ran;
}

// An input of the board and the scope that shows what the block on it gave in the simulation. `low`: a switch with the
// pull-up, whose pin is low when the block gives 1.
struct Input {
  std::string name, scope;
  bool low = false;
};

// `graph` simulated, written, built and run with the board's inputs given what the simulation's blocks gave, and its
// outputs (`pins`: what is on a pin, and the scope on that block's stand-in) held against the simulation.
void compare(const json& graph, const std::string& solver, const std::vector<Input>& inputs,
             const std::map<std::string, std::string>& pins, const std::set<std::string>& setup) {
  const auto catalog = rig::catalog_of(rig::compiled_in());
  const auto spec = station(catalog, solver);
  const auto program = core::write_program(spec, graph, spec.run, nullptr, nullptr, "the toolkit's test");
  const Shown shown = simulate(graph, spec);
  const auto steps = std::lround(spec.run.duration / kStep);

  std::map<std::string, std::vector<double>> table;
  for (const auto& in : inputs) {
    auto values = shown.at(in.scope);
    if (in.low)
      for (double& v : values) v = 1 - v;
    table[in.name] = std::move(values);
  }
  const Ran ran = build_and_run(program.sketch, table, steps);
  INFO(program.sketch);

  // the pins are set up before the computer is listened to and the steps start
  REQUIRE(ran.setup.size() == setup.size() + 2);
  CHECK(std::set<std::string>(ran.setup.begin(), ran.setup.end() - 2) == setup);
  CHECK(ran.setup[ran.setup.size() - 2] == "computer");
  CHECK(ran.setup.back() == "every 0.00999999978");

  REQUIRE(ran.steps.size() == static_cast<std::size_t>(steps) + 1);
  const auto near = [](double a, double b) { return std::abs(a - b) <= 1e-4 * std::max(1.0, std::abs(a)); };
  for (std::size_t k = 0; k < ran.steps.size(); ++k) {
    const auto& step = ran.steps[k];
    INFO("at " << static_cast<double>(k) * kStep << " s");
    for (std::size_t i = 0; i < program.signals.size(); ++i) {
      INFO("what " << program.signals[i].first << " shows");
      const double simulated = shown.at(program.signals[i].first).at(k), board = step.at("sig" + std::to_string(i));
      if (!near(simulated, board)) FAIL("simulated " << simulated << ", the program " << board);
    }
    for (const auto& [pin, seen_by] : pins) {
      INFO("on " << pin);
      const double simulated = shown.at(seen_by).at(k), board = step.at(pin);
      if (!near(simulated, board)) FAIL("simulated " << simulated << ", on the pin " << board);
    }
    for (const auto& in : inputs) {  // once a step, also where the solver asks in between
      INFO(in.name);
      REQUIRE(step.at("read:" + in.name) == 1);
    }
  }
}

// Every pin block with a source on its stand-in, its values leaving its range. The sources are Steps, which a program
// can hold (a wave reads the time between two steps, which it can't yet); they integrate nothing.
struct Bench {
  json nodes;
  Wires wires;
  std::vector<Input> inputs;
  std::map<std::string, std::string> pins;
  std::set<std::string> setup;
};

Bench bench() {
  Bench b;
  b.nodes = {node("volts", "step", {{"at", 0.5}, {"value", 1.3}}),
             node("low", "constant", {{"value", -0.2}}),
             node("swing", "sum", {{"signs", "++"}}),
             node("knob", "analog_in"),
             node("dim", "pwm_out", {{"pin", "6"}}),
             node("press", "step", {{"at", 0.3}, {"value", 1}}),
             node("button", "digital_in", {{"pin", "7"}}),
             node("lamp", "digital_out", {{"pin", "8"}}),
             node("switch", "digital_in", {{"pin", "12"}, {"pull_up", false}}),
             node("far", "step", {{"at", 0.4}, {"value", 1.4}}),
             node("eye", "distance", {{"trigger", "4"}, {"echo", "5"}}),
             node("degrees", "gain", {{"k", 200}}),
             node("arm", "servo", {{"pin", "10"}}),
             node("turning", "step", {{"at", 0.2}, {"value", 12}}),
             node("shaft", "encoder", {{"b", "11"}, {"pulses", 20}}),
             node("share", "gain", {{"k", 0.05}}),
             node("drive", "pwm_out", {{"pin", "3"}}),
             node("picture", "arduino_board")};
  b.wires = {{"volts.y", "swing.a"},   {"low.y", "swing.b"},    {"swing.y", "knob.sim"},
             {"knob.y", "dim.u"},      {"press.y", "button.sim"}, {"button.y", "lamp.u"},
             {"press.y", "switch.sim"}, {"far.y", "eye.sim"},  {"eye.y", "degrees.u"},    {"degrees.y", "arm.u"},
             {"turning.y", "shaft.sim"}, {"shaft.speed", "share.u"}, {"share.y", "drive.u"}};
  for (const auto& [id, from] : std::vector<std::pair<std::string, std::string>>{{"s_knob", "knob.y"},
                                                                                {"s_dim", "dim.sim"},
                                                                                {"s_button", "button.y"},
                                                                                {"s_lamp", "lamp.sim"},
                                                                                {"s_switch", "switch.y"},
                                                                                {"s_eye", "eye.y"},
                                                                                {"s_arm", "arm.sim"},
                                                                                {"s_angle", "shaft.angle"},
                                                                                {"s_speed", "shaft.speed"},
                                                                                {"s_drive", "drive.sim"}}) {
    b.nodes.push_back(scope(id));
    b.wires.push_back({from, id + ".a"});
  }
  b.inputs = {{"a14", "s_knob"},   {"d7", "s_button", true}, {"d12", "s_switch"},
              {"metres4", "s_eye"}, {"angle2", "s_angle"},    {"speed2", "s_speed"}};
  b.pins = {{"p6", "s_dim"}, {"d8", "s_lamp"}, {"s10", "s_arm"}, {"p3", "s_drive"}};
  b.setup = {"pwm 6",     "input 7 pullup",    "output 8", "input 12 floating", "distance 4 5",
             "servo 10",  "encoder 2 11 20",   "pwm 3"};
  return b;
}

// A motor's speed held by a PID, the motor a model on the encoder's stand-in: the loop closes through the pins.
json motor_loop() {
  json nodes = {node("target", "constant", {{"value", 50}}),
                node("error", "sum", {{"signs", "+-"}}),
                node("controller", "pid", {{"kp", 0.02}, {"ki", 0.06}, {"u_min", 0}, {"u_max", 1}}),
                node("drive", "pwm_out", {{"pin", "9"}}),
                node("motor", "transfer_fn", {{"num", "100"}, {"den", "0.36 1"}}),
                node("shaft", "encoder", {{"pulses", 360}}),
                scope("s_target"),
                scope("s_speed"),
                scope("s_drive"),
                scope("s_angle")};
  return flow(nodes, {{"target.y", "error.a"},
                      {"shaft.speed", "error.b"},
                      {"error.y", "controller.e"},
                      {"controller.u", "drive.u"},
                      {"drive.sim", "motor.u"},
                      {"motor.y", "shaft.sim"},
                      {"target.y", "s_target.a"},
                      {"shaft.speed", "s_speed.a"},
                      {"drive.sim", "s_drive.a"},
                      {"shaft.angle", "s_angle.a"}});
}

// For the emulator: every pin block, with nothing on the stand-ins.
json pins_of_a_board() {
  json nodes = {node("knob", "analog_in", {{"pin", "A0"}}),
                node("dim", "pwm_out", {{"pin", "6"}}),
                node("button", "digital_in", {{"pin", "7"}}),
                node("lamp", "digital_out", {{"pin", "8"}}),
                node("eye", "distance", {{"trigger", "12"}, {"echo", "4"}}),
                node("shaft", "encoder"),
                node("turn", "analog_in", {{"pin", "A5"}}),
                node("degrees", "gain", {{"k", 180}}),
                node("arm", "servo", {{"pin", "10"}}),
                scope("s_distance"),
                scope("s_speed"),
                scope("s_angle"),
                scope("s_dim"),
                scope("s_lamp"),
                scope("s_arm")};
  return flow(nodes, {{"knob.y", "dim.u"},
                      {"button.y", "lamp.u"},
                      {"turn.y", "degrees.u"},
                      {"degrees.y", "arm.u"},
                      {"eye.y", "s_distance.a"},
                      {"shaft.speed", "s_speed.a"},
                      {"shaft.angle", "s_angle.a"},
                      {"dim.sim", "s_dim.a"},
                      {"lamp.sim", "s_lamp.a"},
                      {"arm.sim", "s_arm.a"}});
}

}  // namespace

TEST_CASE("A written program does what the simulation does, its pins fed as the stand-ins") {
  const Bench b = bench();
  compare(flow(b.nodes, b.wires), "rk4", b.inputs, b.pins, b.setup);
}

// With something to integrate the solver asks the blocks several times a step: the pins are read and written once.
TEST_CASE("A written program that integrates reads and writes its pins once a step") {
  for (const std::string solver : {"euler", "rk2", "rk4"}) {
    INFO(solver);
    Bench b = bench();
    b.nodes.push_back(node("charge", "transfer_fn", {{"num", "1"}, {"den", "1 0"}}));
    b.nodes.push_back(node("slow", "pwm_out", {{"pin", "11"}}));
    b.nodes.push_back(scope("s_slow"));
    b.wires.push_back({"knob.y", "charge.u"});
    b.wires.push_back({"charge.y", "slow.u"});
    b.wires.push_back({"slow.sim", "s_slow.a"});
    b.pins["p11"] = "s_slow";
    b.setup.insert("pwm 11");
    compare(flow(b.nodes, b.wires), solver, b.inputs, b.pins, b.setup);
  }
}

TEST_CASE("A written control loop closes through the encoder and the PWM pin") {
  compare(motor_loop(), "rk4", {{"angle2", "s_angle"}, {"speed2", "s_speed"}}, {{"p9", "s_drive"}},
          {"pwm 9", "encoder 2 3 360"});
}

TEST_CASE("The WebAssembly plugin writes the same programs") {
  const char* wasm = std::getenv("BLOCKS_PLUGIN");
  if (!wasm || !*wasm) SKIP("BLOCKS_PLUGIN names no plugin");
  rig::tk::Registry plugin = rig::tk::builtins();
  REQUIRE_FALSE(rig::tk::load_wasm_plugin(plugin, wasm).empty());
  const auto ours = rig::catalog_of(rig::compiled_in()), theirs = rig::catalog_of(plugin);
  Bench with_sum = bench();  // and one that integrates, so that what samples does
  with_sum.nodes.push_back(node("charge", "transfer_fn", {{"num", "1"}, {"den", "1 0"}}));
  with_sum.wires.push_back({"knob.y", "charge.u"});
  const Bench plain = bench();
  for (const json& graph : {flow(plain.nodes, plain.wires), flow(with_sum.nodes, with_sum.wires), motor_loop(), pins_of_a_board()}) {
    const auto written = [&](const rig::tk::Catalog& catalog) {
      const auto spec = station(catalog, "rk4");
      return core::write_program(spec, graph, spec.run, nullptr, nullptr, "the toolkit's test").sketch;
    };
    CHECK(written(theirs) == written(ours));
  }
}

TEST_CASE("Two of a block's settings on one pin are refused when the program is written") {
  const auto catalog = rig::catalog_of(rig::compiled_in());
  const auto spec = station(catalog, "rk4");
  const auto written = [&](const json& one) {
    core::write_program(spec, flow(json::array({one}), {}), spec.run, nullptr, nullptr, "the toolkit's test");
  };
  using Catch::Matchers::ContainsSubstring;
  CHECK_THROWS_WITH(written(node("shaft", "encoder", {{"b", "2"}})), ContainsSubstring("a and b are the same pin"));
  CHECK_THROWS_WITH(written(node("eye", "distance", {{"echo", "2"}})),
                    ContainsSubstring("trigger and echo are the same pin"));
}

// What Run and Upload do with a written program: the engine writes it for the board and builds it with the target's
// commands (core/board_build.hpp). AVR_GCC names the folder of avr-gcc, the one with bin/.
TEST_CASE("The target's commands build the written programs small and fast, and they fit the board") {
  const char* gcc = std::getenv("AVR_GCC");
  if (!gcc || !*gcc) SKIP("AVR_GCC names no avr-gcc");
  const std::filesystem::path package = std::filesystem::path(BLOCKS_BOARD_DIR).parent_path();
  const auto uno = rig::tk::read_target(read(package / "targets" / "uno-r3.toml"), "blocks-for-arduino", "uno-r3", package);
  const auto catalog = rig::catalog_of(rig::compiled_in());
  const auto spec = station(catalog, "rk4");
  const core::ProgramBoard board{uno};
  // the bytes of program it takes; the build refuses one that doesn't fit
  const auto build = [&](const json& graph, core::BoardWay way) {
    const auto program = core::write_program(spec, graph, spec.run, nullptr, nullptr, "the toolkit's test", &board);
    std::string name = (std::filesystem::temp_directory_path() / "blocks-for-arduino-XXXXXX").string();
    REQUIRE(mkdtemp(name.data()));
    const std::filesystem::path dir = name;
    const std::filesystem::path math = std::filesystem::path(PAPERBOAT_PROGRAM_DIR) / "simplicial_math.h";
    core::write_board_folder(uno, program.sketch, {{"simplicial_math.h", read(math)}}, dir);
    const auto image = core::build_board(uno, {{"avr-gcc", gcc}}, dir, way,  // nothing is sent: no avrdude
                                         [](const std::string& line) { UNSCOPED_INFO(line); });
    CHECK(std::filesystem::file_size(image.image) > 0);
    std::filesystem::remove_all(dir);
    return image.flash;
  };
  build(pins_of_a_board(), core::BoardWay::small);
  const std::size_t small = build(motor_loop(), core::BoardWay::small), fast = build(motor_loop(), core::BoardWay::fast);
  INFO("small " << small << ", fast " << fast);
  CHECK(fast != small);  // the way reaches the commands
}

// the owner's words, word for word: what may be done with a program travels in the program itself
TEST_CASE("A program written for the board says at its head who may use it") {
  const std::filesystem::path package = std::filesystem::path(BLOCKS_BOARD_DIR).parent_path();
  const auto uno = rig::tk::read_target(read(package / "targets" / "uno-r3.toml"), "blocks-for-arduino", "uno-r3", package);
  const auto catalog = rig::catalog_of(rig::compiled_in());
  const auto spec = station(catalog, "rk4");
  const core::ProgramBoard board{uno};
  const auto program =
      core::write_program(spec, pins_of_a_board(), spec.run, nullptr, nullptr, "the toolkit's test", &board);
  CHECK(program.sketch.find("\n// Made with the Paperboat Simplicial Toolkit for Arduino. This program is generated code "
                            "for noncommercial use only: neither the program nor a device that holds it may be sold. See "
                            "LICENSE.\n") != std::string::npos);
}

TEST_CASE("The programs the emulator runs") {
  const char* folder = std::getenv("BLOCKS_PROGRAMS");
  if (!folder || !*folder) SKIP("BLOCKS_PROGRAMS names no folder");
  const auto catalog = rig::catalog_of(rig::compiled_in());
  const auto spec = station(catalog, "rk4");
  std::filesystem::create_directories(folder);
  // the order the board sends each program's signals in, as tests/test_sim.cpp reads them
  const std::vector<std::tuple<std::string, json, std::vector<std::string>>> programs = {
      {"written_pins", pins_of_a_board(), {"s_distance", "s_speed", "s_angle", "s_dim", "s_lamp", "s_arm"}},
      {"written_motor", motor_loop(), {"s_target", "s_speed", "s_angle", "s_drive"}}};
  for (const auto& [name, graph, order] : programs) {
    INFO(name);
    const auto program = core::write_program(spec, graph, spec.run, nullptr, nullptr, "the toolkit's test");
    std::vector<std::string> shown;
    for (const auto& [monitor, port] : program.signals) shown.push_back(monitor);
    CHECK(shown == order);
    std::ofstream out(std::filesystem::path(folder) / (name + ".cpp"));
    out << program.sketch;
    REQUIRE(out.good());
  }
}
