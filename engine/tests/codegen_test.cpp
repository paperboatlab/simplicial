// A flow written as a program (core/codegen.hpp): built with this computer's compiler and run, it gives what the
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
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include <unistd.h>  // mkdtemp, where a Mac declares it

#include <catch2/catch_test_macros.hpp>

#include "flow_run.hpp"
#include "paperboat/core/codegen.hpp"
#include "paperboat/core/executor.hpp"
#include "paperboat/toolkit/plugin_wire.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
using core::json;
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
      {{"f", "pow(abs(a), 1.5) + mod(a, 0.7) + pi * e - round(a * 3) + (a == 0) + (b != 0)"}}}},
    {"transfer_fn", {{{"num", "2"}, {"den", "1 0.8 4"}}, {{"num", "1 2"}, {"den", "1 3"}}, {{"den", "0.2 1"}}}},
    {"pid",
     {{{"kp", 2}, {"ki", 3}},
      {{"kp", 2}, {"ki", 3}, {"kd", 0.1}, {"n", 20}},
      {{"kp", 2}, {"ki", 3}, {"kd", 0.05}},
      {{"kp", 4}, {"ki", 8}, {"u_min", -0.5}, {"u_max", 0.5}},
      {{"kp", 4}, {"ki", 8}, {"u_min", -0.5}, {"u_max", 0.5}, {"anti_windup", "back_calc"}, {"kt", 3}},
      {{"kp", 4}, {"ki", 8}, {"u_min", -0.5}, {"u_max", 0.5}, {"anti_windup", "none"}},
      {{"ki", 2}, {"kd", 0.1}, {"u_min", -1}, {"u_max", 1}},
      {{"kp", 1}, {"ki", 1}, {"kd", 0.1}, {"n", 20}, {"external_gains", true}}}},
    {"zpk", {{{"zeros", "-2"}, {"poles", "-1 -3+2j -3-2j"}, {"gain", 4}}}},
};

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
Rows simulate(const json& graph, const core::RunSettings& settings, const core::Program& program, const json& variables,
              bool crossings = false) {
  std::map<std::string, std::vector<double>> shown;
  std::string errors;
  auto spec = station();
  spec.run = settings;
  const std::stop_source stop;
  core::Run run(
      "r", spec, settings,
      [&](const json& m) {
        if (m["type"] == "signal") {
          const double t = m["t"].get<double>(), k = std::round(t / settings.dt);
          if (std::abs(t - k * settings.dt) <= 1e-9 * std::max(1.0, t))
            shown[m["node"].get<std::string>()].push_back(m["v"].get<double>());
        }
        if (m["type"] == "log" && m["level"] == "error") errors += m["text"].get<std::string>() + "\n";
      },
      [] { return tk::KeySet{}; }, stop.get_token());
  if (!crossings) run.keep_whole_steps();
  const std::string status = run.go(graph, nullptr, variables);
  INFO(errors);
  REQUIRE(status == "done");
  Rows rows(static_cast<std::size_t>(std::lround(settings.duration / settings.dt)) + 1);
  for (const auto& [monitor, port] : program.signals) {
    REQUIRE(shown[monitor].size() == rows.size());
    for (std::size_t k = 0; k < rows.size(); ++k) rows[k].push_back(shown[monitor][k]);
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

// The program built as an Arduino builds it (gnu++11) and as C++17, warnings as errors and no C++ library, then run for
// `steps` steps. `changed`: values a computer writes before the first step, as "place number …".
Rows build_and_run(const core::Program& program, long steps, const std::string& changed = {}) {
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
    shell(cxx + " -std=" + standard + " -include " + quoted(codegen / "arduino.h") + " -c " +
              quoted(dir / "sketch.cpp") + " -o " + quoted(dir / "sketch.o"),
          dir / "log");
  shell(quoted(PAPERBOAT_CXX) + " -I" + quoted(codegen) + " " + quoted(dir / "sketch.o") + " " +
            quoted(codegen / "board.cpp") + " -o " + quoted(dir / "program"),
        dir / "log");
  shell(quoted(dir / "program") + " " + std::to_string(steps) + " " + changed, dir / "out");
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
      if (std::abs(a - b) <= 1e-4 * std::max(1.0, std::abs(a))) continue;
      INFO(of.sketch);
      FAIL("signal " << i << " at " << static_cast<double>(k) * dt << " s: simulated " << a << ", the program " << b);
    }
  }
}

