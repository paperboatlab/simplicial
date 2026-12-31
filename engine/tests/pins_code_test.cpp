// The pin blocks' C++ in a written program (codegen/codegen.hpp), for a board's package: the one PAPERBOAT_TEST_BOARD
// names (its folder), else the made-up board in boards/rover. Whoever brings a board runs this and sees what it lacks
// (docs/technical/boards.md). Each block's program is
// - built with this computer's compiler against boards/host/simplicial.h, with boards/host_board.cpp playing the
//   board: the pins and sensors give, step by step, what the simulation's stand-ins give, and the program must do what
//   the simulation does, the same signals, and on the pins what the output blocks' stand-ins show;
// - built for the board by its target's commands with its library, so that a function the library lacks shows. The
//   tools are in the folder PAPERBOAT_TEST_TOOLS names, one folder each; the made-up board's are this computer's.
// PAPERBOAT_TEST_PROGRAMS names a folder: two whole programs are written into it, for a package's own tests to run.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <unistd.h>  // mkdtemp, where a Mac declares it

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "boards/rig.hpp"
#include "motor_rig.hpp"
#include "paperboat/boards/board_build.hpp"
#include "paperboat/codegen/codegen.hpp"
#include "paperboat/core/executor.hpp"
#include "paperboat/toolkit/target.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using rig::flow;
using rig::json;
using rig::node;
using rig::scope;
using rig::Wires;

namespace {

constexpr double kStep = 0.01;

std::string read(const std::filesystem::path& path) {
  std::ostringstream out;
  out << std::ifstream(path).rdbuf();
  return out.str();
}

// The package under test, and every board it has a target for.
std::filesystem::path package_folder() {
  const char* named = std::getenv("PAPERBOAT_TEST_BOARD");
  return named && *named ? std::filesystem::path(named) : std::filesystem::path(PINS_TESTS_DIR) / "boards" / "rover";
}

std::vector<tk::Target> boards() {
  const std::filesystem::path folder = std::filesystem::canonical(package_folder());
  std::vector<std::filesystem::path> files;
  for (const auto& entry : std::filesystem::directory_iterator(folder / "targets"))
    if (entry.path().extension() == ".toml") files.push_back(entry.path());
  std::ranges::sort(files);
  std::vector<tk::Target> out;
  for (const auto& file : files)
    out.push_back(tk::read_target(read(file), folder.filename().string(), file.stem().string(), folder));
  REQUIRE_FALSE(out.empty());
  return out;
}

// The pin that a package's own tests want for a block of the two programs written for it, from PAPERBOAT_TEST_PINS as
// "knob=A0 lamp=D8": where its emulator or its wiring has that part. None named: the first free one is taken.
std::string wanted(const std::string& block) {
  const char* named = std::getenv("PAPERBOAT_TEST_PINS");
  std::istringstream pairs(named ? named : "");
  for (std::string pair; pairs >> pair;)
    if (pair.starts_with(block + "=")) return pair.substr(block.size() + 1);
  return {};
}

// Pins of a board for a flow's blocks, as the page gives a new block a free one. `types`: the flow's blocks, as some
// pins are only taken while one of a type is there.
class Free {
 public:
  Free(const tk::Target& board, std::set<std::string> types) : board_(board), types_(std::move(types)) {}

  // `preferred` when the board's `list` has it free, else the first free one of the list.
  std::string take(const std::string& list, const std::string& preferred = {}) {
    const std::vector<std::string>& pins = *board_.pins.of(list);
    std::vector<std::string> tried = {preferred};
    tried.insert(tried.end(), pins.begin(), pins.end());
    for (const std::string& pin : tried)
      if (std::ranges::find(pins, pin) != pins.end() && !used_.contains(pin) && !taken(pin, list)) {
        used_.insert(pin);
        return pin;
      }
    FAIL("the " << board_.short_name << " has no " << list << " pin left for the test");
    return {};
  }

 private:
  bool taken(const std::string& pin, const std::string& list) const {
    return std::ranges::any_of(board_.pins.taken, [&](const tk::Target::Taken& t) {
      return std::ranges::find(t.pins, pin) != t.pins.end() && (t.of.empty() || t.of == list) &&
             (t.by.empty() || types_.contains(t.by));
    });
  }

