// A flow written as a program (codegen/codegen.hpp): built with this computer's compiler and run, it gives what the
// simulation gives, block for block and step for step. Every block type with code is tried here on its own, so a new
// one needs no test of its own: a line in kVariants for each setting that changes its program is enough.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>  // mkdtemp, where a Mac declares it

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "flow_run.hpp"
#include "paperboat/codegen/codegen.hpp"
#include "paperboat/core/executor.hpp"
#include "paperboat/toolkit/number.hpp"
#include "paperboat/toolkit/plugin_wire.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;
using Catch::Matchers::ContainsSubstring;
using flow_run::node;
using flow_run::wire;

namespace {

// The settings each block type is tried with besides its defaults.
const std::map<std::string, std::vector<json>> kVariants = {
    {"constant", {{{"value", -2.5}}, {{"form", "boolean"}, {"value", true}}}},
    {"gain", {{{"k", -2.5}}}},
    {"sum", {{{"signs", "-+"}}, {{"signs", "+-+"}}, {{"signs", "-"}}}},
    {"saturation", {{{"min", -0.3}, {"max", 0.4}}}},
    {"step", {{{"at", 0.3}, {"value", -1.5}}}},
    {"function",
     {{{"f", "a * b + max(a, 0.5) - abs(b) ^ 2 / 3 % 2 + min(a, b) + -a - -2"}},
      {{"f", "a > b && !(a <= -0.5) || b >= 2 ? clamp(b, -0.5, 0.5) + sign(a) : frac(b) + floor(a) + ceil(b)"}},
      {{"f", "exp(-a*a) + sqrt(abs(b)) + tanh(a) + atan2(a, b + 3) + log(abs(a) + 1) + log10(abs(b) + 1) + cos(a)"}},
      {{"f", "tan(b/3) + asin(clamp(a/3,-1,1)) + acos(clamp(b/3,-1,1)) + atan(a) + sinh(b) + cosh(a) + sin(b)"}},
      {{"f", "pow(abs(a), 1.5) + mod(a, 0.7) + pi * e - round(a * 3) + (a == 0) + (b != 0)"}},
      {{"f", "sin(2 * pi * t) + 0.5 * t"}},
      {{"f", "a * cos(b) + max(t, 1)"}}}},
    // in z: with and without a direct term, a last state both coefficients leave at 0, no state at all, and sample
    // times of their own
    {"transfer_fn",
     {{{"num", "2"}, {"den", "1 0.8 4"}},
      {{"num", "1 2"}, {"den", "1 3"}},
      {{"den", "0.2 1"}},
      {{"domain", "z"}, {"num", "0.1"}, {"den", "1 -0.9"}},
      {{"domain", "z"}, {"num", "0.02 0.04 0.02"}, {"den", "1 -1.56 0.64"}},
      {{"domain", "z"}, {"num", "0.5 0.2 0.1 0"}, {"den", "1 -0.3 0.02 0"}},
      {{"domain", "z"}, {"num", "3"}, {"den", "1"}},
      {{"domain", "z"}, {"num", "0.2"}, {"den", "1 -0.8"}, {"sample_time", 0.05}},
      {{"domain", "z"}, {"num", "0.3 0.1"}, {"den", "1 -0.6"}, {"sample_time", 0.03}}}},
    {"pid",
     {{{"kp", 2}, {"ki", 3}},
      {{"kp", 2}, {"ki", 3}, {"kd", 0.1}, {"n", 20}},
      {{"kp", 2}, {"ki", 3}, {"kd", 0.05}},
      {{"kp", 4}, {"ki", 8}, {"u_min", -0.5}, {"u_max", 0.5}},
      {{"kp", 4}, {"ki", 8}, {"u_min", -0.5}, {"u_max", 0.5}, {"anti_windup", "back_calc"}, {"kt", 3}},
      {{"kp", 4}, {"ki", 8}, {"u_min", -0.5}, {"u_max", 0.5}, {"anti_windup", "none"}},
      {{"ki", 2}, {"kd", 0.1}, {"u_min", -1}, {"u_max", 1}},
      {{"kp", 1}, {"ki", 1}, {"kd", 0.1}, {"n", 20}, {"external_gains", true}}}},
    {"zpk",
     {{{"zeros", "-2"}, {"poles", "-1 -3+2j -3-2j"}, {"gain", 4}},
      {{"domain", "z"}, {"zeros", "0.5"}, {"poles", "0.8 0.6+0.2j 0.6-0.2j"}, {"gain", 0.1}}}},
    {"arithmetic", {{{"op", "-"}}, {{"op", "*"}}, {{"op", "/"}}, {{"op", "%"}}, {{"op", "^"}}}},
    {"round", {{{"mode", "floor"}}, {{"mode", "ceil"}}, {{"mode", "truncate"}}}},
    {"min_max", {{{"mode", "max"}}, {{"inputs", 3}}, {{"mode", "max"}, {"inputs", 4}}, {{"inputs", 1}}}},
    {"clamp", {{{"min", 0.2}, {"max", 0.9}}, {{"min", 1}, {"max", -0.2}}}},
    {"deadband", {{{"width", 0.45}}}},
    {"threshold", {{{"level", 0.6}}}},
    {"signal_switch",
     {{{"threshold", 0.3}}, {{"criterion", "u2 > threshold"}, {"threshold", -0.2}}, {{"criterion", "u2 != 0"}}}},
    {"map_range",
     {{{"in_min", -1}, {"in_max", 2}, {"out_min", 5}, {"out_max", -5}},
      {{"in_min", 0.2}, {"in_max", 0.6}, {"clamp", true}},
      {{"in_min", 1}, {"in_max", 1}, {"out_min", 3}}}},
    {"compare", {{{"op", ">="}}, {{"op", "<"}}, {{"op", "<="}}, {{"op", "=="}}, {{"op", "!="}}}},
    {"in_range", {{{"min", 0.1}, {"max", 1}, {"inclusive_min", false}, {"inclusive_max", false}}}},
    {"and", {{{"inputs", 3}}, {{"inputs", 1}}}},
    {"or", {{{"inputs", 3}}}},
    {"variable", {{{"name", "on"}}}},
    {"sine", {{{"amplitude", 2}, {"frequency", 3}, {"phase", 0.5}, {"offset", -0.2}}}},
    {"ramp", {{{"start", 0.35}, {"slope", -2}}}},
    // its edges, and a Pulse's, on steps: one between two steps comes a step later on a board
    {"square", {{{"amplitude", 0.7}, {"frequency", 2.5}}, {{"frequency", 25}}}},
    {"pulse", {{{"amplitude", 3}, {"period", 0.4}, {"width", 30}, {"delay", 0.1}}, {{"period", 0.04}}}},
    {"ease", {{{"shape", "in"}}, {{"shape", "out"}}, {{"shape", "linear"}}}},
    {"integrator",
     {{{"initial", 0.7}},
      {{"limit", true}, {"lower", -0.2}, {"upper", 0.3}},
      {{"limit", true}, {"lower", 0.3}, {"upper", -0.2}, {"initial", 2}}}},
    {"state_space",
     {{{"A", "-2"}, {"B", "3"}, {"C", "1.5"}, {"D", "0.5"}, {"x0", "0.2"}},
      {{"A", "0 1; -4 -1.2"}, {"B", "0; 4"}, {"C", "1 0"}, {"x0", "0.5; -1"}},
      // in z: one state; states written in place; a row that reads what an earlier one was; a state that stays
      {{"domain", "z"}, {"A", "0.9"}, {"B", "0.1"}, {"C", "2"}, {"x0", "0.5"}},
      {{"domain", "z"}, {"A", "1 0.1; 0 1"}, {"B", "0.005; 0.1"}, {"C", "1 0"}, {"D", "0.5"}, {"x0", "0.2; -0.3"}},
      {{"domain", "z"}, {"A", "0.8 0.3; -0.3 0.8"}, {"B", "0; 0.2"}, {"C", "1 0.5"}, {"x0", "0.5; -0.5"}},
      {{"domain", "z"}, {"A", "1 0; 0.05 0.5"}, {"B", "0; 0.5"}, {"C", "0 1"}, {"x0", "1; 0"}}}},
    {"derivative", {{{"tau", 0.1}}, {{"tau", 0.03}}}},
    // sample times of their own: whole numbers of the 10 ms step, and offsets that leave steps before the first hit
    {"zoh",
     {{{"sample_time", 0.01}},
      {{"sample_time", 0.01}, {"sample_offset", 0.02}},
      {{"sample_time", 0.03}, {"sample_offset", 0.07}}}},
    {"unit_delay",
     {{{"initial", 2}},
      {{"sample_time", 0.01}},
      {{"sample_time", 0.05}},
      {{"sample_time", 0.05}, {"sample_offset", 0.02}, {"initial", 2}}}},
    {"rate_transition",
     {{{"sample_time", 0.01}},
      {{"sample_time", 0.05}, {"initial", 2}},
      {{"sample_time", 0.05}, {"sample_offset", 0.02}, {"initial", -1}},
      {{"mode", "delay"}, {"sample_time", 0}},
      {{"mode", "delay"}, {"sample_time", 0.05}, {"initial", 0.5}},
      {{"mode", "delay"}, {"sample_time", 0.03}, {"sample_offset", 0.07}, {"initial", 2}}}},
    {"discrete_integrator",
     {{{"method", "backward"}},
      {{"sample_time", 0.05}},
      {{"method", "backward"}, {"sample_time", 0.2}, {"lower", -0.1}, {"upper", 0.2}},
      {{"method", "trapezoid"}, {"sample_time", 0.04}, {"sample_offset", 0.03}, {"initial", 0.4}},
      {{"lower", 0.1}, {"upper", 0.2}, {"sample_time", 0.02}, {"sample_offset", 0.06}},
      {{"method", "trapezoid"}, {"initial", 0.4}},
      {{"lower", -0.1}, {"upper", 0.2}},
      {{"method", "backward"}, {"lower", -0.1}, {"upper", 0.2}, {"initial", 1}}}},
    {"relay",
     {{{"on_at", 0.3}, {"off_at", 0.1}, {"on_value", 2}, {"off_value", -1}}, {{"on_at", -0.1}, {"off_at", -0.5}}}},
    // the Board's: nothing is pressed here, so each gives what it starts at
    {"switch", {{{"initial", false}}, {{"mode", "momentary"}}}},
    {"choice", {{{"options", "a, b, c"}, {"initial", 2}}}},
    {"slider", {{{"initial", 3}, {"step", "0.5"}}, {{"from", 1}, {"to", 2}, {"initial", 9}}}},
    {"knob", {{{"from", -5}, {"to", 5}, {"initial", -2}}}},
    {"lamp",
     {{{"op", ">="}},
      {{"op", "<"}},
      {{"op", "<="}},
      {{"op", "=="}},
      {{"op", "!="}},
      {{"latch", true}},
      {{"threshold", 0.3}, {"latch", true}}}},
};

// What a block type needs to be made at all: in every variant, under the variant's own settings.
const std::map<std::string, json> kNeeded = {{"variable", {{"name", "level"}}}};

const json kVariables = json::array({{{"name", "level"}, {"type", "number"}, {"value", 0.35}},
                                     {{"name", "on"}, {"type", "boolean"}, {"value", true}},
                                     {{"name", "word"}, {"type", "text"}, {"value", "hello"}}});

const tk::Catalog& catalog() {
  static const auto all = tk::load_descriptor(
      "domain = \"f\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"discrete\", \"board\", \"step\"]\n",
      tk::builtins());
  return all;
}

core::Station station() {
  return {.engine = "test", .catalog = &catalog(), .run = {.dt = 0.01, .duration = 2, .real_time = false}};
}

// What goes out after each step: a row a step, a number for each signal.
using Rows = std::vector<std::vector<double>>;

// The simulation's: what each of the program's signals (a monitor's input) showed at each step. The run keeps its steps
// whole unless `crossings`: it would end one where a Saturation crosses a limit inside a loop, which no board can, and
// that difference is tried on its own below. A block with a limit or a switching point is compared like every other.
// A signal shows nothing before the first hit of a block that gives nothing until then (a Zero-order hold with a
// sample_offset): the board sends 0, what a block reads there. `between`: a flow of blocks with sample times of their
// own alone, which the run steps from hit to hit: a signal then shows at the steps between what it showed last.
Rows simulate(const json& graph, const core::RunSettings& settings, const core::Program& program, const json& variables,
              bool crossings = false, const tk::Catalog* own = nullptr, bool between = false) {
  std::map<std::string, std::vector<std::pair<std::size_t, double>>> shown;  // (step, value)
  std::string errors;
  auto spec = station();
  spec.run = settings;
  if (own) spec.catalog = own;
  const std::stop_source stop;
  core::Run run(
      "r", spec, settings,
      [&](const json& m) {
        if (m["type"] == "signal") {
          const double t = m["t"].get<double>(), k = std::round(t / settings.dt);
          if (std::abs(t - k * settings.dt) <= 1e-9 * std::max(1.0, t))
            shown[m["node"].get<std::string>()].emplace_back(static_cast<std::size_t>(k), m["v"].get<double>());
        }
        if (m["type"] == "log" && m["level"] == "error") errors += m["text"].get<std::string>() + "\n";
      },
      [] { return tk::KeySet{}; }, stop.get_token());
  if (!crossings) run.keep_whole_steps();
  const std::string status = run.go(graph, nullptr, variables);
  INFO(errors);
  REQUIRE(status == "done");
  Rows rows(static_cast<std::size_t>(std::lround(settings.duration / settings.dt)) + 1);
  // The column of the monitor on what `block` gives, for a block that shows that on the Board too (a Lamp).
  const auto watched = [&](const std::string& block) -> std::optional<std::size_t> {
    for (const auto& edge : graph["edges"])
      for (std::size_t i = 0; i < program.signals.size(); ++i)
        if (edge["from"][0] == block && edge["to"][0] == program.signals[i].first) return i;
    return std::nullopt;
  };
  for (const auto& [monitor, port] : program.signals) {
    const auto& at = shown[monitor];
    REQUIRE_FALSE(at.empty());
    // A Lamp's own is said at the Board's rate, not at each step: what it said is checked against the monitor on its
    // output, which hears every step, and the program is compared with that one. A program puts it after those.
    if (const auto column = watched(monitor)) {
      for (const auto& [k, v] : at) CHECK(v == rows[k][*column]);
      for (auto& row : rows) row.push_back(row[*column]);
      continue;
    }
    if (!between) REQUIRE(at.size() == rows.size() - at.front().first);  // a sample at each step from its first on
    for (std::size_t k = 0, i = 0; k < rows.size(); ++k) {
      while (i + 1 < at.size() && at[i + 1].first <= k) ++i;
      rows[k].push_back(k < at.front().first ? 0.0 : at[i].second);
    }
  }
  return rows;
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

// The program built as the tools that open a kept sketch build it (gnu++11) and as C++17, warnings as errors and no C++
// library, then run for `steps` steps. `changed`: values a computer writes before the first step, as "place number …".
// `from`: the first step whose values come back; the ones before it run all the same.
Rows build_and_run(const core::Program& program, long steps, const std::string& changed = {}, long from = 0) {
  const std::filesystem::path codegen = PAPERBOAT_CODEGEN_DIR;
  std::string name = (std::filesystem::temp_directory_path() / "paperboat-codegen-XXXXXX").string();
  REQUIRE(mkdtemp(name.data()));
  const std::filesystem::path dir = name;
  std::ofstream(dir / "sketch.cpp") << program.sketch;
  INFO(program.sketch);
  const std::string cxx =
      quoted(PAPERBOAT_CXX) +
      // a block whose output nothing reads keeps its line, so the program reads as the flow does
      " -O2 -ffp-contract=off -Wall -Wextra -Werror -Wno-unused-variable -Wdouble-promotion -nostdinc++ -I" +
      quoted(codegen) + " -I" + quoted(PAPERBOAT_PROGRAM_DIR);
  for (const char* standard : {"c++17", "gnu++11"})
    shell(cxx + " -std=" + standard + " -include " + quoted(codegen / "board_names.h") + " -c " +
              quoted(dir / "sketch.cpp") + " -o " + quoted(dir / "sketch.o"),
          dir / "log");
  shell(quoted(PAPERBOAT_CXX) + " -I" + quoted(codegen) + " " + quoted(dir / "sketch.o") + " " +
            quoted(codegen / "board.cpp") + " -o " + quoted(dir / "program"),
        dir / "log");
  shell(quoted(dir / "program") + " " + std::to_string(from) + ":" + std::to_string(steps) + " " + changed,
        dir / "out");
  Rows rows;
  std::ifstream out(dir / "out");
  for (std::string line; std::getline(out, line);) {
    std::istringstream numbers(line);
    auto& row = rows.emplace_back();
    for (std::string number; numbers >> number;) row.push_back(std::strtod(number.c_str(), nullptr));
  }
  std::filesystem::remove_all(dir);
  return rows;
}

// Within float's reach of the simulation's 64-bit numbers.
void same(const Rows& simulated, const Rows& program, const core::Program& of, double dt) {
  REQUIRE(program.size() == simulated.size());
  for (std::size_t k = 0; k < simulated.size(); ++k) {
    REQUIRE(program[k].size() == simulated[k].size());
    for (std::size_t i = 0; i < simulated[k].size(); ++i) {
      const double a = simulated[k][i], b = program[k][i];
      // 1 / 0 is Inf and 0 / 0 NaN in both
      if (a == b || (std::isnan(a) && std::isnan(b)) || std::abs(a - b) <= 1e-4 * std::max(1.0, std::abs(a))) continue;
      INFO(of.sketch);
      FAIL("signal " << i << " at " << static_cast<double>(k) * dt << " s: simulated " << a << ", the program " << b);
    }
  }
}

// `graph` written, built and run, against its simulation.
tk::Target a_board(std::size_t signals) {
  tk::Target board;
  board.short_name = "Mk2";
  board.signals = signals;
  board.step = {.min = 0.001, .max = 60, .unit = 0.001, .run_max = 60};
  // the pins the stand-in blocks for hardware below are on
  board.pins = {.analog = {"A0", "A1"}, .digital = {"2", "3", "12", "13"}, .pwm = {"3", "9"}, .interrupt = {"2", "3"}};
  return board;
}

core::Program compare(const json& graph, const json& settings = nullptr, const json& variables = nullptr,
                      const core::ProgramBoard* board = nullptr) {
  auto spec = station();
  auto run = spec.run;
  if (!settings.is_null()) {
    run.solver = settings.value("solver", run.solver);
    run.solver_options.sub_steps = settings.value("sub_steps", run.solver_options.sub_steps);
    run.dt = settings.value("dt", run.dt);
  }
  const auto program = core::write_program(spec, graph, run, nullptr, variables, "a test flow", board);
  const auto steps = std::lround(run.duration / run.dt);
  REQUIRE_FALSE(program.signals.empty());
  same(simulate(graph, run, program, variables), build_and_run(program, steps), program, run.dt);
  return program;
}

json flow(json nodes, json edges) {
  return {{"flow", "signal"}, {"nodes", std::move(nodes)}, {"edges", std::move(edges)}};
}

// A Scope on each of `outputs` ("motor.y").
void watch(json& graph, const std::vector<std::string>& outputs) {
  for (const auto& output : outputs) {
    const std::string scope = "watch-" + std::to_string(graph["nodes"].size());
    graph["nodes"].push_back(node(scope, "scope", {{"inputs", 1}}));
    graph["edges"].push_back(wire(output, scope + ".a"));
  }
}

// The loop of the first blocks: a set point, a PID and a first-order model of a motor, its drive limited.
json motor_loop(const json& pid = {{"kp", 2}, {"ki", 5}, {"u_min", -3}, {"u_max", 3}}) {
  json graph = flow({node("target", "step", {{"at", 0.2}}), node("knob", "constant", {{"value", 0.5}}),
                     node("wanted", "sum"), node("error", "sum", {{"signs", "+-"}}), node("controller", "pid", pid),
                     node("drive", "saturation", {{"min", 0}, {"max", 1.1}}), node("volts", "gain", {{"k", 1.5}}),
                     node("motor", "transfer_fn", {{"num", "1"}, {"den", "0.5 1"}})},
                    {wire("target.y", "wanted.a"), wire("knob.y", "wanted.b"), wire("wanted.y", "error.a"),
                     wire("motor.y", "error.b"), wire("error.y", "controller.e"), wire("controller.u", "drive.u"),
                     wire("drive.y", "volts.u"), wire("volts.y", "motor.u")});
  watch(graph, {"motor.y", "controller.u", "volts.y"});
  return graph;
}

std::string refusal(const json& graph, const json& settings = nullptr, const json& variables = nullptr) {
  auto spec = station();
  auto run = spec.run;
  if (!settings.is_null()) {
    run.solver = settings.value("solver", run.solver);
    run.dt = settings.value("dt", run.dt);
  }
  try {
    core::write_program(spec, graph, run, nullptr, variables);
  } catch (const core::ProgramError& err) {
    return err.what();
  }
  return "";
}

}  // namespace

TEST_CASE("A loop written as a program gives what its simulation gives, with each solver of fixed steps") {
  for (const json& settings : {json{{"solver", "euler"}}, json{{"solver", "rk2"}}, json{{"solver", "rk4"}},
                               json{{"solver", "rk4"}, {"sub_steps", 3}}, json{{"dt", 0.002}}}) {
    INFO(settings.dump());
    compare(motor_loop(), settings);
  }
}

// The second difference a program has from the simulation, besides a jump between two steps: inside a loop the run
// ends a step where the Saturation crosses its limit. With a motor as fast as 50 ms at steps of 10 ms that was 0.8 % at
// its worst when measured.
TEST_CASE("A loop through an engaged Saturation is within 1 % of the simulation as it runs") {
  json graph = motor_loop();
  for (auto& n : graph["nodes"])
    if (n["id"] == "motor") n["params"]["den"] = "0.05 1";
  auto spec = station();
  const auto program = core::write_program(spec, graph, spec.run);
  const auto built = build_and_run(program, 200);
  same(simulate(graph, spec.run, program, nullptr), built, program, spec.run.dt);  // whole steps: as close as ever
  const auto simulated = simulate(graph, spec.run, program, nullptr, true);
  double worst = 0;
  for (std::size_t k = 0; k < simulated.size(); ++k)
    for (std::size_t i = 0; i < simulated[k].size(); ++i)
      worst = std::max(worst, std::abs(simulated[k][i] - built[k][i]) / std::max(1.0, std::abs(simulated[k][i])));
  CHECK(worst < 0.01);
  CHECK(worst > 1e-4);  // the run did end steps early, or this case tries nothing
}

TEST_CASE("A program reads as the flow does: its values, then a line for each block, named after it") {
  auto spec = station();
  const auto program = core::write_program(spec, motor_loop(), spec.run, nullptr, nullptr, "motor.psf");
  CHECK(program.sketch == R"(// Made by Simplicial from motor.psf.
#include "simplicial.h"       // the board's: timer and computer
#include "simplicial_math.h"  // what the blocks call

const float DT = 0.01f;  // s, one step

// values you can change while it runs
static float target_at = 0.2f;
static float target_value = 1.0f;
static float knob = 0.5f;
static float controller_kp = 2.0f;
static float controller_ki = 5.0f;
static float controller_kd = 0.0f;
static float controller_u_min = -3.0f;
static float controller_u_max = 3.0f;
static float drive_min = 0.0f;
static float drive_max = 1.1f;
static float volts_k = 1.5f;

static simplicial::Reached target_state(DT);
static simplicial::Pid controller_state(0.0f, &controller_u_min, &controller_u_max, simplicial::CLAMP, nullptr);
static float state[3];  // what the solver integrates

static float* const VALUES[] = {&target_at, &target_value, &knob, &controller_kp, &controller_ki, &controller_kd, &controller_u_min, &controller_u_max, &drive_min, &drive_max, &volts_k};
static float SIGNALS[3];  // 0: motor, 1: controller, 2: volts
const uint32_t PROGRAM = )" + program.sketch.substr(program.sketch.find("0x"), 12) +
                              R"(;

static void blocks(float, float* x, float* dx, bool sample) {
  const float target = target_state.on() != 0.0f ? target_value : 0.0f;
  const float motor = 2.0f * x[0];
  const float wanted = target + knob;
  const float error = wanted - motor;
  const float controller = controller_state.out(error, &x[1], controller_kp, controller_kd);
  const float drive = simplicial::limit(controller, drive_min, drive_max);
  const float volts = volts_k * drive;
  dx[0] = volts - 2.0f * x[0];
  controller_state.rates(error, &x[1], controller_kp, controller_ki, controller_kd, &dx[1]);
  if (sample) SIGNALS[0] = motor;
  if (sample) SIGNALS[1] = controller;
  if (sample) SIGNALS[2] = volts;
}

void step(float seconds) {
  target_state.step(target_at);
  simplicial::rk4<3>(blocks, seconds, DT, state);
}

void setup() {
  computer.begin(PROGRAM, VALUES, 11, SIGNALS, 3);
  timer.every(DT);
}

void loop() {
  if (timer.due()) step(timer.seconds());
}
)");
  CHECK(program.values == std::vector<std::pair<std::string, std::string>>{{"target", "at"},
                                                                           {"target", "value"},
                                                                           {"knob", "value"},
                                                                           {"controller", "kp"},
                                                                           {"controller", "ki"},
                                                                           {"controller", "kd"},
                                                                           {"controller", "u_min"},
                                                                           {"controller", "u_max"},
                                                                           {"drive", "min"},
                                                                           {"drive", "max"},
                                                                           {"volts", "k"}});
}