// `graph` written, built and run, against its simulation.
core::Program compare(const json& graph, const json& settings = nullptr, const json& variables = nullptr) {
  auto spec = station();
  auto run = spec.run;
  if (!settings.is_null()) {
    run.solver = settings.value("solver", run.solver);
    run.solver_options.sub_steps = settings.value("sub_steps", run.solver_options.sub_steps);
    run.dt = settings.value("dt", run.dt);
  }
  const auto program = core::write_program(spec, graph, run, nullptr, variables, "a test flow");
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

std::string refusal(const json& graph, const json& settings = nullptr) {
  auto spec = station();
  auto run = spec.run;
  if (!settings.is_null()) run.solver = settings.value("solver", run.solver);
  try {
    core::write_program(spec, graph, run);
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
static float knob = 0.5f;
static float controller_kp = 2.0f;
static float controller_ki = 5.0f;
static float controller_kd = 0.0f;
static float volts_k = 1.5f;

static simplicial::Pid controller_state(0.0f, -3.0f, 3.0f, simplicial::CLAMP, 1.0f);
static float state[3];  // what the solver integrates

static float* const VALUES[] = {&knob, &controller_kp, &controller_ki, &controller_kd, &volts_k};
static float SIGNALS[3];  // 0: motor, 1: controller, 2: volts
const uint32_t PROGRAM = )" + program.sketch.substr(program.sketch.find("0x"), 12) +
                              R"(;

static void blocks(float seconds, float* x, float* dx, bool sample) {
  const float target = seconds >= 0.2f ? 1.0f : 0.0f;
  const float motor = 2.0f * x[0];
  const float wanted = target + knob;
  const float error = wanted - motor;
  const float controller = controller_state.out(error, &x[1], controller_kp, controller_kd);
  const float drive = simplicial::limit(controller, 0.0f, 1.1f);
  const float volts = volts_k * drive;
  dx[0] = volts - 2.0f * x[0];
  controller_state.rates(error, &x[1], controller_kp, controller_ki, controller_kd, &dx[1]);
  if (sample) SIGNALS[0] = motor;
  if (sample) SIGNALS[1] = controller;
  if (sample) SIGNALS[2] = volts;
}

void step(float seconds) {
  simplicial::rk4<3>(blocks, seconds, DT, state);
}

void setup() {
  computer.begin(PROGRAM, VALUES, 5, SIGNALS, 3);
  timer.every(DT);
}

void loop() {
  if (timer.due()) step(timer.seconds());
}
)");
  CHECK(program.values ==
        std::vector<std::pair<std::string, std::string>>{
            {"knob", "value"}, {"controller", "kp"}, {"controller", "ki"}, {"controller", "kd"}, {"volts", "k"}});
}

TEST_CASE("A value a computer changes is the value of that block's setting") {
  auto spec = station();
  const auto program = core::write_program(spec, motor_loop(), spec.run);
  const auto at = std::ranges::find(program.values, std::pair<std::string, std::string>{"volts", "k"});
  REQUIRE(at != program.values.end());
  json changed = motor_loop();
  for (auto& n : changed["nodes"])
    if (n["id"] == "volts") n["params"]["k"] = 0.25;
  same(simulate(changed, spec.run, program, nullptr),
       build_and_run(program, 200, std::to_string(at - program.values.begin()) + " 0.25"), program, spec.run.dt);
}