  const tk::Target& board_;
  std::set<std::string> types_, used_;
};

// The number the test's board knows each pin by: a pin that is a number is that one, a name gets one of its own, which
// pin_names.h defines for the program.
struct Numbers {
  std::map<std::string, int> of;
  std::string header = "#pragma once\n#include <stdint.h>\n";
  explicit Numbers(const tk::Target& board) {
    int next = 100;
    for (const auto* list : {&board.pins.analog, &board.pins.digital, &board.pins.pwm, &board.pins.interrupt})
      for (const std::string& pin : *list) {
        if (of.contains(pin)) continue;
        if (pin.find_first_not_of("0123456789") == std::string::npos) {
          of[pin] = std::stoi(pin);
        } else {
          header += "const uint8_t " + pin + " = " + std::to_string(next) + ";\n";
          of[pin] = next++;
        }
      }
  }
  std::string at(const std::string& pin) const { return std::to_string(of.at(pin)); }
};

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

std::filesystem::path temporary() {
  std::string name = (std::filesystem::temp_directory_path() / "paperboat-pins-XXXXXX").string();
  REQUIRE(mkdtemp(name.data()));
  return name;
}

// The program built as gnu++11 and as C++17, warnings as errors and no C++ library, then run with `table` for `steps`
// steps.
// `model`: a program written for a model behind its pins, built with Simplicial's file for the pins and run by the
// board that stands for a library's core (line_board.cpp), its table's lines the values in the program's order.
Ran build_and_run(const std::string& sketch, const Numbers& pins,
                  const std::vector<std::pair<std::string, std::vector<double>>>& table, long steps,
                  bool model = false) {
  const std::filesystem::path dir = temporary(), tests = PINS_TESTS_DIR;
  std::ofstream(dir / "sketch.cpp") << sketch;
  std::ofstream(dir / "pin_names.h") << pins.header;
  const std::filesystem::path boards = tests.parent_path() / "boards";
  std::ofstream(dir / "simplicial_protocol.h")
      << read(boards / "include" / "paperboat" / "boards" / "board_protocol.h");
  {
    std::ofstream out(dir / "table");
    out.precision(9);
    for (const auto& [input, values] : table) {
      out << (model ? std::string("v") : input);
      for (const double v : values) out << ' ' << static_cast<float>(v);
      out << '\n';
    }
  }
  INFO(sketch);
  const std::string cxx =
      quoted(PAPERBOAT_CXX) + " -O2 -ffp-contract=off -I" + quoted(dir) + " -I" + quoted(tests / "boards" / "host");
  for (const char* standard : {"c++17", "gnu++11"})
    shell(cxx + " -std=" + standard + " -Wall -Wextra -Werror -Wno-unused-variable -Wdouble-promotion -nostdinc++ -I" +
              quoted(PAPERBOAT_PROGRAM_DIR) + " -c " + quoted(dir / "sketch.cpp") + " -o " + quoted(dir / "sketch.o"),
          dir / "log");
  const std::string board = model ? quoted(tests / "boards" / "line_board.cpp") + " " +
                                        quoted(boards / "program" / "simplicial_pins_line.cpp")
                                  : quoted(tests / "boards" / "host_board.cpp");
  shell(cxx + " -std=c++17" + (model ? " -Wall -Wextra -Werror " : " ") + quoted(dir / "sketch.o") + " " + board +
            " -o " + quoted(dir / "program"),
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

core::Program write(const json& graph, const std::string& solver, const tk::Target& board, bool model = false) {
  static const tk::Catalog catalog = rig::catalog_of(rig::compiled_in());
  const auto spec = station(catalog, solver);
  const core::ProgramBoard on{.target = board, .model = model};
  return core::write_program(spec, graph, spec.run, nullptr, nullptr, "the pin blocks' test", &on);
}

// A flow of pin blocks on a board's pins, and what the test's board is to see of it.
struct Bench {
  json graph;
  std::vector<Input> inputs;
  std::map<std::string, std::string> pins;  // what is on a pin, and the scope on that block's stand-in
  std::set<std::string> setup;              // what is asked of the board before the first step
};

// The scope of `graph` that shows `port` of `node`.
std::string shows(const json& graph, const std::string& node, const std::string& port) {
  for (const auto& edge : graph.at("edges"))
    if (edge.at("from")[0] == node && edge.at("from")[1] == port &&
        edge.at("to")[0].get<std::string>().starts_with("s_"))
      return edge.at("to")[0];
  FAIL("no scope shows " << node << "." << port);
  return {};
}

// The same flow with a model behind its pins: the program reads what the computer sends, which is what the pin blocks
// give, and what it writes is what the output blocks' stand-ins show.
void compare_model(const Bench& bench, const std::string& solver, const tk::Target& board) {
  const json& graph = bench.graph;
  const auto catalog = rig::catalog_of(rig::compiled_in());
  const auto spec = station(catalog, solver);
  const auto program = write(graph, solver, board, true);
  const Shown shown = simulate(graph, spec);
  const auto steps = std::lround(spec.run.duration / kStep);
  CHECK(program.reads.size() == bench.inputs.size());
  CHECK(program.writes.size() == bench.pins.size());

  std::vector<std::pair<std::string, std::vector<double>>> table;
  for (const auto& read : program.reads) table.emplace_back(read.pin, shown.at(shows(graph, read.node, read.port)));
  const Ran ran = build_and_run(program.sketch, Numbers(board), table, steps, true);
  INFO(program.sketch);
  REQUIRE(ran.setup == std::vector<std::string>{"computer", "every 0.00999999978"});

  REQUIRE(ran.steps.size() == static_cast<std::size_t>(steps) + 1);
  const auto near = [](double a, double b) { return std::abs(a - b) <= 1e-4 * std::max(1.0, std::abs(a)); };
  for (std::size_t k = 0; k < ran.steps.size(); ++k) {
    const auto& step = ran.steps[k];
    INFO("at " << static_cast<double>(k) * kStep << " s");
    for (std::size_t i = 0; i < program.signals.size(); ++i) {
      INFO("what " << program.signals[i].first << " shows");
      const double simulated = shown.at(program.signals[i].first).at(k), got = step.at("sig" + std::to_string(i));
      if (!near(simulated, got)) FAIL("simulated " << simulated << ", the program " << got);
    }
    for (std::size_t i = 0; i < program.writes.size(); ++i) {
      const auto& write = program.writes[i];
      INFO("on " << write.pin);
      const double simulated = shown.at(shows(graph, write.node, "sim")).at(k), got = step.at("w" + std::to_string(i));
      if (!near(simulated, got)) FAIL("simulated " << simulated << ", written " << got);
    }
  }
}

// The flow simulated, written, built and run with the board's inputs given what the simulation's blocks gave, and its
// outputs held against the simulation.
void compare(const Bench& bench, const std::string& solver, const tk::Target& board) {
  const auto& [graph, inputs, pins, setup] = bench;
  const auto catalog = rig::catalog_of(rig::compiled_in());
  const auto spec = station(catalog, solver);
  const auto program = write(graph, solver, board);
  const Shown shown = simulate(graph, spec);
  const auto steps = std::lround(spec.run.duration / kStep);

  std::map<std::string, std::vector<double>> named;
  for (const auto& in : inputs) {
    auto values = shown.at(in.scope);
    if (in.low)
      for (double& v : values) v = 1 - v;
    named[in.name] = std::move(values);
  }
  const Ran ran = build_and_run(program.sketch, Numbers(board), {named.begin(), named.end()}, steps);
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
      const double simulated = shown.at(program.signals[i].first).at(k), got = step.at("sig" + std::to_string(i));
      if (!near(simulated, got)) FAIL("simulated " << simulated << ", the program " << got);
    }
    for (const auto& [pin, seen_by] : pins) {
      INFO("on " << pin);
      const double simulated = shown.at(seen_by).at(k), got = step.at(pin);
      if (!near(simulated, got)) FAIL("simulated " << simulated << ", on the pin " << got);
    }
    for (const auto& in : inputs) {  // once a step, also where the solver asks in between
      INFO(in.name);
      REQUIRE(step.at("read:" + in.name) == 1);
    }
  }
}

// A flow of `nodes` with `wires`, and a scope on each of `seen` named after it: "knob.y" is shown by s_knob_y.
json scoped(json nodes, Wires wires, const std::vector<std::string>& seen) {
  for (std::string from : seen) {
    std::string id = "s_" + from;
    std::ranges::replace(id, '.', '_');
    nodes.push_back(scope(id));
    wires.push_back({from, id + ".a"});
  }
  return flow(nodes, wires);
}

// Each pin block in a flow of its own, with a source on its stand-in or its input, its values leaving its range. The
// sources are Steps and Constants, so that a program holds them.
std::map<std::string, Bench> each_block(const tk::Target& board) {
  const Numbers n(board);
  const json swing = json::array({node("volts", "step", {{"at", 0.5}, {"value", 1.3}}),
                                  node("low", "constant", {{"value", -0.2}}), node("swing", "sum", {{"signs", "++"}})});
  const Wires swung = {{"volts.y", "swing.a"}, {"low.y", "swing.b"}};
  const auto with = [](json nodes, const json& more) {
    for (const auto& one : more) nodes.push_back(one);
    return nodes;
  };
  const auto and_then = [](Wires wires, const Wires& more) {
    wires.insert(wires.end(), more.begin(), more.end());
    return wires;
  };
  const json press = node("press", "step", {{"at", 0.3}, {"value", 1}});
  std::map<std::string, Bench> out;
  {
    const std::string pin = Free(board, {"analog_in"}).take("analog");
    out["analog_in"] = {scoped(with(swing, json::array({node("knob", "analog_in", {{"pin", pin}})})),
                               and_then(swung, {{"swing.y", "knob.sim"}}), {"knob.y"}),
                        {{"a" + n.at(pin), "s_knob_y"}},
                        {},
                        {}};
  }
  {
    const std::string pin = Free(board, {"pwm_out"}).take("pwm");
    out["pwm_out"] = {scoped(with(swing, json::array({node("dim", "pwm_out", {{"pin", pin}})})),
                             and_then(swung, {{"swing.y", "dim.u"}}), {"dim.sim"}),
                      {},
                      {{"p" + n.at(pin), "s_dim_sim"}},
                      {"pwm " + n.at(pin)}};
  }
  for (const bool pull_up : {true, false}) {
    const std::string pin = Free(board, {"digital_in"}).take("digital");
    out[pull_up ? "digital_in" : "digital_in without its pull-up"] = {
        scoped({press, node("button", "digital_in", {{"pin", pin}, {"pull_up", pull_up}})}, {{"press.y", "button.sim"}},
               {"button.y"}),
        {{"d" + n.at(pin), "s_button_y", pull_up}},
        {},
        {"input " + n.at(pin) + (pull_up ? " pullup" : " floating")}};
  }
  {
    const std::string pin = Free(board, {"digital_out"}).take("digital");
    out["digital_out"] = {
        scoped({press, node("lamp", "digital_out", {{"pin", pin}})}, {{"press.y", "lamp.u"}}, {"lamp.sim"}),
        {},
        {{"d" + n.at(pin), "s_lamp_sim"}},
        {"output " + n.at(pin)}};
  }
  {
    const std::string pin = Free(board, {"servo"}).take("digital");
    out["servo"] = {scoped(with(swing, {node("degrees", "gain", {{"k", 200}}), node("arm", "servo", {{"pin", pin}})}),
                           and_then(swung, {{"swing.y", "degrees.u"}, {"degrees.y", "arm.u"}}), {"arm.sim"}),
                    {},
                    {{"s" + n.at(pin), "s_arm_sim"}},
                    {"servo " + n.at(pin)}};
  }
  {
    Free free(board, {"distance_sensor"});
    const std::string trigger = free.take("digital"), echo = free.take("digital");
    out["distance_sensor"] = {scoped({node("far", "step", {{"at", 0.4}, {"value", 1.4}}),
                                      node("eye", "distance_sensor", {{"trigger", trigger}, {"echo", echo}})},
                                     {{"far.y", "eye.sim"}}, {"eye.y"}),
                              {{"metres" + n.at(trigger), "s_eye_y"}},
                              {},
                              {"distance " + n.at(trigger) + " " + n.at(echo)}};
  }
  {
    Free free(board, {"encoder"});
    const std::string one = free.take("interrupt"), two = free.take("digital");
    out["encoder"] = {scoped({node("turning", "step", {{"at", 0.2}, {"value", 12}}),
                              node("shaft", "encoder", {{"a", one}, {"b", two}, {"pulses", 20}})},
                             {{"turning.y", "shaft.sim"}}, {"shaft.angle", "shaft.speed"}),
                      {{"angle" + n.at(one), "s_shaft_angle"}, {"speed" + n.at(one), "s_shaft_speed"}},
                      {},
                      {"encoder " + n.at(one) + " " + n.at(two) + " 20"}};
  }
  return out;
}

// A motor's speed held by a PID, the motor a model on the encoder's stand-in: the loop closes through the pins.
Bench motor_loop(const tk::Target& board) {
  Free free(board, {"pwm_out", "encoder"});
  const std::string drive = free.take("pwm", wanted("drive")), a = free.take("interrupt", wanted("a")),
                    b = free.take("digital", wanted("b"));
  const json nodes = {node("target", "constant", {{"value", 50}}),
                      node("error", "sum", {{"signs", "+-"}}),
                      node("controller", "pid", {{"kp", 0.02}, {"ki", 0.06}, {"u_min", 0}, {"u_max", 1}}),
                      node("drive", "pwm_out", {{"pin", drive}}),
                      node("motor", "transfer_fn", {{"num", "100"}, {"den", "0.36 1"}}),
                      node("shaft", "encoder", {{"a", a}, {"b", b}, {"pulses", 360}}),
                      scope("s_target"),
                      scope("s_speed"),
                      scope("s_drive"),
                      scope("s_angle")};
  const Numbers n(board);
  return {flow(nodes, {{"target.y", "error.a"},
                       {"shaft.speed", "error.b"},
                       {"error.y", "controller.e"},
                       {"controller.u", "drive.u"},
                       {"drive.sim", "motor.u"},
                       {"motor.y", "shaft.sim"},
                       {"target.y", "s_target.a"},
                       {"shaft.speed", "s_speed.a"},
                       {"drive.sim", "s_drive.a"},
                       {"shaft.angle", "s_angle.a"}}),
          {{"angle" + n.at(a), "s_angle"}, {"speed" + n.at(a), "s_speed"}},
          {{"p" + n.at(drive), "s_drive"}},
          {"pwm " + n.at(drive), "encoder " + n.at(a) + " " + n.at(b) + " 360"}};
}

// Every pin block in one program, with nothing on the stand-ins: what a package's own tests run.
json pins_of_a_board(const tk::Target& board) {
  Free free(board, {"analog_in", "pwm_out", "digital_in", "digital_out", "distance_sensor", "encoder", "servo"});
  const std::string knob = free.take("analog", wanted("knob")), turn = free.take("analog", wanted("turn")),
                    dim = free.take("pwm", wanted("dim")), a = free.take("interrupt", wanted("a")),
                    b = free.take("digital", wanted("b")), button = free.take("digital", wanted("button")),
                    lamp = free.take("digital", wanted("lamp")), trigger = free.take("digital", wanted("trigger")),
                    echo = free.take("digital", wanted("echo")), arm = free.take("digital", wanted("arm"));
  json nodes = {node("knob", "analog_in", {{"pin", knob}}),
                node("dim", "pwm_out", {{"pin", dim}}),
                node("button", "digital_in", {{"pin", button}}),
                node("lamp", "digital_out", {{"pin", lamp}}),
                node("eye", "distance_sensor", {{"trigger", trigger}, {"echo", echo}}),
                node("shaft", "encoder", {{"a", a}, {"b", b}}),
                node("turn", "analog_in", {{"pin", turn}}),
                node("degrees", "gain", {{"k", 180}}),
                node("arm", "servo", {{"pin", arm}}),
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

// The folders of a board's tools: what PAPERBOAT_TEST_TOOLS holds, or for the made-up board this computer's own.
std::optional<core::BoardTools> tools_of(const tk::Target& board) {
  const char* named = std::getenv("PAPERBOAT_TEST_TOOLS");
  if (named && *named) return core::board_tools(board, named);
  if (const char* other = std::getenv("PAPERBOAT_TEST_BOARD"); other && *other) return std::nullopt;
  // the compiler and the archiver as they are here; a size that says nothing and a copy stand in for the rest
  // Each in a shell that waits for it: cp closes its output before it ends, and core::ProcessRunner then ends it.
  static const std::filesystem::path made = [] {
    const std::filesystem::path dir = temporary(), bin = dir / "rover-gcc" / "bin";
    std::filesystem::create_directories(bin);
    const auto script = [&](const char* name, const std::string& line) {
      std::ofstream(bin / name) << "#!/bin/sh\n" << line << "\nexit $?\n";
      std::filesystem::permissions(bin / name, std::filesystem::perms::owner_all);
    };
    script("g++", quoted(PAPERBOAT_CXX) + " \"$@\"");
    script("ar", quoted(PAPERBOAT_AR) + " \"$@\"");
    script("size", "printf 'text data bss\\n0 0 0\\n'");
    script("copy", "cp \"$1\" \"$2\"");
    return dir;
  }();
  return core::board_tools(board, made);
}

}  // namespace

TEST_CASE("Each pin block's program does what the simulation does, its pins fed as the stand-ins") {
  for (const tk::Target& board : boards())
    for (const auto& [block, bench] : each_block(board)) {
      DYNAMIC_SECTION(board.id << " " << block) { compare(bench, "rk4", board); }
      DYNAMIC_SECTION(board.id << " " << block << " with a model") { compare_model(bench, "rk4", board); }
    }
}

// With something to integrate the solver asks the blocks several times a step: the pins are read and written once.
TEST_CASE("A program that integrates reads and writes its pins once a step") {
  for (const tk::Target& board : boards())
    for (const std::string solver : {"euler", "rk2", "rk4"}) {
      DYNAMIC_SECTION(board.id << " " << solver) {
        Free free(board, {"analog_in", "pwm_out"});
        const std::string knob = free.take("analog"), slow = free.take("pwm");
        const Numbers n(board);
        const json graph = scoped(
            {node("volts", "step", {{"at", 0.3}, {"value", 0.4}}), node("knob", "analog_in", {{"pin", knob}}),
             node("charge", "transfer_fn", {{"num", "1"}, {"den", "1 0"}}), node("slow", "pwm_out", {{"pin", slow}})},
            {{"volts.y", "knob.sim"}, {"knob.y", "charge.u"}, {"charge.y", "slow.u"}}, {"knob.y", "slow.sim"});
        compare({graph, {{"a" + n.at(knob), "s_knob_y"}}, {{"p" + n.at(slow), "s_slow_sim"}}, {"pwm " + n.at(slow)}},
                solver, board);
      }
    }
}

TEST_CASE("A control loop closes through the encoder and the PWM pin") {
  for (const tk::Target& board : boards()) {
    DYNAMIC_SECTION(board.id) { compare(motor_loop(board), "rk4", board); }
    DYNAMIC_SECTION(board.id << " with a model") { compare_model(motor_loop(board), "rk4", board); }
  }
}

TEST_CASE("A pin that the board hasn't, or that two settings name, is refused when the program is written") {
  using Catch::Matchers::ContainsSubstring;
  for (const tk::Target& board : boards()) {
    DYNAMIC_SECTION(board.id) {
      const auto written = [&](const json& one) { write(flow(json::array({one}), {}), "rk4", board); };
      CHECK_THROWS_WITH(written(node("lamp", "digital_out", {{"pin", "nowhere"}})),
                        "lamp: the " + board.short_name + " has no pin nowhere");
      CHECK_THROWS_WITH(written(node("dim", "pwm_out", {{"pin", "nowhere"}})),
                        "dim: the " + board.short_name + " has no PWM pin nowhere");
      CHECK_THROWS_WITH(written(node("lamp", "digital_out")), "lamp: pick a pin for it");
      const std::string pin = Free(board, {"distance_sensor"}).take("digital");
      CHECK_THROWS_WITH(written(node("eye", "distance_sensor", {{"trigger", pin}, {"echo", pin}})),
                        "eye: two of its settings are pin " + pin);
    }
  }
}

TEST_CASE("A program has the real pins: a station whose ports say pins is no part of it") {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    motor_rig::add(r);
    return r;
  }();
  static const tk::Catalog catalog = rig::catalog_of(registry);
  const auto spec = station(catalog, "rk4");
  const json graph =
      flow(json::array({node("half", "constant", {{"value", 0.5}}), node("pwm", "pwm_out", {{"pin", "D9"}})}),
           {{"half.y", "pwm.u"}});
  const json motor = {{"objects", {{{"id", "rig"}, {"type", "motor_rig"}}}}};
  for (const tk::Target& board : boards()) {
    if (std::ranges::find(board.pins.pwm, "D9") == board.pins.pwm.end()) continue;
    const core::ProgramBoard on{board};
    const auto alone = core::write_program(spec, graph, spec.run, nullptr, nullptr, "x", &on);
    auto real = spec.run;
    real.behind = "real";
    CHECK(core::write_program(spec, graph, real, motor, nullptr, "x", &on).sketch == alone.sketch);
    // with the model behind them it would be this station in the program, which isn't written yet
    CHECK_THROWS_WITH(core::write_program(spec, graph, spec.run, motor, nullptr, "x", &on),
                      Catch::Matchers::ContainsSubstring("choose Real pins"));
  }
}

namespace {
// A block of a station's own, which a program written elsewhere has no code of.
struct Gust final : tk::Block {
  tk::Values step(const tk::Context&, const tk::Values&) override { return {{"y", 1.0}}; }
};
}  // namespace

TEST_CASE("The station's objects, and what only feeds them, are behind the pins and not in the program") {
  static const tk::Registry theirs = [] {
    tk::Registry r = tk::builtins();
    motor_rig::add(r);
    r.add(tk::define_block<Gust>("rigs",
                                 {.type = "gust", .label = "Gust", .kind = tk::Kind::Source, .outputs = {{"y"}}}));
    return r;
  }();
  static const tk::Catalog whole = rig::catalog_of(theirs);
  // the same station, to a program that has the built-in blocks and the station's catalog message alone
  static tk::Registry ours = tk::builtins();
  static const tk::Catalog described = tk::described_catalog(tk::catalog_message(whole), ours);

  const json motor = {{"objects", {{{"id", "rig"}, {"type", "motor_rig"}}}}};
  const json pins = json::array({node("half", "constant", {{"value", 0.5}}), node("rig", "motor_rig")});
  json nodes = pins;
  nodes.push_back(node("push", "gust"));
  const json graph = flow(nodes, {{"half.y", "rig.D9"}, {"push.y", "rig.load"}});
  const json alone = flow(pins, {{"half.y", "rig.D9"}});

  for (const tk::Target& board : boards()) {
    if (std::ranges::find(board.pins.pwm, "D9") == board.pins.pwm.end()) continue;
    const core::ProgramBoard on{board};
    for (const tk::Catalog* catalog : {&whole, &described}) {
      const auto spec = station(*catalog, "rk4");
      auto real = spec.run;
      real.behind = "real";
      const auto write = [&](const json& of, const core::RunSettings& settings) {
        return core::write_program(spec, of, settings, motor, nullptr, "x", &on).sketch;
      };
      CHECK(write(graph, real) == write(alone, real));
      // the block goes and its pins stay
      CHECK_THAT(write(alone, real), Catch::Matchers::ContainsSubstring("pwmPin(D9);"));
      CHECK_THROWS_WITH(write(graph, spec.run), Catch::Matchers::ContainsSubstring("choose Real pins"));

      // a station without pins is as it was
      const json none = flow(json::array({node("k", "constant"), node("rig", "plain_rig")}), {{"k.y", "rig.duty"}});
      const json plain = {{"objects", {{{"id", "rig"}, {"type", "plain_rig"}}}}};
      CHECK_THROWS_WITH(core::write_program(spec, none, spec.run, plain, nullptr, "x", &on),
                        "rig: acts on a station object, which is on this computer");
    }
    // the station's own block has no code where only its catalog is
    const json own =
        flow(json::array({pins[0], node("pwm", "pwm_out", {{"pin", "D9"}}), node("push", "gust"), scope("see")}),
             {{"half.y", "pwm.u"}, {"push.y", "see.a"}});
    const auto spec = station(described, "rk4");
    CHECK_THROWS_WITH(core::write_program(spec, own, spec.run, nullptr, nullptr, "x", &on),
                      "push: Gust can't run on a board");
  }
  // a built-in block with the station's own default keeps it, and its code
  static tk::Registry plain = tk::builtins();
  static const tk::Catalog tuned = tk::described_catalog(
      tk::catalog_message(
          tk::load_descriptor("domain = \"t\"\n[[blocks]]\nuse = \"math/gain\"\ndefaults = { k = -1 }\n")),
      plain);
  REQUIRE(tuned.find("gain"));
  CHECK(tuned.find("gain")->def.params.front().default_value == -1);
  CHECK(static_cast<bool>(tuned.find("gain")->from->code));
}

TEST_CASE("What only the model has is left out of a program, and a pin that would need it is refused by its name") {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    motor_rig::add(r);
    return r;
  }();
  static const tk::Catalog catalog = rig::catalog_of(registry);
  const auto spec = station(catalog, "rk4");
  const json motor = {{"objects", {{{"id", "rig"}, {"type", "motor_rig"}}}}};
  const json half = node("half", "constant", {{"value", 0.5}}), rigs = node("rig", "motor_rig"),
             see = node("see", "scope", {{"inputs", 2}}), twice = node("twice", "gain", {{"k", 2}});
  // the flow's half on D9; a push on the shaft; the shaft's speed, doubled, beside what D2 reads
  const json watched = flow(json::array({half, rigs, see, twice, node("push", "constant")}), {{"half.y", "rig.D9"},
                                                                                              {"push.y", "rig.load"},
                                                                                              {"rig.speed", "twice.u"},
                                                                                              {"twice.y", "see.a"},
                                                                                              {"rig.D2", "see.b"}});
  const json on_pins = flow(json::array({half, rigs, see}), {{"half.y", "rig.D9"}, {"rig.D2", "see.b"}});
  const auto nodes = [](const json& graph) {
    std::set<std::string> out;
    for (const auto& n : graph.at("nodes")) out.insert(n.at("id").get<std::string>());
    return out;
  };
  const auto into = [](const json& graph, const std::string& id) {
    std::set<std::string> out;
    for (const auto& e : graph.at("edges"))
      if (e.at("to")[0] == id) out.insert(e.at("from")[0].get<std::string>() + " " + e.at("to")[1].get<std::string>());
    return out;
  };