TEST_CASE("A value a computer changes is the value of that block's setting") {
  auto spec = station();
  // the program of `graph` with `param` of `id` written as `value` before its first step, against the simulation of the
  // flow that has that setting: a gain, a limit, a jump's time and its value
  const auto changed = [&](json graph, const std::string& id, const std::string& param, double value) {
    INFO(id << "." << param << " = " << value);
    const auto program = core::write_program(spec, graph, spec.run);
    const auto at = std::ranges::find(program.values, std::pair<std::string, std::string>{id, param});
    REQUIRE(at != program.values.end());
    const auto built =
        build_and_run(program, 200, std::to_string(at - program.values.begin()) + " " + tk::number_text(value));
    const auto before = simulate(graph, spec.run, program, nullptr);
    for (auto& n : graph["nodes"])
      if (n["id"] == id) n["params"][param] = value;
    const auto after = simulate(graph, spec.run, program, nullptr);
    CHECK(before != after);  // the setting tells on this flow
    same(after, built, program, spec.run.dt);
  };
  changed(motor_loop(), "volts", "k", 0.25);
  changed(motor_loop(), "drive", "max", 0.6);
  changed(motor_loop(), "drive", "min", 0.75);
  changed(motor_loop(), "controller", "u_max", 1.5);
  changed(motor_loop(), "target", "at", 0.75);
  changed(motor_loop(), "target", "value", 0.25);
  changed(motor_loop(), "controller", "u_min", 1.25);
  // back_calc's gain shows once the output has left its limit again
  changed(motor_loop({{"kp", 2}, {"ki", 5}, {"u_min", -2}, {"u_max", 2}, {"anti_windup", "back_calc"}, {"kt", 1}}),
          "controller", "kt", 8);
}