namespace {

// A block of `type` with `params`, something to feed each input with (a jump, a rise the solver integrates, a constant)
// and a Scope on each output.
json alone(const std::string& type, const json& params) {
  json graph = flow({node("jump", "step", {{"at", 0.5}, {"value", -0.7}}), node("go", "step", {{"at", 0.2}}),
                     node("rise", "transfer_fn", {{"num", "1.5"}, {"den", "0.3 1"}}),
                     node("flat", "constant", {{"value", 0.4}}), node("it", type, params)},
                    {wire("go.y", "rise.u")});
  core::StationObjects objects;
  const auto ports = core::prepare_graph(flow({node("it", type, params)}, json::array()), catalog(), objects);
  const auto& it = ports.nodes.at("it");
  const std::vector<std::string> feeds = {"rise.y", "jump.y", "flat.y"};
  for (std::size_t i = 0; i < it.def.inputs.size(); ++i)
    graph["edges"].push_back(wire(feeds[i % feeds.size()], "it." + it.def.inputs[i].id));
  std::vector<std::string> outputs;
  for (const auto& port : it.def.outputs) outputs.push_back("it." + port.id);
  watch(graph, outputs);
  return graph;
}

// Each block type with code, with its defaults and its variants, as `tried(type, params)`.
template <class F>
std::set<std::string> each_block(F&& tried) {
  std::set<std::string> types;
  for (const auto& entry : catalog().entries) {
    if (!entry.from || !entry.from->code) continue;
    const std::string type = entry.def.type;
    std::vector<json> variants = {json::object()};
    if (const auto more = kVariants.find(type); more != kVariants.end())
      variants.insert(variants.end(), more->second.begin(), more->second.end());
    for (const auto& params : variants) {
      INFO(type << " " << params.dump());
      types.insert(type);
      tried(type, params);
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
    const auto pin = [](std::string id, std::string pins, std::vector<std::string> options) {
      return tk::ParamDef{.id = std::move(id),
                          .type = "enum",
                          .default_text = options.front(),
                          .options = options,
                          .pins = std::move(pins)};
    };
    auto sense = tk::define_block<PinStandIn<false>>("f", {.type = "sense",
                                                           .label = "Analog pin",
                                                           .inputs = {{.id = "sim", .stand_in = true}},
                                                           .outputs = {{"y"}},
                                                           .params = {pin("pin", "analog", {"A0", "A1", "A7"})}});
    sense.code = [](tk::Code& c) {
      // its stand-in has no wire in a program: one that had it would not build
      c.out("y", c.wired("sim") ? c.in("sim") + " + no_such" : "analogIn(" + std::to_string(c.choice("pin")) + ")");
    };
    r.add(std::move(sense));
    auto drive = tk::define_block<PinStandIn<true>>("f", {.type = "drive",
                                                          .label = "PWM pin",
                                                          .inputs = {{"u"}},
                                                          .outputs = {{.id = "sim", .stand_in = true}},
                                                          .params = {pin("pin", "pwm", {"3", "9", "4"})}});
    drive.code = [](tk::Code& c) {
      static const char* const pins[] = {"3", "9", "4"};
      c.out("sim", c.in("u"));
      const std::string sample = c.sampling();
      c.after((sample.empty() ? std::string() : "if (" + sample + ") ") + "pwmOut(" + pins[c.choice("pin")] + ", " +
              c.in("u") + ");");
    };
    r.add(std::move(drive));
    auto two = tk::define_block<PinStandIn<false>>(
        "f", {.type = "two",
              .label = "Two pins",
              .inputs = {{.id = "sim", .stand_in = true}},
              .outputs = {{"y"}},
              .params = {pin("a", "interrupt", {"2", "3", "4"}), pin("b", "digital", {"3", "2", "4"})}});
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

core::Program on_pins(const json& graph, const core::RunSettings& settings, const core::ProgramBoard* board = nullptr) {
  return core::write_program(pin_station(), graph, settings, nullptr, nullptr, {}, board);
}

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// A board with a step from 1 ms to a minute in whole ms, which sends `signals` signals.
tk::Target a_board(std::size_t signals) {
  tk::Target board;
  board.short_name = "Uno R3";
  board.signals = signals;
  board.step = {.min = 0.001, .max = 60, .unit = 0.001, .run_max = 60};
  return board;
}

const tk::Catalog& with_lamp() {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    auto lamp = tk::define_block<Lamp>(
        "f",
        {.type = "lamp",
         .label = "Lamp pin",
         .inputs = {{"u"}},
         .outputs = {{"y"}},
         .params = {{.id = "pin", .type = "enum", .default_text = "13", .options = {"13", "12"}, .pins = "digital"}}});
    lamp.code = [](tk::Code& c) {
      const std::string pin = c.choice("pin") == 0 ? "13" : "12";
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
  const auto tried = each_block([](const std::string& type, const json& params) { compare(alone(type, params)); });
  // the first blocks, and what comes with their parents
  for (const char* type : {"constant", "step", "gain", "sum", "saturation", "pid", "transfer_fn"})
    CHECK(tried.contains(type));
  for (const auto& [type, _] : kVariants) CHECK(tried.contains(type));
}

TEST_CASE("A block's code gives the same program through a plugin's line") {
  auto spec = station();
  auto plugin = spec;
  plugin.catalog = &through_a_plugin();
  const auto tried = each_block([&](const std::string& type, const json& params) {
    const json graph = alone(type, params);
    const auto own = core::write_program(spec, graph, spec.run);
    const auto through = core::write_program(plugin, graph, spec.run);
    CHECK(through.sketch == own.sketch);
    CHECK(through.values == own.values);
  });
  CHECK(tried.contains("pid"));
}

TEST_CASE("A block for hardware has its line of setup(), and once a step its own") {
  auto spec = station();
  spec.catalog = &with_lamp();
  const auto with = [&](const std::string& pin) {
    json graph = flow({node("go", "step", {{"at", 0.2}}), node("rise", "transfer_fn", {{"num", "1"}, {"den", "0.3 1"}}),
                       node("it", "lamp", {{"pin", pin}})},
                      {wire("go.y", "rise.u"), wire("rise.y", "it.u")});
    watch(graph, {"it.y"});
    return core::write_program(spec, graph, spec.run);
  };
  const auto program = with("13");
  CHECK(program.sketch.find("void setup() {\n  outputPin(13);\n  computer.begin(") != std::string::npos);
  CHECK(program.sketch.find("\n  if (sample) digitalOut(13, rise > 0.5f);\n") != std::string::npos);
  // another pin is another program, though only setup() and the block's own line say it
  CHECK(with("12").sketch.substr(with("12").sketch.find("0x"), 12) !=
        program.sketch.substr(program.sketch.find("0x"), 12));
  const auto built = build_and_run(program, 100);
  REQUIRE(built.size() == 101);  // the step at 0 and each of the 100 after it
  CHECK(built.back().at(0) > 0.9);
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

TEST_CASE("Names of a flow that are no C++ names, or stand twice, get names that are") {
  const std::vector<std::string> ids = {
      "PID",     "pid",    "min",     "max",     "abs",      "round",      "constrain", "bit",   "sq",
      "word",    "byte",   "PI",      "F",       "PORTB",    "PINB",       "SREG",      "A0",    "DT",
      "SIGNALS", "VALUES", "PROGRAM", "timer",   "computer", "setup",      "loop",      "step",  "blocks",
      "state",   "x",      "dx",      "sample",  "seconds",  "simplicial", "int",       "float", "class",
      "millis",  "delay",  "pinMode", "sin",     "y1",       "index",      "read",      "write", "open",
      "close",   "remove", "uint8_t", "9 lives", "a b",      "a_b",        "a-b",       "__x",   "x__y",
      "_",       "Über",   "温度",    "gain_1",  "gain_1_k", "DEC",        "INPUT"};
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
  graph["edges"] = {wire("PI.y", "gain 1.u"), wire("gain 1.y", "state_2.e"), wire("state_2.u", "gain-1_state.u")};
  watch(graph, {"gain 1.y", "state_2.u", "gain-1_state.y"});
  for (const auto& output : outputs) watch(graph, {output});
  compare(graph);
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
    g["edges"] = {wire("go.y", type == "pid" ? "it.e" : "it.u")};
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

TEST_CASE("A flow that can't be a program is refused, by the block's name, before anything is built") {
  const json go = node("go", "step");
  CHECK(refusal(flow({go, node("size", "absolute")}, {wire("go.y", "size.u")})) ==
        "size: Absolute can't run on a board");
  CHECK(refusal(flow({node("note", "constant", {{"form", "text"}})}, {})) ==
        "note: gives what is no number, which a program can't yet");
  CHECK(refusal(flow({node("wave", "sine")}, {})) ==
        "wave: reads the time between two steps, which a program can't yet");
  CHECK(refusal(flow({node("many", "constant", {{"form", "matrix"}, {"value", "1; 2"}}), node("twice", "gain")},
                     {wire("many.y", "twice.u")})) != "");
  CHECK(refusal(flow({go, node("sampled", "transfer_fn", {{"domain", "z"}})}, {wire("go.y", "sampled.u")})) ==
        "sampled: works in z, which a program can't yet");
  CHECK(refusal(flow({node("first", "sum"), node("second", "gain")},
                     {wire("first.y", "second.u"), wire("second.y", "first.a")}))
            .find("an algebraic loop (") != std::string::npos);
  CHECK(refusal(motor_loop(), {{"solver", "rk45"}}) ==
        "a program needs a solver with fixed steps (Euler, RK2 or RK4): rk45 isn't one");
  // with nothing to integrate the solver doesn't matter
  CHECK(refusal(flow({go}, {}), {{"solver", "rk45"}}) == "");
  CHECK(refusal(flow({go, node("after", "wait")}, {})) != "");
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
  CHECK(has(program.sketch, "const float back = analogIn(0);"));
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
  tk::Target uno = a_board(2);
  uno.step.run_max = 0.5;
  uno.pins = {.analog = {"A0", "A1"},
              .digital = {"2", "3", "4"},
              .pwm = {"3", "9"},
              .interrupt = {"2", "3"},
              .taken = {{.pins = {"9"}, .why = "A Servo takes their timer", .of = "pwm", .by = "two"},
                        {.pins = {"4"}, .why = "Wired on the board"}}};
  const core::ProgramBoard run{.target = uno}, upload{.target = uno, .upload = true};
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
  const json one = flow({node("in", "sense")}, {});
  CHECK(said(one, 0.01, run) == "");

  // the clock step
  CHECK(said(one, 0.0005, run) ==
        "the Uno R3 takes a clock step of 0.001 to 60 s in whole 0.001 s, and this flow's is 0.0005 s");
  CHECK(said(one, 0.0015, upload) != "");
  CHECK(said(one, 61, upload) != "");
  CHECK(said(one, 0.5, run) == "in a run the Uno R3 takes a clock step under 0.5 s, and this flow's is 0.5 s");
  CHECK(said(one, 0.499, run) == "");
  CHECK(said(one, 60, upload) == "");

  // pins
  CHECK(said(flow({node("in", "sense", {{"pin", "A7"}})}, {}), 0.01, run) == "in: the Uno R3 has no analog pin A7");
  CHECK(said(flow({node("out", "drive", {{"pin", "4"}})}, {}), 0.01, run) == "out: the Uno R3 has no PWM pin 4");
  CHECK(said(flow({node("it", "two", {{"a", "4"}})}, {}), 0.01, run) == "it: the Uno R3 has no interrupt pin 4");
  CHECK(said(flow({node("it", "two", {{"b", "4"}})}, {}), 0.01, run) == "it: pin 4 isn't free: Wired on the board");
  CHECK(said(flow({node("it", "two", {{"a", "2"}, {"b", "2"}})}, {}), 0.01, run) ==
        "it: two of its settings are pin 2");
  CHECK(said(flow({node("out", "drive"), node("it", "two")}, {}), 0.01, run) == "it: pin 3 is used by out");
  // taken only while the flow has the block that takes it
  CHECK(said(flow({node("out", "drive", {{"pin", "9"}})}, {}), 0.01, run) == "");
  CHECK(said(flow({node("out", "drive", {{"pin", "9"}}), node("it", "two")}, {}), 0.01, run) ==
        "out: pin 9 isn't free: A Servo takes their timer");

  // signals
  json shown = one;
  watch(shown, {"in.y", "in.y"});
  CHECK(said(shown, 0.01, run) == "");
  watch(shown, {"in.y"});
  CHECK(said(shown, 0.01, run) == "the flow shows 3 signals, and the Uno R3 sends at most 2");
}

TEST_CASE("How a program starts its steps follows the run's settings and whether it is uploaded") {
  const json graph = flow({node("in", "sense")}, {});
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