  for (const tk::Target& board : boards()) {
    if (std::ranges::find(board.pins.pwm, "D9") == board.pins.pwm.end() || board.library.pins.empty()) continue;
    const core::ProgramBoard on{board};
    auto real = spec.run;
    real.behind = "real";
    const auto write = [&](const json& of) { return core::write_program(spec, of, real, motor, nullptr, "x", &on); };
    const auto program = write(watched);
    CHECK(program.sketch == write(on_pins).sketch);
    CHECK(program.signals == std::vector<std::pair<std::string, std::string>>{{"see", "b"}});
    CHECK_THROWS_WITH(write(flow(json::array({rigs, twice}), {{"rig.speed", "twice.u"}, {"twice.y", "rig.D9"}})),
                      "speed is not on a pin");

    // a Scope that reads nothing but the model is not in the program
    const json unseen =
        flow(json::array({half, rigs, see, twice}),
             {{"half.y", "rig.D9"}, {"rig.speed", "twice.u"}, {"twice.y", "see.a"}, {"rig.speed", "see.b"}});
    CHECK(write(unseen).signals.empty());

    // behind the pins, the computer has the station and what only it has, and shows what the board doesn't send
    const core::ProgramBoard behind{.target = board, .model = true};
    auto objects = core::make_station(motor, catalog);
    const auto side = [&](const json& of) {
      const auto joined = core::with_pin_blocks(of, catalog, objects);
      return core::model_side(*joined, core::write_program(spec, of, spec.run, motor, nullptr, "x", &behind));
    };
    // only a program with a model behind its pins says which blocks it holds
    const auto holds_see = [&](const json& of) {
      const auto written = core::write_program(spec, of, spec.run, motor, nullptr, "x", &behind);
      return std::ranges::find(written.blocks, "see") != written.blocks.end();
    };
    CHECK(holds_see(watched));
    CHECK_FALSE(holds_see(unseen));
    const json computed = side(watched);
    CHECK(nodes(computed) == std::set<std::string>{"rig", "~D9 rig", "~D2 rig", "push", "twice", "see", "~board"});
    CHECK(into(computed, "see") == std::set<std::string>{"twice a"});
    CHECK(into(side(unseen), "see") == std::set<std::string>{"twice a", "rig b"});
    // what a block of the program gives to the model is worked out on both sides
    const json loaded = side(flow(json::array({half, rigs}), {{"half.y", "rig.D9"}, {"half.y", "rig.load"}}));
    CHECK(nodes(loaded).contains("half"));
    CHECK(into(loaded, "rig") == std::set<std::string>{"half load", "~D9 rig D9"});
  }
}