namespace {

// Whether an input takes something's place when wired: a setting's, or the run's time (`t`).
bool takes_over(const core::Node& it, const tk::PortDef& port) {
  return port.id == "t" || std::ranges::find(it.def.params, port.id, &tk::ParamDef::id) != it.def.params.end();
}

// A block of `type` with `params`, its ports as `it` has them: each input fed (a jump, a rise the solver integrates, a
// constant), but for one that takes something's place unless `wired`, and each output into something the solver
// integrates, so the block is asked between two steps too (but not a division, which starts by 0 here: the run stops at
// what is no number), with a Scope on each.
json alone(const core::Node& it, const std::string& type, const json& params, bool wired) {
  json graph = flow({node("jump", "step", {{"at", 0.5}, {"value", -0.7}}), node("go", "step", {{"at", 0.2}}),
                     node("rise", "transfer_fn", {{"num", "1.5"}, {"den", "0.3 1"}}),
                     node("flat", "constant", {{"value", 0.4}}), node("it", type, params)},
                    json::array({wire("go.y", "rise.u")}));
  const std::vector<std::string> feeds = {"rise.y", "jump.y", "flat.y"};
  for (std::size_t i = 0; i < it.def.inputs.size(); ++i)
    if (wired || !takes_over(it, it.def.inputs[i]))
      graph["edges"].push_back(wire(feeds[i % feeds.size()], "it." + it.def.inputs[i].id));
  const std::string op = params.value("op", "");
  const bool integrated = op != "/" && op != "%";
  std::vector<std::string> outputs;
  for (const auto& port : it.def.outputs) {
    if (port.id == "x" && type == "state_space") continue;  // a program doesn't give them
    if (port.id == "name" && type == "choice") continue;    // nor a text
    outputs.push_back("it." + port.id);
    if (!integrated) continue;
    const std::string after = "after_" + port.id;
    graph["nodes"].push_back(node(after, "transfer_fn", {{"den", "0.1 1"}}));
    graph["edges"].push_back(wire("it." + port.id, after + ".u"));
    outputs.push_back(after + ".y");
  }
  watch(graph, outputs);
  return graph;
}

// Each block type with code, with its defaults and its variants, as `tried(graph)`. An input named as a setting takes
// its place when wired, and a `t` the run's time: tried both ways, so the setting is a value too.
template <class F>
std::set<std::string> each_block(F&& tried) {
  std::set<std::string> types;
  for (const auto& entry : catalog().entries) {
    if (!entry.from || !entry.from->code) continue;
    const std::string type = entry.def.type;
    std::vector<json> variants = {json::object()};
    if (const auto more = kVariants.find(type); more != kVariants.end())
      variants.insert(variants.end(), more->second.begin(), more->second.end());
    for (const auto& variant : variants) {
      json params = kNeeded.contains(type) ? kNeeded.at(type) : json::object();
      params.update(variant);
      core::StationObjects objects;
      const auto ports =
          core::prepare_graph(flow(json::array({node("it", type, params)}), json::array()), catalog(), objects);
      const auto& it = ports.nodes.at("it");
      for (const bool wired : {true, false}) {
        if (!wired &&
            std::ranges::none_of(it.def.inputs, [&](const tk::PortDef& port) { return takes_over(it, port); }))
          continue;
        INFO(type << " " << params.dump() << (wired ? "" : ", its settings and t not wired"));
        types.insert(type);
        tried(alone(it, type, params, wired));
      }
    }
  }
  return types;
}

// The catalog with every block's code noted and done again, as a plugin module's is (plugin_wire.hpp).
const tk::Catalog& through_a_plugin() {
  static std::list<tk::Template> noted;
  static const tk::Catalog all = [] {
    tk::Catalog out = catalog();
    for (auto& entry : out.entries) {
      if (!entry.from || !entry.from->code) continue;
      const tk::Template* own = entry.from;
      noted.push_back(*own);
      noted.back().code = [own](tk::Code& block) {
        const std::string request = tk::plugin_wire::code_request(own->name, block);
        tk::plugin_wire::Reader in(request);
        CHECK(in.text() == own->name);
        tk::plugin_wire::write_code(tk::plugin_wire::note_code(*own, in), block);
      };
      entry.from = &noted.back();
    }
    return out;
  }();
  return all;
}

// A lamp, as a package's block for hardware: a line of setup() and one that runs once a step.
struct Lamp final : tk::Block {
  explicit Lamp(const tk::Values&) {}
  tk::Values step(const tk::Context&, const tk::Values& in) override {
    y = tk::get_or(in, "u");
    return outputs();
  }
  tk::Values outputs() const override { return {{"y", y}}; }
  double y = 0;
};

// Two pins of a board with a model in their place in a simulation: what goes in comes out, on the pin's stand-in or
// from it.
template <bool Writes>
struct PinStandIn final : tk::Block {
  explicit PinStandIn(const tk::Values&) {}
  tk::Values step(const tk::Context&, const tk::Values& in) override {
    y = tk::get_or(in, Writes ? "u" : "sim");
    return outputs();
  }
  tk::Values outputs() const override { return {{Writes ? "sim" : "y", y}}; }
  double y = 0;
};

const tk::Catalog& with_pins() {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    const auto pin = [](std::string id, std::string pins, std::string at) {
      return tk::ParamDef{.id = std::move(id), .type = "text", .default_text = std::move(at), .pins = std::move(pins)};
    };
    auto sense = tk::define_block<PinStandIn<false>>("f", {.type = "sense",
                                                           .label = "Analog pin",
                                                           .inputs = {{.id = "sim", .stand_in = true}},
                                                           .outputs = {{"y"}},
                                                           .params = {pin("pin", "analog", "A0")}});
    sense.code = [](tk::Code& c) {
      // its stand-in has no wire in a program: one that had it would not build
      c.out("y", c.wired("sim") ? c.in("sim") + " + no_such" : "analogIn(" + c.pin("pin") + ")");
    };
    r.add(std::move(sense));
    auto drive = tk::define_block<PinStandIn<true>>("f", {.type = "drive",
                                                          .label = "PWM pin",
                                                          .inputs = {{"u"}},
                                                          .outputs = {{.id = "sim", .stand_in = true}},
                                                          .params = {pin("pin", "pwm", "3")}});
    drive.code = [](tk::Code& c) {
      c.out("sim", c.in("u"));
      const std::string sample = c.sampling();
      c.after((sample.empty() ? std::string() : "if (" + sample + ") ") + "pwmOut(" + c.pin("pin") + ", " + c.in("u") +
              ");");
    };
    r.add(std::move(drive));
    auto two =
        tk::define_block<PinStandIn<false>>("f", {.type = "two",
                                                  .label = "Two pins",
                                                  .inputs = {{.id = "sim", .stand_in = true}},
                                                  .outputs = {{"y"}},
                                                  .params = {pin("a", "interrupt", "2"), pin("b", "digital", "3")}});
    two.code = [](tk::Code& c) { c.out("y", "0.0f"); };
    r.add(std::move(two));
    return r;
  }();
  static const tk::Catalog all = tk::load_descriptor(
      "domain = \"f\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"board\"]\n", registry);
  return all;
}

core::Station pin_station() {
  auto spec = station();
  spec.catalog = &with_pins();
  return spec;
}

// For `board`, or one with their pins.
core::Program on_pins(const json& graph, const core::RunSettings& settings, const core::ProgramBoard* board = nullptr) {
  static const tk::Target any = a_board(28);
  static const core::ProgramBoard own{.target = any};
  return core::write_program(pin_station(), graph, settings, nullptr, nullptr, {}, board ? board : &own);
}

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// A board with a step from 1 ms to a minute in whole ms, which sends `signals` signals.
const tk::Catalog& with_lamp() {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    auto lamp =
        tk::define_block<Lamp>("f", {.type = "lamp",
                                     .label = "Lamp pin",
                                     .inputs = {{"u"}},
                                     .outputs = {{"y"}},
                                     .params = {{.id = "pin", .type = "text", .default_text = "13", .pins = "digital"},
                                                {.id = "sample_time", .default_value = 0.0, .unit = "s"}}});
    lamp.code = [](tk::Code& c) {
      const std::string pin = c.pin("pin");
      c.setup("outputPin(" + pin + ");");
      c.out("y", c.in("u"));
      const std::string sample = c.sampling();
      c.after((sample.empty() ? std::string() : "if (" + sample + ") ") + "digitalOut(" + pin + ", " + c.in("u") +
              " > 0.5f);");
    };
    r.add(std::move(lamp));
    return r;
  }();
  static const tk::Catalog all =
      tk::load_descriptor("domain = \"f\"\nimport = [\"base\", \"signal\", \"continuous\", \"board\"]\n", registry);
  return all;
}

}  // namespace

TEST_CASE("Each block with code gives in a program what it gives in the simulation") {
  const auto tried = each_block([](const json& graph) { compare(graph, nullptr, kVariables); });
  // the first blocks, and what comes with their parents
  for (const char* type : {"constant", "step", "gain", "sum", "saturation", "pid", "transfer_fn"})
    CHECK(tried.contains(type));
  // math and logic
  for (const char* type :
       {"arithmetic",    "absolute",  "round",      "min_max",    "clamp",      "deadband",   "threshold",
        "signal_switch", "map_range", "lerp",       "deg_to_rad", "rad_to_deg", "wrap_angle", "angle_diff",
        "atan2",         "hypot",     "compare",    "in_range",   "and",        "or",         "not",
        "xor",           "if",        "to_boolean", "variable"})
    CHECK(tried.contains(type));
  for (const char* type : {"sine", "ramp", "square", "pulse", "clock", "function", "ease"}) CHECK(tried.contains(type));
  for (const char* type : {"switch", "choice", "slider", "knob", "key", "key_hold", "lamp"})
    CHECK(tried.contains(type));
  for (const char* type : {"integrator", "state_space", "derivative", "unit_delay", "zoh", "rate_transition",
                           "discrete_integrator", "relay"})
    CHECK(tried.contains(type));
  for (const auto& [type, _] : kVariants) CHECK(tried.contains(type));
}

TEST_CASE("A block's code gives the same program through a plugin's line") {
  auto spec = station();
  auto plugin = spec;
  plugin.catalog = &through_a_plugin();
  const auto tried = each_block([&](const json& graph) {
    const auto own = core::write_program(spec, graph, spec.run, nullptr, kVariables);
    const auto through = core::write_program(plugin, graph, spec.run, nullptr, kVariables);
    CHECK(through.sketch == own.sketch);
    CHECK(through.values == own.values);
  });
  CHECK(tried.contains("pid"));
}

TEST_CASE("No block is given a name that its board's file keeps for the board's C++") {
  const auto spec = station();
  const json graph = flow({node("millis", "constant", {{"value", 1.0}}), node("seen", "scope", {{"inputs", 1}})},
                          json::array({wire("millis.y", "seen.a")}));
  tk::Target target = a_board(2);
  const core::ProgramBoard board{.target = target};
  const auto written = [&] { return core::write_program(spec, graph, spec.run, nullptr, nullptr, {}, &board).sketch; };
  CHECK(written().find("static float millis = 1.0f;") != std::string::npos);
  CHECK(written().find("millis_block") == std::string::npos);
  target.library.reserved = {"millis"};
  CHECK(written().find("millis_block") != std::string::npos);
}

TEST_CASE("A block for hardware has its line of setup(), and once a step its own") {
  auto spec = station();
  spec.catalog = &with_lamp();
  const auto lit = [](const std::string& pin, double sample_time) {
    json graph = flow({node("go", "step", {{"at", 0.2}}), node("rise", "transfer_fn", {{"num", "1"}, {"den", "0.3 1"}}),
                       node("it", "lamp", {{"pin", pin}, {"sample_time", sample_time}})},
                      {wire("go.y", "rise.u"), wire("rise.y", "it.u")});
    watch(graph, {"it.y"});
    return graph;
  };
  const tk::Target target = a_board(28);
  const core::ProgramBoard board{.target = target};
  const auto write = [&](const json& graph) {
    return core::write_program(spec, graph, spec.run, nullptr, nullptr, {}, &board);
  };
  const auto with = [&](const std::string& pin) { return write(lit(pin, 0)); };
  const auto program = with("13");
  CHECK(program.sketch.find("void setup() {\n  outputPin(13);\n  computer.begin(") != std::string::npos);
  CHECK(program.sketch.find("\n  if (sample) digitalOut(13, rise > 0.5f);\n") != std::string::npos);
  // another pin is another program, though only setup() and the block's own line say it
  CHECK(with("12").sketch.substr(with("12").sketch.find("0x"), 12) !=
        program.sketch.substr(program.sketch.find("0x"), 12));
  const auto built = build_and_run(program, 100);
  REQUIRE(built.size() == 101);  // the step at 0 and each of the 100 after it
  CHECK(built.back().at(0) > 0.9);

  // with a sample time of its own, what it writes runs at its hits, though its code asks nothing about them
  const auto slow = write(lit("13", 0.05));
  CHECK(slow.sketch.find("static simplicial::Every every_5(5, 0);") != std::string::npos);
  CHECK(slow.sketch.find("\n  if (sample && every_5.now) it_held = rise;\n") != std::string::npos);
  CHECK(slow.sketch.find("\n  if (every_5.now) {\n    if (sample) digitalOut(13, rise > 0.5f);\n  }\n") !=
        std::string::npos);
  same(simulate(lit("13", 0.05), spec.run, slow, nullptr, false, spec.catalog), build_and_run(slow, 200), slow,
       spec.run.dt);
}

// What the walk above doesn't feed its blocks: a signal that is negative, zero and positive, halves to round, angles
// past a turn, a division by zero, and inputs nothing is wired to.
TEST_CASE("A boolean is what the simulation has it as, and numbers at the edges are the simulation's") {
  json graph = flow({node("down", "step", {{"at", 0.3}, {"value", -1}}),
                     node("up", "step", {{"at", 0.6}, {"value", 2}}),
                     node("swing", "sum"),
                     node("zero", "constant", {{"value", 0}}),
                     node("half", "constant", {{"value", -2.5}}),
                     node("odd", "constant", {{"value", 0.5}}),
                     node("turns", "constant", {{"value", 10}}),
                     node("back", "constant", {{"value", -7}}),
                     node("both", "and"),
                     node("any", "or"),
                     node("never", "not"),
                     node("one", "xor"),
                     node("which", "if"),
                     node("said", "to_boolean"),
                     node("unsaid", "to_boolean"),
                     node("same", "compare", {{"op", "=="}}),
                     node("high", "threshold", {{"level", 0}}),
                     node("kept", "signal_switch", {{"criterion", "u2 > threshold"}}),
                     node("bare", "and", {{"inputs", 3}}),
                     node("alone", "arithmetic"),
                     node("inf", "arithmetic", {{"op", "/"}}),
                     node("nan", "arithmetic", {{"op", "/"}}),
                     node("wrapped", "wrap_angle"),
                     node("turned", "angle_diff"),
                     node("near", "round"),
                     node("under", "round", {{"mode", "floor"}}),
                     node("over", "round", {{"mode", "ceil"}}),
                     node("cut", "round", {{"mode", "truncate"}}),
                     node("half-up", "round")},
                    {wire("down.y", "swing.a"),     wire("up.y", "swing.b"),      wire("swing.y", "both.a"),
                     wire("up.y", "both.b"),        wire("swing.y", "any.a"),     wire("up.y", "any.b"),
                     wire("swing.y", "never.u"),    wire("swing.y", "one.a"),     wire("up.y", "one.b"),
                     wire("swing.y", "which.cond"), wire("up.y", "which.a"),      wire("swing.y", "said.in"),
                     wire("swing.y", "same.a"),     wire("zero.y", "same.b"),     wire("swing.y", "high.u"),
                     wire("up.y", "kept.u1"),       wire("swing.y", "kept.u2"),   wire("half.y", "kept.u3"),
                     wire("up.y", "bare.a"),        wire("up.y", "bare.b"),       wire("swing.y", "alone.a"),
                     wire("odd.y", "inf.a"),        wire("zero.y", "inf.b"),      wire("zero.y", "nan.a"),
                     wire("zero.y", "nan.b"),       wire("turns.y", "wrapped.u"), wire("turns.y", "turned.a"),
                     wire("back.y", "turned.b"),    wire("half.y", "near.u"),     wire("half.y", "under.u"),
                     wire("half.y", "over.u"),      wire("half.y", "cut.u"),      wire("odd.y", "half-up.u")});
  watch(graph, {"swing.y",  "both.y", "any.y",   "never.y", "one.y",   "which.y",  "said.y", "unsaid.y",
                "same.y",   "high.y", "kept.y",  "bare.y",  "alone.y", "inf.y",    "nan.y",  "wrapped.y",
                "turned.y", "near.y", "under.y", "over.y",  "cut.y",   "half-up.y"});
  compare(graph);
}

// Inside a loop the switch passes what it chose at the step's start through the solver's points, as the run holds it.
TEST_CASE("A Signal switch inside a loop holds its choice through a step") {
  json graph = flow(
      {node("high", "constant", {{"value", 1}}), node("low", "constant", {{"value", -1}}),
       node("pick", "signal_switch", {{"threshold", 0.5}}),
       node("motor", "transfer_fn", {{"num", "1"}, {"den", "0.05 1"}})},
      {wire("low.y", "pick.u1"), wire("motor.y", "pick.u2"), wire("high.y", "pick.u3"), wire("pick.y", "motor.u")});
  watch(graph, {"motor.y", "pick.y"});
  const auto program = compare(graph);
  CHECK(program.sketch.find("simplicial::Held") != std::string::npos);
}

// The run works a logic block out at each step only, so in a loop it holds through the solver's points.
TEST_CASE("A logic block inside a loop holds through a step, as the run holds it") {
  json graph =
      flow({node("high", "constant", {{"value", 1}}), node("level", "constant", {{"value", 0.5}}),
            node("under", "compare", {{"op", "<"}}), node("motor", "transfer_fn", {{"num", "1"}, {"den", "0.05 1"}})},
           {wire("motor.y", "under.a"), wire("level.y", "under.b"), wire("under.y", "motor.u")});
  watch(graph, {"motor.y", "under.y"});
  const auto program = compare(graph);
  CHECK(program.sketch.find("if (sample) under_held = ") != std::string::npos);
}

TEST_CASE("A Variable's value is one of the program, which a computer changes by its variable's name") {
  json graph = flow(
      {node("speed", "variable", {{"name", "level"}}), node("armed", "variable", {{"name", "on"}}), node("go", "if")},
      {wire("armed.y", "go.cond"), wire("speed.y", "go.a")});
  watch(graph, {"go.y", "speed.y"});
  auto spec = station();
  const auto program = core::write_program(spec, graph, spec.run, nullptr, kVariables);
  CHECK(program.sketch.find("static float speed = 0.35f;") != std::string::npos);
  CHECK(program.values == std::vector<std::pair<std::string, std::string>>{{"speed", "name"}, {"armed", "name"}});
  json changed = kVariables;
  changed[0]["value"] = 0.8;
  same(simulate(graph, spec.run, program, changed), build_and_run(program, 200, "0 0.8"), program, spec.run.dt);

  const auto refused = [&](const std::string& name, const std::string& why) {
    CHECK(refusal(flow(json::array({node("speed", "variable", {{"name", name}})}), {}), nullptr, kVariables) ==
          "speed: " + why);
  };
  refused("", "pick a variable: its name is empty");
  refused("nowhere", "no variable called \"nowhere\"");
  refused("word", "the variable \"word\" is no number, which a program can't yet");
}