TEST_CASE("The target's commands build each block's program with the board's library") {
  for (const tk::Target& board : boards()) {
    const auto tools = tools_of(board);
    if (!tools) SKIP("PAPERBOAT_TEST_TOOLS names no folder with the board's tools");
    std::map<std::string, json> flows = {{"a control loop", motor_loop(board).graph},
                                         {"every block", pins_of_a_board(board)}};
    for (const auto& [block, bench] : each_block(board)) flows[block] = bench.graph;
    for (const auto& [name, graph] : flows)
      for (const bool model : {false, true}) {
        if (model && board.library.pins.empty()) continue;
        DYNAMIC_SECTION(board.id << " " << name << (model ? " with a model" : "")) {
          const auto program = write(graph, "rk4", board, model);
          const std::filesystem::path dir = temporary(),
                                      math = std::filesystem::path(PAPERBOAT_PROGRAM_DIR) / "simplicial_math.h";
          core::write_board_folder(board, program.sketch, {{"simplicial_math.h", read(math)}}, dir, model);
          std::string said;  // what the board's tools printed: a function the library lacks is named there
          try {
            const auto image = core::build_board(board, *tools, dir, core::BoardWay::small,
                                                 [&](const std::string& line) { said += line + "\n"; });
            CHECK(std::filesystem::file_size(image.image) > 0);
          } catch (const core::BoardRefusal& why) {
            FAIL(why.what() << "\n" << said);
          }
          std::filesystem::remove_all(dir);
        }
      }
  }
}