// Waves into a loop: each solver asks them at its own points, and a jump holds from the step it falls on.
TEST_CASE("Waves are read where the solver asks, and a jump holds through its step") {
  json graph =
      flow({node("wave", "sine", {{"frequency", 3}}), node("blink", "square", {{"frequency", 2.5}}),
            node("tick", "pulse", {{"period", 0.3}, {"delay", 0.1}, {"width", 40}}),
            node("up", "ramp", {{"start", 0.5}}), node("own", "function", {{"f", "cos(5 * t)"}}), node("now", "clock"),
            node("late", "step", {{"at", 0.7}}), node("shape", "ease"), node("in", "sum", {{"signs", "+++++++-"}}),
            node("slow", "gain", {{"k", 0.5}}), node("motor", "transfer_fn", {{"num", "2"}, {"den", "0.2 1"}})},
           {wire("wave.y", "in.a"), wire("blink.y", "in.b"), wire("tick.y", "in.c"), wire("up.y", "in.d"),
            wire("own.y", "in.e"), wire("now.t", "slow.u"), wire("slow.y", "shape.t"), wire("shape.y", "in.f"),
            wire("late.y", "in.g"), wire("motor.y", "in.h"), wire("in.y", "motor.u")});
  watch(graph, {"motor.y", "in.y", "blink.y", "tick.y", "late.y", "shape.y"});
  for (const json& settings : {json{{"solver", "euler"}}, json{{"solver", "rk2"}}, json{{"solver", "rk4"}},
                               json{{"solver", "rk4"}, {"sub_steps", 3}}, json{{"solver", "rk4"}, {"dt", 0.002}}}) {
    INFO(settings.dump());
    const auto program = compare(graph, settings);
    CHECK(program.sketch.find("static void blocks(float seconds, float into, float* x") != std::string::npos);
  }
}

// A float's seconds are coarse after days, so what repeats or jumps counts whole steps: after 30 days, and where the
// board's count of milliseconds starts again (2^32 ms, 49.7 days), a program gives what it gave in its first minute.
TEST_CASE("Waves and jumps are as fine after a month as at the start, and nothing jumps as the milliseconds wrap") {
  const double dt = 0.05, month = 30 * 86400.0, wrap = 4294967.296, pi = 3.14159265358979323846;
  const double late = month + 0.5;  // a Step this far into the run
  json graph =
      flow({node("wave", "sine", {{"frequency", 0.5}, {"amplitude", 2}, {"phase", 0.5}, {"offset", 1}}),
            node("blink", "square", {{"frequency", 2.5}}),
            node("tick", "pulse", {{"period", 0.6}, {"delay", 0.2}, {"width", 50}}),
            node("later", "step", {{"at", late}}), node("now", "clock"), node("odd", "sine", {{"frequency", 0.123456}}),
            node("lag", "transfer_fn", {{"num", "1"}, {"den", "0.2 1"}})},
           json::array({wire("wave.y", "lag.u")}));
  watch(graph, {"wave.y", "blink.y", "tick.y", "later.y", "now.t", "odd.y", "lag.y"});
  auto spec = station();
  auto run = spec.run;
  run.solver = "rk4";
  run.dt = dt;
  const auto program = core::write_program(spec, graph, run);
  const auto shown = [&](int i) {  // the i-th watched one's place in a row
    const auto found =
        std::ranges::find(program.signals, std::pair<std::string, std::string>{"watch-" + std::to_string(7 + i), "a"});
    REQUIRE(found != program.signals.end());
    return static_cast<std::size_t>(found - program.signals.begin());
  };
  const std::size_t wave = shown(0), blink = shown(1), tick = shown(2), later = shown(3), now = shown(4),
                    odd = shown(5), lag = shown(6);

  // The wave, the square, the pulse and what the integrator makes of the wave repeat every 6 s, 120 steps. In the
  // first minute, after the lag has settled:
  const long round = 120, first = 10 * round;
  const auto start = build_and_run(program, first + round - 1, {}, first);
  REQUIRE(start.size() == static_cast<std::size_t>(round));
  for (const double about : {month, wrap}) {
    INFO("about " << about << " s");
    const long at = std::lround(about / dt), from = at - 300;
    const auto rows = build_and_run(program, at + 300, {}, from);
    REQUIRE(rows.size() == 601);
    for (std::size_t i = 0; i < rows.size(); ++i) {
      const long k = from + static_cast<long>(i);
      const double t = static_cast<double>(k) * dt;
      INFO("step " << k);
      const auto& same_place = start[static_cast<std::size_t>((k - first) % round)];
      for (const std::size_t signal : {wave, blink, tick, lag})
        CHECK(rows[i][signal] == Catch::Approx(same_place[signal]).margin(2e-6));
      CHECK(rows[i][wave] == Catch::Approx(1 + 2 * std::sin(2 * pi * 0.5 * t + 0.5)).margin(2e-6));
      CHECK(rows[i][blink] == (std::fmod(2.5 * t + 1e-7, 1.0) < 0.5 ? 1 : -1));
      CHECK(rows[i][tick] == (std::fmod((t - 0.2) / 0.6 + 1e-7, 1.0) < 0.5 ? 1 : 0));
      CHECK(rows[i][later] == (t + 1e-7 >= late ? 1 : 0));
      // the clock is a float of seconds, a quarter or half a second apart by now: no jump, at the wrap either
      CHECK(std::abs(rows[i][now] - t) <= 0.5);
      // a frequency of no whole steps and of more decimals than a thousandth: as a float has it, and never a jump
      CHECK(std::abs(rows[i][odd]) <= 1.0);
      if (i > 0) CHECK(std::abs(rows[i][odd] - rows[i - 1][odd]) <= 1.01 * 2 * pi * 0.123456 * dt);
    }
  }
}

// A station's own blocks on signal/generator: what jumps reads a time a rounding past the step, so that the jump is
// taken where the run takes it however it is written; what also moves between its jumps is refused.
TEST_CASE("A station's own wave is read past its jump, or refused when it also moves between jumps") {
  const auto own = tk::load_descriptor(
      "domain = \"f\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"board\"]\n"
      "[[blocks]]\nuse = \"signal/generator\"\ntype = \"after\"\nparams = { at = 1 }\n"
      "config = { f = \"t > at ? 1 : 0\", break_at = \"at\" }\n"
      "[[blocks]]\nuse = \"signal/generator\"\ntype = \"rises\"\nparams = { at = 1 }\n"
      "config = { f = \"t >= at ? t : 0\", break_at = \"at\" }\n",
      tk::builtins());
  auto spec = station();
  spec.catalog = &own;
  json graph = flow({node("on", "after", {{"at", 0.5}}), node("tank", "transfer_fn", {{"den", "0.1 1"}})},
                    json::array({wire("on.y", "tank.u")}));
  watch(graph, {"on.y", "tank.y"});
  const auto program = core::write_program(spec, graph, spec.run);
  same(simulate(graph, spec.run, program, nullptr, false, &own), build_and_run(program, 200), program, spec.run.dt);

  try {
    core::write_program(spec, flow(json::array({node("up", "rises")}), {}), spec.run);
    FAIL("written");
  } catch (const core::ProgramError& err) {
    CHECK(std::string(err.what()) == "up: jumps and moves between its jumps, which a program can't yet");
  }
}

// The solvers a program can have, with their parts and a shorter step.
const std::vector<json> kSolvers = {json{{"solver", "euler"}}, json{{"solver", "rk2"}}, json{{"solver", "rk4"}},
                                    json{{"solver", "rk4"}, {"sub_steps", 3}}, json{{"solver", "rk4"}, {"dt", 0.002}}};

// The reset rises on a step, again and again, and the wave drives into both limits: what reads an Integrator at that
// step, and what the solver takes first, are the run's.
TEST_CASE("An Integrator is held within its limits and put back by its reset, as the run does it") {
  json graph =
      flow({node("wave", "sine", {{"frequency", 0.8}, {"amplitude", 4}}),
            node("back", "pulse", {{"period", 0.5}, {"delay", 0.3}, {"width", 20}}),
            node("held", "integrator", {{"limit", true}, {"lower", -0.4}, {"upper", 0.5}}),
            node("free", "integrator", {{"initial", 0.25}}), node("on", "integrator"),
            node("loop", "sum", {{"signs", "+-"}}),
            node("lag", "integrator", {{"limit", true}, {"lower", 0.6}, {"upper", -0.1}, {"initial", -0.05}}),
            // one that resets itself: the compare reads it before the reset, as in the run
            node("one", "constant", {{"value", 1}}), node("saw", "integrator"),
            node("top", "constant", {{"value", 0.295}}), node("full", "compare", {{"op", ">="}})},
           {wire("wave.y", "held.u"), wire("back.y", "held.reset"), wire("wave.y", "free.u"),
            wire("back.y", "free.reset"), wire("held.y", "on.u"), wire("wave.y", "loop.a"), wire("lag.y", "loop.b"),
            wire("loop.y", "lag.u"), wire("back.y", "lag.reset"), wire("one.y", "saw.u"), wire("saw.y", "full.a"),
            wire("top.y", "full.b"), wire("full.y", "saw.reset")});
  watch(graph, {"held.y", "free.y", "on.y", "lag.y", "loop.y", "saw.y", "full.y"});
  for (const json& settings : kSolvers) {
    INFO(settings.dump());
    const auto program = compare(graph, settings);
    CHECK(program.sketch.find("static simplicial::Rising held_state(false);") != std::string::npos);
    CHECK(program.sketch.find("static simplicial::Rising saw_state(false);") != std::string::npos);
    CHECK(program.sketch.find("if (again) blocks(seconds") != std::string::npos);
  }
}

// A reset writes a flag of that name into the program's step, where each block's output is a name too.
TEST_CASE("A block called again builds beside an Integrator's reset, and gives what the simulation gives") {
  json graph =
      flow({node("again", "sine", {{"frequency", 0.8}}),
            node("back", "pulse", {{"period", 0.5}, {"delay", 0.3}, {"width", 20}}), node("held", "integrator")},
           {wire("again.y", "held.u"), wire("back.y", "held.reset")});
  watch(graph, {"again.y", "held.y"});
  CHECK(compare(graph).sketch.find("const float again_block = ") != std::string::npos);
}

// Its first input isn't 0: it starts at rest there, without a spike.
TEST_CASE("A Derivative starts from its first input") {
  json graph = flow({node("wave", "sine", {{"offset", 2}}), node("rate", "derivative", {{"tau", 0.1}})},
                    json::array({wire("wave.y", "rate.u")}));
  watch(graph, {"rate.y"});
  CHECK(compare(graph).sketch.find("static simplicial::FromInput rate_state(false);") != std::string::npos);
}

// Nothing integrated stands behind a PID whose inputs change only at the steps: its program needs no solver of the
// whole flow, and the PID is one line.
TEST_CASE("A PID that only samples feed is one line, and gives what the simulation gives") {
  const json pid = {{"kp", 2}, {"ki", 3}, {"kd", 0.1}, {"n", 20}, {"u_min", -1}, {"u_max", 1}};
  json graph = flow({node("want", "constant", {{"value", 0.5}}), node("error", "sum", {{"signs", "+-"}}),
                     node("controller", "pid", pid), node("plant", "discrete_integrator")},
                    {wire("want.y", "error.a"), wire("plant.y", "error.b"), wire("error.y", "controller.e"),
                     wire("controller.u", "plant.u")});
  watch(graph, {"plant.y", "controller.u"});
  for (const json& settings : kSolvers) {
    INFO(settings.dump());
    const auto program = compare(graph, settings);
    const std::string call = "const float controller = simplicial::" + settings.value("solver", std::string()) +
                             "(controller_state, error, controller_kp, controller_ki, controller_kd, DT";
    CHECK(program.sketch.find(call) != std::string::npos);
    CHECK(program.sketch.find("blocks(") == std::string::npos);
    CHECK(program.sketch.find("state[") == std::string::npos);
  }
  // beside something the solver integrates it moves once a step
  graph["nodes"].push_back(node("wave", "sine"));
  graph["nodes"].push_back(node("apart", "integrator"));
  graph["edges"].push_back(wire("wave.y", "apart.u"));
  watch(graph, {"apart.y"});
  const auto beside = compare(graph);
  CHECK(beside.sketch.find("if (sample) controller_held = simplicial::rk4(controller_state, ") != std::string::npos);

  // with something integrated behind it, what it gives moves between two steps: it is among the integrated ones
  json followed = flow({node("want", "constant", {{"value", 0.5}}), node("seen", "unit_delay"),
                        node("error", "sum", {{"signs", "+-"}}), node("controller", "pid", pid),
                        node("twice", "gain", {{"k", 2}}), node("motor", "transfer_fn", {{"den", "0.3 1"}})},
                       {wire("want.y", "error.a"), wire("seen.y", "error.b"), wire("error.y", "controller.e"),
                        wire("controller.u", "twice.u"), wire("twice.y", "motor.u"), wire("motor.y", "seen.u")});
  watch(followed, {"motor.y", "controller.u"});
  CHECK(compare(followed).sketch.find("controller_state.rates(") != std::string::npos);
}

// State space's one output is a number, so a PID behind it is integrated with it, and an Integrator or a Compare reads it
TEST_CASE("What follows State space's one output is in the program as behind any block") {
  for (const json& pid : {json{{"kp", 2}, {"ki", 4}}, json{{"kp", 2}, {"ki", 4}, {"kd", 0.1}, {"n", 20}},
                          json{{"kp", 2}, {"ki", 4}, {"kd", 0.05}, {"n", 30}, {"u_min", -0.6}, {"u_max", 0.6}}}) {
    INFO(pid.dump());
    json graph =
        flow({node("want", "step", {{"at", 0.2}}), node("error", "sum", {{"signs", "+-"}}),
              node("controller", "pid", pid), node("model", "state_space", {{"A", "-5"}, {"B", "1"}, {"C", "5"}}),
              node("area", "integrator"), node("over", "compare"), node("kept", "unit_delay")},
             {wire("want.y", "error.a"), wire("model.y", "error.b"), wire("error.y", "controller.e"),
              wire("controller.u", "model.u"), wire("model.y", "area.u"), wire("model.y", "over.a"),
              wire("model.y", "kept.u")});
    watch(graph, {"model.y", "controller.u", "area.y", "over.y", "kept.y"});
    CHECK(compare(graph).sketch.find("controller_state.rates(") != std::string::npos);
  }
}

// Blocks with sample times of their own that are whole numbers of steps: the program counts the steps, so each is run
// where the run has its hits and holds what it gave between them. A reset between two hits isn't seen by either.
TEST_CASE("A block with a sample time of its own runs at its hits, as the run has it") {
  json graph = flow({node("want", "step", {{"at", 0.2}}), node("error", "sum", {{"signs", "+-"}}),
                     node("hold", "zoh", {{"sample_time", 0.02}}), node("controller", "pid", {{"kp", 2}, {"ki", 3}}),
                     node("motor", "transfer_fn", {{"den", "0.3 1"}}), node("wave", "sine", {{"frequency", 2}}),
                     node("tenth", "zoh"), node("again", "zoh"),  // two at one rate: one count
                     node("later", "zoh", {{"sample_time", 0.03}, {"sample_offset", 0.07}}),
                     node("before", "unit_delay", {{"sample_time", 0.04}, {"sample_offset", 0.06}, {"initial", 0.5}}),
                     node("half", "gain", {{"k", 0.5}}), node("round", "sum"),
                     node("kept", "unit_delay", {{"sample_time", 0.05}, {"initial", 1}}),
                     node("hit", "pulse", {{"period", 0.5}, {"delay", 0.31}, {"width", 4}}),
                     node("missed", "pulse", {{"period", 0.5}, {"delay", 0.33}, {"width", 4}}),
                     node("put-back", "discrete_integrator",
                          {{"sample_time", 0.05}, {"sample_offset", 0.02}, {"method", "trapezoid"}, {"initial", 0.25}}),
                     node("runs-on", "discrete_integrator",
                          {{"sample_time", 0.05}, {"sample_offset", 0.02}, {"method", "backward"}, {"initial", 0.25}}),
                     node("every", "unit_delay", {{"sample_time", 0.01}})},
                    {wire("want.y", "error.a"), wire("motor.y", "error.b"), wire("error.y", "hold.u"),
                     wire("hold.y", "controller.e"), wire("controller.u", "motor.u"), wire("wave.y", "tenth.u"),
                     wire("motor.y", "again.u"), wire("wave.y", "later.u"), wire("wave.y", "before.u"),
                     wire("kept.y", "half.u"), wire("half.y", "round.a"), wire("want.y", "round.b"),
                     wire("round.y", "kept.u"), wire("wave.y", "put-back.u"), wire("hit.y", "put-back.reset"),
                     wire("wave.y", "runs-on.u"), wire("missed.y", "runs-on.reset"), wire("wave.y", "every.u")});
  watch(graph, {"motor.y", "hold.y", "controller.u", "tenth.y", "again.y", "later.y", "before.y", "kept.y",
                "put-back.y", "runs-on.y", "every.y"});
  for (const json& settings : kSolvers) {
    INFO(settings.dump());
    compare(graph, settings);
  }
  auto spec = station();
  const auto program = core::write_program(spec, graph, spec.run);
  for (const char* counter : {"every_2(2, 0)", "every_10(10, 0)", "every_3_from_7(3, 7)", "every_4_from_6(4, 6)",
                              "every_5(5, 0)", "every_5_from_2(5, 2)"}) {
    const std::string line = std::string("static simplicial::Every ") + counter + ";";
    CHECK(program.sketch.find(line) != std::string::npos);
    CHECK(program.sketch.find(line) == program.sketch.rfind(line));
  }
  CHECK(program.sketch.find("every_1(") == std::string::npos);  // at the clock step: every step, nothing to count
}

// With nothing but such blocks the run steps from hit to hit: the program's steps between them show what is held.
TEST_CASE("Blocks with sample times of their own and nothing else hold between their hits") {
  json graph =
      flow({node("one", "constant", {{"value", 1}}),
            node("total", "discrete_integrator", {{"sample_time", 0.1}, {"sample_offset", 0.05}, {"initial", 0.5}}),
            node("seen", "unit_delay", {{"sample_time", 0.1}, {"sample_offset", 0.05}, {"initial", -1}}),
            node("held", "zoh", {{"sample_time", 0.2}, {"sample_offset", 0.1}})},
           {wire("one.y", "total.u"), wire("total.y", "seen.u"), wire("total.y", "held.u")});
  watch(graph, {"total.y", "seen.y", "held.y"});
  auto spec = station();
  const auto program = core::write_program(spec, graph, spec.run);
  same(simulate(graph, spec.run, program, nullptr, false, nullptr, true), build_and_run(program, 200), program,
       spec.run.dt);
}

// Discrete blocks in a loop with a motor: each moves once a step, and holds while the solver asks inside one.
TEST_CASE("Discrete blocks inside a loop move once a step") {
  json graph =
      flow({node("want", "constant", {{"value", 1}}), node("hold", "zoh", {{"sample_time", 0.02}}),
            node("error", "sum", {{"signs", "+-"}}), node("sum-up", "discrete_integrator", {{"method", "trapezoid"}}),
            node("motor", "transfer_fn", {{"den", "0.3 1"}}), node("seen", "unit_delay"),
            node("near", "sum", {{"signs", "+-"}}),
            node("switch", "relay", {{"on_at", 0.05}, {"off_at", -0.05}, {"on_value", 2}, {"off_value", -2}}),
            node("tank", "transfer_fn", {{"den", "0.2 1"}}),
            // a loop between rates that closes through a Rate transition's delay alone
            node("left", "sum", {{"signs", "+-"}}), node("some", "gain", {{"k", 0.4}}),
            node("slow", "rate_transition", {{"mode", "delay"}, {"sample_time", 0.03}})},
           {wire("want.y", "error.a"), wire("motor.y", "hold.u"), wire("hold.y", "error.b"),
            wire("error.y", "sum-up.u"), wire("sum-up.y", "motor.u"), wire("motor.y", "seen.u"),
            wire("want.y", "near.a"), wire("tank.y", "near.b"), wire("near.y", "switch.u"), wire("switch.y", "tank.u"),
            wire("want.y", "left.a"), wire("slow.y", "left.b"), wire("left.y", "some.u"), wire("some.y", "slow.u")});
  watch(graph, {"motor.y", "sum-up.y", "seen.y", "switch.y", "tank.y", "slow.y"});
  for (const json& settings : kSolvers) {
    INFO(settings.dump());
    compare(graph, settings);
  }
}

TEST_CASE("A Transfer function in z keeps a float an order, and none for coefficients of 0") {
  const auto written = [](const json& params) {
    json graph =
        flow({node("go", "step"), node("model", "transfer_fn", params)}, json::array({wire("go.y", "model.u")}));
    watch(graph, {"model.y"});
    auto spec = station();
    return core::write_program(spec, graph, spec.run).sketch;
  };
  const std::string two = written({{"domain", "z"}, {"num", "1 0 0.5"}, {"den", "1 -1 0.25"}});
  CHECK_THAT(two, ContainsSubstring("const float model = go + model_state;\n"));
  CHECK_THAT(two, ContainsSubstring("  model_state = model_state_2 + model;\n"
                                    "  model_state_2 = 0.5f * go - 0.25f * model;\n"));
  // z^2 + 0.5 z over z^2 - 0.3 z: the second state stays 0
  CHECK_THAT(written({{"domain", "z"}, {"num", "1 0.5 0"}, {"den", "1 -0.3 0"}}), !ContainsSubstring("model_state_2"));
  // at a sample time of its own, its states move at its hits, once though the solver asks in between
  json graph = flow(
      {node("go", "step"),
       node("model", "transfer_fn", {{"domain", "z"}, {"num", "1 0 0.5"}, {"den", "1 -1 0.25"}, {"sample_time", 0.05}}),
       node("motor", "transfer_fn", {{"den", "0.3 1"}})},
      {wire("go.y", "model.u"), wire("model.y", "motor.u")});
  watch(graph, {"motor.y"});
  auto spec = station();
  CHECK_THAT(core::write_program(spec, graph, spec.run).sketch,
             ContainsSubstring("  if (every_5.now) {\n"
                               "    if (sample) {\n"
                               "      model_state = model_state_2 + model;\n"
                               "      model_state_2 = 0.5f * go - 0.25f * model;\n"
                               "    }\n"
                               "  }\n"));
}

TEST_CASE("A State space in z moves its states in place, keeping aside only what a later row reads") {
  const auto written = [](const std::string& A) {
    json graph = flow(
        {node("go", "step"), node("model", "state_space", {{"domain", "z"}, {"A", A}, {"B", "0; 1"}, {"C", "1 0"}})},
        json::array({wire("go.y", "model.u")}));
    watch(graph, {"model.y"});
    auto spec = station();
    return core::write_program(spec, graph, spec.run).sketch;
  };
  CHECK_THAT(written("1 0.5; 0 1"), ContainsSubstring("  model_state = model_state + 0.5f * model_state_2;\n"
                                                      "  model_state_2 = go + model_state_2;\n"));
  CHECK_THAT(written("0.5 -0.25; 0.25 0.5"),
             ContainsSubstring("  {\n"
                               "    const float model_state_next_ = 0.5f * model_state - 0.25f * model_state_2;\n"
                               "    model_state_2 = go + 0.25f * model_state + 0.5f * model_state_2;\n"
                               "    model_state = model_state_next_;\n"
                               "  }\n"));
}