// what may be done with a program travels in the program itself
TEST_CASE("A program written for a board begins with the board's notice") {
  for (const tk::Target& board : boards()) {
    if (board.notice.empty()) continue;
    DYNAMIC_SECTION(board.id) {
      CHECK(write(pins_of_a_board(board), "rk4", board).sketch.find("\n// " + board.notice + "\n") !=
            std::string::npos);
    }
  }
}

TEST_CASE("The programs a package's own tests run") {
  const char* folder = std::getenv("PAPERBOAT_TEST_PROGRAMS");
  if (!folder || !*folder) SKIP("PAPERBOAT_TEST_PROGRAMS names no folder");
  std::filesystem::create_directories(folder);
  const tk::Target board = boards().front();
  // the order the board sends each program's signals in
  const std::vector<std::tuple<std::string, json, std::vector<std::string>>> programs = {
      {"written_pins", pins_of_a_board(board), {"s_distance", "s_speed", "s_angle", "s_dim", "s_lamp", "s_arm"}},
      {"written_motor", motor_loop(board).graph, {"s_target", "s_speed", "s_angle", "s_drive"}}};
  for (const auto& [name, graph, order] : programs) {
    INFO(name);
    const auto program = write(graph, "rk4", board);
    std::vector<std::string> shown;
    for (const auto& [monitor, port] : program.signals) shown.push_back(monitor);
    CHECK(shown == order);
    std::ofstream out(std::filesystem::path(folder) / (name + ".cpp"));
    out << program.sketch;
    REQUIRE(out.good());
  }
}