TEST_CASE("What the continuous and discrete blocks can't have in a program is refused by the block's name") {
  const json go = node("go", "step");
  const json model = node("model", "state_space", {{"A", "-1"}});
  const auto behind_x = [&](const json& it, const std::string& input) {
    return refusal(flow({go, model, it}, {wire("go.y", "model.u"), wire("model.x", input)}));
  };
  // the states are a list, which a program doesn't give, however many there are
  CHECK(behind_x(node("lag", "transfer_fn"), "lag.u") == "lag: takes a vector, which a program can't yet");
  CHECK(behind_x(node("twice", "gain"), "twice.u") == "twice: takes a vector, which a program can't yet");
  CHECK(refusal(flow({model, node("see", "scope", {{"inputs", 1}})}, json::array({wire("model.x", "see.a")}))) ==
        "see: reads model's x, which a program can't yet");
  CHECK(refusal(flow(json::array({node("model", "state_space", {{"B", "1 1"}, {"D", "0 0"}})}), {})) ==
        "model: takes more than one input or gives more than one output, which a program can't yet");
  CHECK(refusal(flow(json::array({node("model", "state_space", {{"C", "1; 2"}})}), {})) ==
        "model: takes more than one input or gives more than one output, which a program can't yet");
}

// A sample time or an offset of a block's own that is no whole number of steps: the sentence names the step that would
// do for every block of the flow, the one nearest the flow's own.
TEST_CASE("A sample time that is no whole number of steps is refused, with the step that would do") {
  const json go = node("go", "step");
  const auto held = [&](const json& params, const json& settings = nullptr) {
    return refusal(flow({go, node("hold", "zoh", params)}, json::array({wire("go.y", "hold.u")})), settings);
  };
  CHECK(held(json::object()) == "");  // 0.1 s at a step of 0.01 s
  CHECK(held({{"sample_time", 0.025}}) ==
        "hold: has a sample time of 0.025 s, which is no whole number of 0.01 s steps: a step of 0.0125 s would do");
  CHECK(held({{"sample_offset", 0.005}}) ==
        "hold: has a sample offset of 0.005 s, which is no whole number of 0.01 s steps: a step of 0.005 s would do");
  CHECK(held({{"sample_time", 0.002}}) ==
        "hold: has a sample time of 0.002 s, which is no whole number of 0.01 s steps: a step of 0.002 s would do");
  // a Transfer function's in z too, which a run takes at any time
  CHECK(refusal(flow({go, node("model", "transfer_fn", {{"domain", "z"}, {"sample_time", 0.025}})},
                     json::array({wire("go.y", "model.u")}))) ==
        "model: has a sample time of 0.025 s, which is no whole number of 0.01 s steps: a step of 0.0125 s would do");
  // 0.1 / 3 would be nearer, but nobody can type it
  CHECK(held(json::object(), {{"dt", 0.03}}) ==
        "hold: has a sample time of 0.1 s, which is no whole number of 0.03 s steps: a step of 0.025 s would do");
  const std::string both = refusal(flow({go, node("a", "zoh"), node("b", "zoh", {{"sample_time", 0.15}})},
                                        {wire("go.y", "a.u"), wire("go.y", "b.u")}),
                                   {{"dt", 0.04}});
  CHECK(both.ends_with("which is no whole number of 0.04 s steps: a step of 0.05 s would do"));

  // for a board, a step it takes: 12.5 ms is no whole number of its milliseconds
  auto spec = station();
  const tk::Target mk2 = a_board(2);
  const core::ProgramBoard board{.target = mk2};
  try {
    core::write_program(
        spec, flow({go, node("hold", "zoh", {{"sample_time", 0.025}})}, json::array({wire("go.y", "hold.u")})),
        spec.run, nullptr, nullptr, {}, &board);
    FAIL("12.5 ms was taken");
  } catch (const core::ProgramError& err) {
    CHECK(std::string(err.what()).ends_with("0.01 s steps: a step of 0.005 s would do"));
  }
}

TEST_CASE("A block commented out is not in the program, and one bypassed passes its input on") {
  json graph =
      flow({node("go", "step", {{"at", 0.3}}), node("off", "gain", {{"k", 3}}), node("over", "gain", {{"k", 7}}),
            node("total", "sum")},
           {wire("go.y", "off.u"), wire("go.y", "over.u"), wire("off.y", "total.a"), wire("over.y", "total.b")});
  graph["nodes"][1]["commented"] = true;
  graph["nodes"][2]["commented"] = true;
  graph["nodes"][2]["comment_mode"] = "through";
  watch(graph, {"total.y", "over.y"});
  const auto program = compare(graph);
  CHECK(program.sketch.find("over") == std::string::npos);
  CHECK(program.sketch.find("off") == std::string::npos);
}

TEST_CASE("What only explains or shows is no part of the program") {
  json graph = flow({node("why", "comment", {{"text", "Half speed: the \"motor\" gets warm"}}),
                     node("half", "constant", {{"value", 0.5}}), node("view", "view3d")},
                    {});
  watch(graph, {"half.y"});
  const auto program = compare(graph);
  CHECK(program.sketch.find("warm") == std::string::npos);
  CHECK(program.sketch.find("why") == std::string::npos);
}

TEST_CASE("Names of a flow that are no C++ names, or stand twice, get names that are") {
  const std::vector<std::string> ids = {
      "PID",     "pid",     "min",        "max",   "abs",   "round", "constrain", "bit",     "sq",       "word",
      "byte",    "PI",      "F",          "PORTB", "PINB",  "SREG",  "A0",        "DT",      "SIGNALS",  "VALUES",
      "PROGRAM", "timer",   "computer",   "setup", "loop",  "step",  "blocks",    "state",   "x",        "dx",
      "sample",  "seconds", "simplicial", "int",   "float", "class", "millis",    "delay",   "pinMode",  "sin",
      "y1",      "index",   "read",       "write", "open",  "close", "remove",    "uint8_t", "9 lives",  "a b",
      "a_b",     "a-b",     "__x",        "x__y",  "_",     "Über",  "温度",      "gain_1",  "gain_1_k", "DEC",
      "INPUT",   "roundf",  "hypotf",     "tanhf", "fabsf", "atan2f"};
  json graph = flow(json::array(), json::array());
  std::vector<std::string> outputs;
  for (std::size_t i = 0; i < ids.size(); ++i) {
    graph["nodes"].push_back(node(ids[i], "constant", {{"value", static_cast<double>(i)}}));
    outputs.push_back(ids[i] + ".y");
  }
  // and two that keep something, so the program integrates
  graph["nodes"].push_back(node("gain 1", "gain", {{"k", 2}}));
  graph["nodes"].push_back(node("state_2", "pid", {{"ki", 1}}));
  graph["nodes"].push_back(node("gain-1_state", "transfer_fn"));
  // and blocks whose lines call what those are named after
  graph["nodes"].push_back(node("whole", "round"));
  graph["nodes"].push_back(node("long", "hypot"));
  graph["nodes"].push_back(node("size", "absolute"));
  graph["nodes"].push_back(node("bend", "function", {{"f", "tanh(a) + atan2(a, 2)"}}));
  graph["edges"] = {wire("PI.y", "gain 1.u"),    wire("gain 1.y", "state_2.e"), wire("state_2.u", "gain-1_state.u"),
                    wire("gain 1.y", "whole.u"), wire("gain 1.y", "long.a"),    wire("gain 1.y", "size.u"),
                    wire("gain 1.y", "bend.a")};
  watch(graph, {"gain 1.y", "state_2.u", "gain-1_state.y", "whole.y", "long.y", "size.y", "bend.y"});
  for (const auto& output : outputs) watch(graph, {output});
  // for a board whose headers define what board_names.h does, as its target's file says
  tk::Target target = a_board(200);
  target.library.reserved = {"min", "max",  "abs",  "constrain", "round",      "radians", "degrees", "sq",
                             "bit", "word", "byte", "boolean",   "interrupts", "pinMode", "millis",  "delay"};
  const core::ProgramBoard board{.target = target};
  compare(graph, nullptr, nullptr, &board);
}

TEST_CASE("What a flow file says never gets into the program as it is") {
  const std::string hostile = "a\nsystem(\"x\"); */ ?\?/\\\r\xE2\x80\xAE#include <b>";
  json graph = flow({node(hostile, "constant", {{"value", 2}}), node("after\\", "gain")}, {});
  graph["edges"] = {{{"from", {hostile, "y"}}, {"to", {"after\\", "u"}}}};
  graph["nodes"].push_back(node("see", "scope", {{"inputs", 1}}));
  graph["edges"].push_back({{"from", {"after\\", "y"}}, {"to", {"see", "a"}}});
  auto spec = station();
  const auto program = core::write_program(spec, graph, spec.run, nullptr, nullptr, "flow\nint bad;");
  // nothing of the names stands outside a comment or ends one
  std::istringstream lines(program.sketch);
  for (std::string line; std::getline(lines, line);) {
    INFO(line);
    const auto code = line.substr(0, line.find("//"));
    CHECK(code.find("system(\"") == std::string::npos);
    CHECK(code.find("bad;") == std::string::npos);
    CHECK(code.find("include <b>") == std::string::npos);
    CHECK_FALSE((!line.empty() && line.back() == '\\'));
    CHECK(line.find("?\?/") == std::string::npos);
    CHECK(line.find('\r') == std::string::npos);
    CHECK(line.find("\xE2\x80\xAE") == std::string::npos);
  }
  compare(graph);

  // a choice is one of those the block declares; what is neither a number nor that is refused by the block's name
  const auto with = [](const std::string& type, const json& params) {
    json g = flow({node("go", "step"), node("it", type, params)}, {});
    g["edges"] = json::array({wire("go.y", type == "pid" ? "it.e" : "it.u")});
    return g;
  };
  const auto refused = [&](const std::string& type, const json& params, const std::string& why) {
    const std::string said = refusal(with(type, params));
    INFO(said);
    CHECK(said.starts_with("it: "));
    CHECK(said.find(why) != std::string::npos);
  };
  refused("pid", {{"anti_windup", "clamp); system(\"x\""}}, "anti_windup is ");
  refused("transfer_fn", {{"den", "1; system()"}}, "den");
  refused("transfer_fn", {{"domain", "q"}}, "domain is ");
  CHECK(refusal(with("gain", {{"k", "1; system()"}})) != "");
}

TEST_CASE("The head of a program says the line its board's package gives, on one line of its own") {
  auto spec = station();
  tk::Target mk = a_board(28);
  mk.notice = "For noncommercial use only.\nint bad; \\";
  const core::ProgramBoard board{.target = mk};
  const auto written = [&] {
    return core::write_program(spec, motor_loop(), spec.run, nullptr, nullptr, "motor.psf", &board).sketch;
  };
  CHECK(
      written().starts_with("// Made by Simplicial from motor.psf.\n"
                            "// For noncommercial use only. int bad;  \n#include \"simplicial.h\""));
  mk.notice.clear();
  CHECK(written().starts_with("// Made by Simplicial from motor.psf.\n#include \"simplicial.h\""));
}

TEST_CASE("A flow that can't be a program is refused, by the block's name, before anything is built") {
  const json go = node("go", "step");
  CHECK(refusal(flow({go, node("late", "delay")}, json::array({wire("go.y", "late.in")}))) ==
        "late: Delay can't run on a board");
  CHECK(refusal(flow(json::array({node("note", "constant", {{"form", "text"}})}), {})) ==
        "note: gives what is no number, which a program can't yet");
  CHECK(refusal(flow({node("many", "constant", {{"form", "matrix"}, {"value", "1; 2"}}), node("twice", "gain")},
                     json::array({wire("many.y", "twice.u")}))) != "");
  CHECK(refusal(flow({node("first", "sum"), node("second", "gain")},
                     {wire("first.y", "second.u"), wire("second.y", "first.a")}))
            .find("an algebraic loop (") != std::string::npos);
  CHECK(refusal(motor_loop(), {{"solver", "rk45"}}) ==
        "a program needs a solver with fixed steps (Euler, RK2 or RK4): rk45 isn't one");
  // with nothing to integrate the solver doesn't matter
  CHECK(refusal(flow(json::array({go}), {}), {{"solver", "rk45"}}) == "");
  CHECK(refusal(flow({go, node("after", "wait")}, {})) != "");
}

TEST_CASE("A control of the Board is a value of the program, and a constant in one that is uploaded") {
  const json graph =
      flow({node("gear", "choice", {{"options", "slow, normal, fast"}, {"initial", 1}}),
            node("speed", "slider", {{"step", "0.5"}, {"initial", 2}}), node("go", "switch", {{"mode", "momentary"}}),
            node("valve", "switch", {{"initial", false}}), node("seen", "scope", {{"inputs", 4}})},
           {wire("gear.y", "seen.a"), wire("speed.y", "seen.b"), wire("go.y", "seen.c"), wire("valve.y", "seen.d")});
  const auto spec = station();
  const auto followed = core::write_program(spec, graph, spec.run);
  for (const char* line : {"static float gear_y = 1.0f;", "static float speed = 2.0f;", "static float go = 0.0f;",
                           "static float valve = 0.0f;"})
    CHECK_THAT(followed.sketch, ContainsSubstring(line));
  CHECK(followed.values.size() == 4);
  CHECK(followed.inputs.size() == 4);

  const tk::Target any = a_board(28);
  core::ProgramBoard upload{.target = any, .upload = true};
  const auto as_they_start = core::write_program(spec, graph, spec.run, nullptr, nullptr, {}, &upload);
  CHECK_THAT(as_they_start.sketch, ContainsSubstring("static const float speed = 2.0f;"));

  // the slider holds what is confirmed to its step, and a momentary switch is off whatever is said of it
  upload.confirmed = {{"speed", 7.3}, {"gear", 9}, {"valve", 1}, {"go", 1}};
  const auto sent = core::write_program(spec, graph, spec.run, nullptr, nullptr, {}, &upload);
  for (const char* line : {"static const float speed = 7.5f;", "static const float gear_y = 2.0f;",
                           "static const float valve = 1.0f;", "static const float go = 0.0f;"})
    CHECK_THAT(sent.sketch, ContainsSubstring(line));
  CHECK(sent.values.empty());  // nothing a computer changes: no memory is spent on it
  CHECK(sent.inputs.empty());
  const auto rows = build_and_run(sent, 3);
  REQUIRE_FALSE(rows.empty());
  CHECK(rows.back() == std::vector<double>{2, 7.5, 0, 1});

  const auto refused = [&](const json& confirmed) {
    upload.confirmed = confirmed;
    try {
      core::write_program(spec, graph, spec.run, nullptr, nullptr, {}, &upload);
    } catch (const core::ProgramError& e) {
      return std::string(e.what());
    }
    return std::string();
  };
  CHECK(refused({{"pump", 1}}) == "the flow has no control called \"pump\"");
  CHECK(refused({{"seen", 1}}) == "the flow has no control called \"seen\"");
  CHECK(refused({{"speed", "fast"}}) == "speed: its confirmed value is no number");
  CHECK(refused(json::array({1})) == "the confirmed values aren't {block: number}");
}

TEST_CASE("A Choice's text is refused, as other text is") {
  CHECK(refusal(flow({node("gear", "choice"), node("seen", "scope", {{"inputs", 1}})},
                     json::array({wire("gear.name", "seen.a")}))) ==
        "seen: reads gear's name, which a program can't yet");
}

TEST_CASE("What only feeds a stand-in is left out of the program") {
  // the program's drive through a model of the motor into the pin that reads it back: a gain alone would be an
  // algebraic loop in the simulation, and is none on the board
  const json nodes = {node("go", "step", {{"at", 0.2}}),
                      node("error", "sum", {{"signs", "+-"}}),
                      node("out", "drive"),
                      node("boost", "gain", {{"k", 0.5}}),
                      node("motor", "transfer_fn", {{"num", "1"}, {"den", "0.5 1"}}),
                      node("back", "sense")};
  const json edges = {wire("go.y", "error.a"),    wire("back.y", "error.b"),  wire("error.y", "out.u"),
                      wire("out.sim", "boost.u"), wire("boost.y", "motor.u"), wire("motor.y", "back.sim")};
  json graph = flow(nodes, edges);
  watch(graph, {"back.y", "error.y"});
  const auto spec = pin_station();
  const auto program = on_pins(graph, spec.run);
  CHECK_FALSE(has(program.sketch, "boost"));
  CHECK_FALSE(has(program.sketch, "motor"));
  CHECK_FALSE(has(program.sketch, "state["));  // the model's states aren't the program's
  CHECK(has(program.sketch, "const float back = analogIn(A0);"));
  CHECK(has(program.sketch, "const float error = go - back;"));
  CHECK(has(program.sketch, "pwmOut(3, error);"));
  const auto built = build_and_run(program, 100);
  REQUIRE(built.size() == 101);
  CHECK(built.back() == std::vector<double>{0.25, 0.75});

  // so the model's states ask for no solver
  auto adaptive = spec.run;
  adaptive.solver = "rk45";
  CHECK_NOTHROW(on_pins(graph, adaptive));

  // a feedthrough model: an algebraic loop for the simulation, none for the program
  json direct = flow({nodes[0], nodes[1], nodes[2], nodes[3], nodes[5]},
                     {edges[0], edges[1], edges[2], edges[3], wire("boost.y", "back.sim")});
  watch(direct, {"back.y"});
  CHECK_FALSE(has(on_pins(direct, spec.run).sketch, "boost"));

  // a Scope on the model keeps it, as its output then leads to something that stays
  json watched = graph;
  watch(watched, {"motor.y"});
  const auto with_model = on_pins(watched, spec.run);
  CHECK(has(with_model.sketch, "motor"));
  CHECK(has(with_model.sketch, "boost"));
}

TEST_CASE("Loops, bypassed blocks and blocks commented out, among what only feeds a stand-in") {
  json graph = flow(
      {node("back", "sense"), node("model_a", "transfer_fn", {{"num", "1"}, {"den", "1 1"}}),
       node("model_b", "gain", {{"k", -1}}), node("thru", "gain"), node("off", "gain"), node("alone", "transfer_fn"),
       node("again", "gain")},
      // a model that is a loop of its own, into the stand-in through a bypassed block, with a commented one on the side;
      // and a loop that feeds nothing
      {wire("model_a.y", "model_b.u"), wire("model_b.y", "model_a.u"), wire("model_a.y", "thru.u"),
       wire("thru.y", "back.sim"), wire("model_a.y", "off.u"), wire("alone.y", "again.u"), wire("again.y", "alone.u")});
  graph["nodes"][3]["commented"] = true;
  graph["nodes"][3]["comment_mode"] = "through";
  graph["nodes"][4]["commented"] = true;
  watch(graph, {"back.y"});
  const auto spec = pin_station();
  const auto program = on_pins(graph, spec.run);
  CHECK_FALSE(has(program.sketch, "model_a"));
  CHECK_FALSE(has(program.sketch, "model_b"));
  CHECK(has(program.sketch, "alone"));
  CHECK(has(program.sketch, "again"));
}

TEST_CASE("A flow that asks more of a board than it has is refused in one sentence") {
  tk::Target mk = a_board(2);
  mk.step.run_max = 0.5;
  mk.pins = {.analog = {"A0", "A1"},
             .digital = {"2", "3", "4"},
             .pwm = {"3", "9"},
             .interrupt = {"2", "3"},
             .taken = {{.pins = {"9"}, .why = "A Servo takes their timer", .of = "pwm", .by = "two"},
                       {.pins = {"4"}, .why = "Wired on the board"}}};
  const core::ProgramBoard run{.target = mk}, upload{.target = mk, .upload = true};
  const auto spec = pin_station();
  const auto said = [&](const json& graph, double dt, const core::ProgramBoard& board) {
    auto settings = spec.run;
    settings.dt = dt;
    try {
      on_pins(graph, settings, &board);
    } catch (const core::ProgramError& err) {
      return std::string(err.what());
    }
    return std::string();
  };
  const json one = flow(json::array({node("in", "sense")}), {});
  CHECK(said(one, 0.01, run) == "");

  // the clock step
  CHECK(said(one, 0.0005, run) ==
        "the Mk2 takes a clock step of 0.001 to 60 s in whole 0.001 s, and this flow's is 0.0005 s");
  CHECK(said(one, 0.0015, upload) != "");
  CHECK(said(one, 61, upload) != "");
  CHECK(said(one, 0.5, run) == "in a run the Mk2 takes a clock step under 0.5 s, and this flow's is 0.5 s");
  CHECK(said(one, 0.499, run) == "");
  CHECK(said(one, 60, upload) == "");

  // pins
  CHECK(said(flow(json::array({node("in", "sense", {{"pin", "A7"}})}), {}), 0.01, run) ==
        "in: the Mk2 has no analog pin A7");
  CHECK(said(flow(json::array({node("out", "drive", {{"pin", "4"}})}), {}), 0.01, run) ==
        "out: the Mk2 has no PWM pin 4");
  CHECK(said(flow(json::array({node("it", "two", {{"a", "4"}})}), {}), 0.01, run) ==
        "it: the Mk2 has no interrupt pin 4");
  CHECK(said(flow(json::array({node("it", "two", {{"b", "4"}})}), {}), 0.01, run) ==
        "it: pin 4 isn't free: Wired on the board");
  CHECK(said(flow(json::array({node("it", "two", {{"a", "2"}, {"b", "2"}})}), {}), 0.01, run) ==
        "it: two of its settings are pin 2");
  CHECK(said(flow({node("out", "drive"), node("it", "two")}, {}), 0.01, run) ==
        "it: invalid graph: 3 is already used by PWM pin");
  // taken only while the flow has the block that takes it
  CHECK(said(flow(json::array({node("out", "drive", {{"pin", "9"}})}), {}), 0.01, run) == "");
  CHECK(said(flow({node("out", "drive", {{"pin", "9"}}), node("it", "two")}, {}), 0.01, run) ==
        "out: pin 9 isn't free: A Servo takes their timer");

  // signals
  json shown = one;
  watch(shown, {"in.y", "in.y"});
  CHECK(said(shown, 0.01, run) == "");
  watch(shown, {"in.y"});
  CHECK(said(shown, 0.01, run) == "the flow shows 3 signals, and the Mk2 sends at most 2");
}

TEST_CASE("A flow with more numbers than a board's line can name is no program") {
  auto spec = station();
  json nodes = json::array();
  for (int i = 0; i < 255; ++i) nodes.push_back(node("c" + std::to_string(i), "constant", {{"value", 1.0}}));
  CHECK(core::write_program(spec, flow(nodes, {}), spec.run).values.size() == 255);
  nodes.push_back(node("one-more", "constant", {{"value", 1.0}}));
  CHECK_THROWS_WITH(core::write_program(spec, flow(nodes, {}), spec.run),
                    "the flow has 256 numbers a board can change while it runs, and the most is 255");
}

TEST_CASE("How a program starts its steps follows the run's settings and whether it is uploaded") {
  const json graph = flow(json::array({node("in", "sense")}), {});
  auto spec = pin_station();
  CHECK(has(on_pins(graph, spec.run).sketch, "\n  timer.every(DT);\n}"));
  CHECK_FALSE(has(on_pins(graph, spec.run).sketch, "ALONE"));
  auto late = spec.run;
  late.stop_when_late = true;
  tk::Target any = a_board(28);
  any.pins.analog = {"A0"};
  const core::ProgramBoard upload{.target = any, .upload = true};
  const auto program = on_pins(graph, late, &upload);
  CHECK(has(program.sketch, ", nullptr, 0, ALONE);\n  timer.every(DT, STOP_WHEN_LATE);\n}"));
  CHECK(build_and_run(program, 3).size() == 4);
}
