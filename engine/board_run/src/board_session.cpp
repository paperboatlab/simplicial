#include "paperboat/board_run/board_session.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <ctime>
#include <fstream>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <utility>

#include "paperboat/boards/board_build.hpp"
#include "paperboat/codegen/codegen.hpp"
#include "paperboat/core/board_step.hpp"
#include "paperboat/core/executor.hpp"
#include "paperboat/core/graph.hpp"
#include "paperboat/core/page.hpp"
#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/number.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/toolkit/self.hpp"
#include "paperboat/toolkit/variables.hpp"

namespace paperboat::core {

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;

// What ends a board's program: nothing runs, and the outputs stay off.
constexpr const char* kNothing =
    "// Made by Simplicial: nothing runs.\n#include \"simplicial.h\"\n\nvoid setup() {}\nvoid loop() {}\n";

// How a board's program is built: small, as long as nobody chooses.
constexpr BoardWay kWay = BoardWay::small;

// What a program includes of Simplicial's, written beside it.
BoardFiles own_files() { return {{"simplicial_math.h", kSimplicialMath}}; }

// The solvers whose steps vary: a board steps only every clock step.
bool varies(const std::string& solver) { return solver == "rk45" || solver == "cvode" || solver == "ida"; }

// Whether the job's run has a model behind the pins: the station's ports say which pins they are, the flow has a pin
// block or the station's block, and Real pins wasn't chosen. A flow or a station that can't be read has none: the
// writing says what is wrong with it.
bool behind_model(const BoardJob& job) {
  if (job.kind != BoardJob::Kind::run || job.settings.behind == "real" || !job.spec) return false;
  try {
    const toolkit::Catalog& catalog = *job.spec->catalog;
    const toolkit::Variables variables(job.variables);
    return has_station_pins(toolkit::resolve_graph(job.graph, catalog, variables), catalog,
                            make_station(toolkit::resolve_station(job.station, catalog, variables), catalog));
  } catch (const std::exception&) {
    return false;
  }
}

// The job's flow with the pin blocks at its station's pins, as its program has them: the model's side is made of it.
json with_station_pins(const BoardJob& job) {
  const toolkit::Catalog& catalog = *job.spec->catalog;
  const toolkit::Variables variables(job.variables);
  const auto joined = with_pin_blocks(job.graph, catalog,
                                      make_station(toolkit::resolve_station(job.station, catalog, variables), catalog));
  return joined ? *joined : job.graph;
}

// What the formulas typed into the Board's blocks come to, as a run says them as it starts (core/run.hpp). The program
// was written from these, so they resolve.
json formulas_of(const BoardJob& job) {
  const toolkit::Catalog& catalog = *job.spec->catalog;
  const json resolved = toolkit::resolve_graph(job.graph, catalog, toolkit::Variables(job.variables));
  return board_formulas(job.graph, resolved, catalog);
}

// Nothing is wired to an emulated board, so what a program reads of its pins with no model behind them stays 0. The run
// says so once, with the blocks that read, or nothing where it reads none.
std::optional<json> unwired(const toolkit::Target& target, const Program& program) {
  std::vector<std::string> blocks;  // each once: an encoder reads two pins
  for (const ProgramPin& pin : program.reads)
    if (std::ranges::find(blocks, pin.node) == blocks.end()) blocks.push_back(pin.node);
  if (blocks.empty()) return std::nullopt;
  std::string names;
  for (const std::string& block : blocks) names += (names.empty() ? "" : ", ") + block;
  return json{{"type", "log"},
              {"level", "warn"},
              {"node", blocks.front()},
              {"text", names + ": nothing is behind the emulated " + target.short_name + "'s pins, so " +
                           (blocks.size() == 1 ? "it reads 0" : "they read 0")}};
}

// The board sends its signals every this many steps: about a hundred frames a second, and two where it has none to show.
std::uint8_t every_for(double dt, bool signals) {
  const double steps = std::ceil((signals ? 0.01 : 0.5) / dt - 1e-9);
  return static_cast<std::uint8_t>(std::clamp(steps, 1.0, 255.0));
}

bool lists(const toolkit::Target& target, const std::string& usb) {
  return std::ranges::find(target.usb, usb) != target.usb.end();
}

// The board a setting means: the port it names, when this computer lists it as a serial port; else the first whose USB
// numbers are the target's own. A port a flow names is only ever compared, never opened unless it is one of these.
const FoundBoard* chosen(const std::vector<FoundBoard>& boards, const toolkit::Target* target,
                         const std::string& port) {
  for (const FoundBoard& board : boards)
    if (port.empty() ? target && lists(*target, board.usb) : board.path == port) return &board;
  return nullptr;
}

// Of the computer's ports, those a board can be at: a target's by its numbers, which is called by the target's name, and
// a known serial chip's.
std::vector<FoundBoard> named(std::vector<FoundBoard> ports, const std::vector<toolkit::Target>& targets) {
  for (FoundBoard& port : ports)
    for (const toolkit::Target& target : targets)
      if (lists(target, port.usb)) {
        port.chip = target.name;
        break;
      }
  std::erase_if(ports, [](const FoundBoard& port) { return port.chip.empty(); });
  return ports;
}

// Why the state shows no board for this one, when nothing else says why.
Hindrance no_board(const toolkit::Target& target, const std::vector<FoundBoard>& boards, const std::string& asked) {
  if (!asked.empty()) return {"unplugged", "The flow's port isn't one of this computer's serial ports", {}};
  if (!boards.empty())
    return {"unplugged",
            "No " + target.short_name + " is found by itself; choose its port, a copy shows only its serial chip",
            {}};
  std::string text = "No " + target.short_name + " is plugged in; check the cable, many only charge";
#ifdef __APPLE__
  text += ", and press Allow if the Mac asks";
#endif
  return {"unplugged", text, {}};
}

json refusal(const Hindrance& h) {
  json out = {{"why", h.why}, {"text", h.text}};
  if (!h.command.empty()) out["command"] = h.command;
  return out;
}

// A folder for one build, gone with this.
struct BuildFolder {
  fs::path at = paperboat::platform::new_temp_dir("simplicial-board-");
  BuildFolder() {
    if (at.empty()) throw BoardRefusal("build", "no folder can be made to build in");
  }
  BuildFolder(const BuildFolder&) = delete;
  BuildFolder& operator=(const BuildFolder&) = delete;
  ~BuildFolder() {
    std::error_code ec;
    fs::remove_all(at, ec);
  }
};

// The uploads this computer remembers, by target and port: the Unix time of each.
json uploads(const fs::path& file) {
  std::ifstream in(file);
  json all = in ? json::parse(in, nullptr, /*allow_exceptions=*/false) : json();
  return all.is_object() ? all : json::object();
}

// `list` with the values of its tunable variables as `sent` has them, as a run takes them (Run::tune).
json tuned(json list, const json& sent) {
  if (!list.is_array() || !sent.is_array()) return list;
  for (auto& v : list) {
    if (!v.value("tunable", false) || v.contains("expr")) continue;
    const auto now = std::ranges::find_if(
        sent, [&](const json& x) { return x.value("name", std::string{}) == v.value("name", std::string{}); });
    if (now != sent.end() && !now->contains("expr") && now->contains("value") &&
        now->value("type", std::string{}) == v.value("type", std::string{}))
      v["value"] = now->at("value");
  }
  return list;
}

// The line to an emulator. Its other end is held here too, so the terminal says nothing when the emulator ends: this
// does, once nothing is left to read.
class EmulatorLine final : public BoardPort {
 public:
  EmulatorLine(BoardPort& line, const std::atomic<bool>& ended) : line_(line), ended_(ended) {}
  int read(std::uint8_t* to, int n, std::chrono::milliseconds wait) override {
    const bool ended = ended_;  // asked before the read, so that what it said last is read first
    const int got = line_.read(to, n, wait);
    return got == 0 && ended ? -1 : got;
  }
  bool write(const std::uint8_t* data, int n) override { return !ended_ && line_.write(data, n); }
  std::chrono::steady_clock::time_point now() override { return line_.now(); }

 private:
  BoardPort& line_;
  const std::atomic<bool>& ended_;
};

// What a run calls its board, and what it says when the line to it is gone or nothing comes on it.
std::string called(const toolkit::Target& target, bool emulated) {
  return emulated ? "emulated " + target.short_name : target.short_name;
}
std::string gone(const toolkit::Target& target, bool emulated) {
  return emulated ? "the " + called(target, true) + " stopped: see the Console"
                  : "the line to the " + target.short_name + " went: is the cable in?";
}
std::string silent_after(const toolkit::Target& target, bool emulated) {
  return "the " + called(target, emulated) + " doesn't answer" +
         (emulated ? ": see the Console" : " after the program was sent");
}

// What the results of a run on a board keep as its settings: those its program is written with, and the board. A board
// keeps real time and has nothing between its steps. With a model behind the pins they are the model's, computed here.
json results_settings(const RunSettings& used, const std::string& on, bool model) {
  json settings = settings_json(used);
  settings["on"] = on;
  settings["speed"] = 1;
  if (!model) {
    settings.erase("refine");
    settings.erase("output_step");
  }
  return settings;
}

}  // namespace

struct BoardSession::State {
  explicit State(BoardHost h) : host(std::move(h)) {}

  BoardHost host;
  mutable std::mutex mutex;
  // target.watch
  std::string watched, watched_port;
  // the job under way and what it says
  bool working = false;
  std::string on, port;   // the job's
  bool on_emulator = false;  // it runs an emulated board: what is plugged in is nothing to it
  std::string phase = "ready";
  std::map<std::string, std::pair<std::size_t, std::size_t>> sizes;  // by target: the last program's flash and ram
  std::optional<std::pair<std::uint32_t, std::uint32_t>> stats;      // the longest step, µs, and the late ones
  std::optional<double> sent;  // how far the send is, where the target's file says how to read it
  std::string run;
  std::string said;  // the last target.state: the watch says none twice
  json met;  // what the last job met and the watch can't see, such as a port in use: stands until the next job
  // the program a run follows, for target.set and the flow's variables
  struct Running {
    BoardJob job;
    toolkit::Target target;
    Program program;  // starts: those of the last writing of the flow
    bool model = false;  // a model is behind its pins
    std::uint32_t warned = 0;
  };
  std::optional<Running> running;
  // What a person does for the job's run: the keys held, with "<node>=<value>" for a control given a number. Each of
  // the program's inputs has its own block, which makes of them what the board is to have.
  struct Input {
    ProgramInput of;
    float latest = 0;            // what its block last gave
    float held = 0;              // what the board has of it, as it last acknowledged
    std::vector<float> to_send{};  // not yet sent: at most the first and the newest, so that a tap is seen
    std::optional<float> sent{};  // sent, and not yet acknowledged
    std::chrono::steady_clock::time_point acknowledged{};
  };
  toolkit::KeySet keys;
  std::vector<toolkit::KeySet> before;  // what they were at each change while no run followed yet
  std::vector<Input> inputs;            // of the run that follows
  bool run_job = false;                 // the job under way is a run's
  std::vector<std::pair<std::uint8_t, float>> pending;  // values to send
  std::optional<json> latest;  // the flow's variables, when they changed since the job under way was taken
  std::optional<json> model_variables;  // those, for the model of a run: taken between its steps
  std::mutex apply_mutex;      // one change of them at a time, so that the newest is the last to be sent
  std::condition_variable_any wake;
  std::mutex say_mutex;  // one target.state at a time, so that the last one said is the newest
  std::jthread watcher;
  std::jthread worker;  // declared last: stopped and joined first

  void publish(const std::string& target_id, const std::string& asked_port, const json& refused, bool anyway);
  void work(BoardJob job, std::stop_token stop);
  void job_of(const BoardJob& job, std::stop_token stop);
  void follow(const BoardJob& job, const toolkit::Target& target, Program program, BoardPort& line, bool model,
              std::stop_token stop);
  void follow_emulated(const BoardJob& job, const toolkit::Target& target, const BoardTools& tools,
                       const fs::path& image, Program program, bool model, std::stop_token stop);
  void follow_model(const BoardJob& job, const toolkit::Target& target, Program program, BoardPort& line,
                    BoardLink& link, std::stop_token stop);
  // The program's run has started: the board takes its controls and keys from now on.
  void started_running(const BoardJob& job, const toolkit::Target& target, Program program, bool model);
  // The values a person changed go to the board; one of an input stays there for a step before the next one goes.
  void send_pending(BoardLink& link, std::chrono::steady_clock::time_point now, double dt);
  void say_signal(const std::pair<std::string, std::string>& signal, double t, float value);
  void say_controls(double t);  // said by this computer, which knows what the board has: they take none of its signals
  void send_variables();
  void take_keys(const toolkit::KeySet& held, double dt);  // the inputs' blocks take them; with `mutex` held
  void keys_changed();  // with `mutex` held
  void phase_is(const char* now) {
    {
      std::lock_guard lock(mutex);
      phase = now;
    }
    publish(on, port, nullptr, false);
  }
};

void BoardSession::State::publish(const std::string& target_id, const std::string& asked_port, const json& refused,
                                  bool anyway) {
  std::lock_guard one(say_mutex);
  const std::vector<toolkit::Target> targets = host.targets();
  const auto target = std::ranges::find(targets, target_id, &toolkit::Target::id);
  bool none = false;  // the board is an emulated one
  {
    std::lock_guard lock(mutex);
    none = on_emulator && on == target_id;
  }
  const std::vector<FoundBoard> boards = none ? std::vector<FoundBoard>() : named(host.boards(), targets);
  const FoundBoard* board = chosen(boards, target == targets.end() ? nullptr : &*target, asked_port);

  json message = {
      {"type", "target.state"}, {"on", target_id}, {"state", "ready"}, {"plugged", none || board != nullptr}};
  if (board) message["port"] = board->path;
  json ports = json::array();
  for (const FoundBoard& b : boards)
    ports.push_back({{"port", b.path}, {"name", b.chip}, {"board", target != targets.end() && lists(*target, b.usb)}});
  message["ports"] = std::move(ports);
  if (board) {
    const json all = uploads(host.remembered);
    if (const auto at = all.find(target_id + " " + board->path); at != all.end()) message["uploaded"] = *at;
  }
  // what stands in the way is said with every state until it is gone; a job under way holds the port itself
  json standing;
  bool idle = false;
  {
    std::lock_guard lock(mutex);
    idle = !working;
  }
  if (idle && target != targets.end() && !none) {
    if (board) {
      if (const auto h = host.in_the_way ? host.in_the_way(*board) : std::nullopt) standing = refusal(*h);
    } else {
      const auto taken = host.without_port ? host.without_port(boards) : std::nullopt;
      standing = refusal(taken ? *taken : no_board(*target, boards, asked_port));
    }
  }
  {
    std::lock_guard lock(mutex);
    if (const auto size = sizes.find(target_id); size != sizes.end())
      message["size"] = {{"flash", size->second.first}, {"ram", size->second.second}};
    if (working && on == target_id) {
      message["state"] = phase;
      if (phase == "running" && running) {
        json live = json::array();
        for (std::size_t i = 0; i < running->program.values.size(); ++i) {
          const auto& [node, setting] = running->program.values[i];
          // a variable's is the card's, and a control's is worked on the Board
          if (setting != "name" && !running->program.input(i)) live.push_back({{"node", node}, {"setting", setting}});
        }
        message["live"] = std::move(live);
      }
      if (phase == "sending" && sent) message["sent"] = std::floor(*sent * 100) / 100;
      if (stats) {
        message["step_us"] = stats->first;
        message["late"] = stats->second;
      }
    }
    // what stands in the way comes before what a job met: it says the command too
    if (!standing.is_null()) {
      message["refused"] = standing;
      met = nullptr;
    } else if (!refused.is_null()) {
      message["refused"] = refused;
    } else if (!working && !met.is_null()) {
      message["refused"] = met;
    }
    const std::string text = message.dump();
    if (!anyway && text == said) return;
    said = text;
  }
  host.emit(message);
}

void BoardSession::State::work(BoardJob job, std::stop_token stop) {
  json refused;
  const auto refuse = [&](const std::string& why, const std::string& text, const std::string& node) {
    if (stop.stop_requested()) return;
    refused = {{"why", why}, {"text", text}};
    if (!node.empty()) refused["node"] = node;
  };
  try {
    job_of(job, stop);
  } catch (const BoardRefusal& e) {
    refuse(e.why, e.what(), {});
  } catch (const ProgramError& e) {
    refuse(e.node.empty() ? "flow" : "block", e.what(), e.node);
  } catch (const std::exception& e) {
    refuse("build", e.what(), {});
  }
  {
    std::lock_guard lock(mutex);
    working = false;
    phase = "ready";
    running.reset();
    pending.clear();
    inputs.clear();
    keys.clear();
    before.clear();
    run_job = false;
    stats.reset();
    sent.reset();
    run.clear();
    // a port in use, a build that failed: nothing the watch would find, so it stays said
    if (!refused.is_null() && refused["why"] != "rights" && refused["why"] != "unplugged") met = refused;
  }
  publish(job.on, job.port, refused, true);
}

void BoardSession::State::job_of(const BoardJob& job, std::stop_token stop) {
  if (job.on.empty()) throw BoardRefusal("flow", "the flow names no board to run on");
  const std::vector<toolkit::Target> targets = host.targets();
  const auto found = std::ranges::find(targets, job.on, &toolkit::Target::id);
  if (found == targets.end())
    throw BoardRefusal("package",
                       job.on + " isn't on this computer: install the package " + job.on.substr(0, job.on.find('/')));
  const toolkit::Target& target = *found;
  // An emulated board is the board with its emulator at the end of the line: nothing is sent to it, and it keeps nothing.
  const bool emulated = job.settings.emulated;
  if (emulated) {
    if (target.commands.emulate.empty()) throw BoardRefusal("flow", "the " + target.short_name + " has no emulator");
    if (job.kind == BoardJob::Kind::upload)
      throw BoardRefusal("flow", "an emulated board keeps no program: Upload is for a real one");
    if (job.settings.behind == "real") throw BoardRefusal("flow", "an emulated board has no real pins: choose Model");
  }

  Program program;
  const bool model = behind_model(job);
  // where a station is only described, nothing would stand behind the pins: its objects compute nothing
  if (model && job.spec->catalog->behind_pins != toolkit::BehindPins::runs) {
    const bool again = job.spec->catalog->behind_pins == toolkit::BehindPins::export_again;
    if (emulated)
      throw BoardRefusal("flow", again ? "export this station again to run its model on an emulated board"
                                       : "this station can't run its model on an emulated board yet");
    throw BoardRefusal("flow",
                       again ? "export this station again to run its model behind a board's pins, or choose Real pins"
                             : "this station can't run its model behind a board's pins yet: choose Real pins");
  }
  std::string kept;  // the sketch that is kept beside the flow: the one with the real pins behind it
  if (job.kind == BoardJob::Kind::end) {
    program.sketch = kept = kNothing;
  } else {
    if (!job.spec) throw BoardRefusal("flow", "this station can't run a flow on a board");
    RunSettings settings = job.settings;
    if (varies(settings.solver)) settings.solver = varies(job.spec->run.solver) ? "rk4" : job.spec->run.solver;
    phase_is("writing");
    const ProgramBoard board{.target = target,
                             .upload = job.kind == BoardJob::Kind::upload,
                             .confirmed = job.kind == BoardJob::Kind::upload ? job.confirmed : json(),
                             .model = model};
    program = write_program(*job.spec, job.graph, settings, job.station, job.variables, job.name, &board);
    kept = program.sketch;
    if (model && job.settings.keep) {
      RunSettings real = settings;
      real.behind = "real";
      const ProgramBoard as_it_is{.target = target};
      kept = write_program(*job.spec, job.graph, real, job.station, job.variables, job.name, &as_it_is).sketch;
    }
    if (job.kind == BoardJob::Kind::run && host.written)
      host.written(job.id, results_settings(model ? job.settings : settings, job.on, model));
  }

  std::string path;  // the board's port
  if (!emulated) {
    const std::vector<FoundBoard> boards = named(host.boards(), targets);
    const FoundBoard* board = chosen(boards, &target, job.port);
    if (!board) throw BoardRefusal("unplugged", no_board(target, boards, job.port).text);
    path = board->path;
  }
  const BoardTools tools = board_tools(target, host.tools);
  if (job.kind != BoardJob::Kind::end && job.settings.keep && !job.beside.empty())
    keep_sketch(target, kept, own_files(), job.beside, job.name);

  const BuildFolder folder;
  const BoardLog log = [this](const std::string& line) { host.log("error", line); };
  phase_is("building");
  write_board_folder(target, program.sketch, own_files(), folder.at, model);
  const BoardImage image = build_board(target, tools, folder.at, kWay, log, stop);
  {
    std::lock_guard lock(mutex);
    if (job.kind != BoardJob::Kind::end) sizes[job.on] = {image.flash, image.ram};
  }
  if (stop.stop_requested()) return;
  if (emulated) return follow_emulated(job, target, tools, image.image, std::move(program), model, stop);

  // A program that has the port open would mix its reading with ours, and a system doesn't always keep a second one out.
  if (const std::string other = host.holder ? host.holder(path) : std::string(); !other.empty())
    throw BoardRefusal("busy", other + " holds " + path + ": close it there");
  // Opened first, so that a port that is busy, or not this account's, is said so: the package's sender says it in a page of lines.
  if (const OpenedPort opened = host.open(path, target.baud.value_or(sbp::BAUD)); opened.error != PortError::none) {
    if (opened.error == PortError::no_right) throw BoardRefusal("rights", "Your account may not use " + path);
    if (opened.error == PortError::busy)
      throw BoardRefusal("busy", "Another program holds " + path + ": close it there");
    if (opened.error == PortError::missing) throw BoardRefusal("unplugged", "No board is at " + path + " any more");
    throw BoardRefusal("send", path + " didn't open: " + opened.why);
  }
  {
    const std::shared_ptr<void> held = host.sending ? host.sending() : nullptr;
    {
      std::lock_guard lock(mutex);
      if (!target.send_progress.bars.empty()) sent = 0.0;
    }
    phase_is("sending");
    // never stopped midway: half a program is none
    send_board(target, tools, image.image, path, log, {}, [this](double done) {
      {
        std::lock_guard lock(mutex);
        sent = done;
      }
      publish(on, port, nullptr, false);
    });
  }

  json remember = uploads(host.remembered);
  if (job.kind == BoardJob::Kind::upload) remember[job.on + " " + path] = std::time(nullptr);
  else remember.erase(job.on + " " + path);  // a run or an end has taken the program that was there
  std::error_code ec;
  fs::create_directories(host.remembered.parent_path(), ec);
  std::ofstream(host.remembered) << remember.dump(1) << '\n';

  if (job.kind == BoardJob::Kind::run && !stop.stop_requested()) {
    const OpenedPort opened = host.open(path, target.baud.value_or(sbp::BAUD));
    if (opened.error != PortError::none) throw BoardRefusal("lost", path + " didn't open again: " + opened.why);
    follow(job, target, std::move(program), *opened.port, model, stop);
  }
}

void BoardSession::State::follow_emulated(const BoardJob& job, const toolkit::Target& target, const BoardTools& tools,
                                          const fs::path& image, Program program, bool model, std::stop_token stop) {
  const OpenedLine line = host.line();
  if (!line.port)
    throw BoardRefusal("send", "the emulated " + target.short_name + " has no line to this computer: " + line.why);
  std::atomic<bool> ended = false;
  EmulatorLine to(*line.port, ended);
  // ends with this run, before the folder it runs in goes
  const std::jthread emulator([&](std::stop_token ends) {
    try {
      emulate_board(
          target, tools, image, line.path, [this](const std::string& text) { host.log("error", text); }, ends);
    } catch (const std::exception& e) {
      host.log("error", e.what());
    }
    ended = true;
  });
  follow(job, target, std::move(program), to, model, stop);
}

void BoardSession::State::started_running(const BoardJob& job, const toolkit::Target& target, Program program,
                                          bool model) {
  const double dt = job.settings.dt;
  {
    std::lock_guard lock(mutex);
    run = job.id;
    phase = "running";
    for (const ProgramInput& input : program.inputs) {
      const float start = program.starts.at(input.value);
      inputs.push_back({.of = input, .latest = start, .held = start});
    }
    running = Running{job, target, std::move(program), model};
    for (const toolkit::KeySet& held : before) take_keys(held, dt);  // done while the program was written and sent
    before.clear();
    stats.reset();
    model_variables = model ? latest : std::nullopt;
  }
  publish(on, port, nullptr, false);
  send_variables();  // what changed while the program was written, built and sent
}

void BoardSession::State::send_pending(BoardLink& link, std::chrono::steady_clock::time_point now, double dt) {
  // a value of an input stays on the board for a step before the next one goes: a tap is seen
  const auto a_step =
      std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(dt + 0.005));
  std::vector<std::pair<std::uint8_t, float>> send;
  {
    std::lock_guard lock(mutex);
    send.swap(pending);
    for (State::Input& input : inputs) {
      const auto index = static_cast<std::uint8_t>(input.of.value);
      if (input.sent) {
        if (link.unconfirmed(index)) continue;
        input.held = *input.sent;
        input.sent.reset();
        input.acknowledged = now;
      }
      if (input.to_send.empty() || now - input.acknowledged < a_step) continue;
      input.sent = input.to_send.front();
      input.to_send.erase(input.to_send.begin());
      send.emplace_back(index, *input.sent);
    }
  }
  for (const auto& [index, value] : send) link.set(index, value);
}

void BoardSession::State::say_signal(const std::pair<std::string, std::string>& signal, double t, float value) {
  json sample = {{"type", "signal"}, {"node", signal.first}, {"t", t}, {"v", value}};
  if (signal.second != "in") sample["port"] = signal.second;
  host.emit(sample);
}

void BoardSession::State::say_controls(double t) {
  std::vector<std::pair<std::string, float>> worked;  // each control and what the board has of it
  {
    std::lock_guard lock(mutex);
    for (const State::Input& input : inputs) worked.emplace_back(input.of.node, input.held);
  }
  for (const auto& [node, value] : worked) host.emit({{"type", "signal"}, {"node", node}, {"t", t}, {"v", value}});
}

void BoardSession::State::follow(const BoardJob& job, const toolkit::Target& target, Program program, BoardPort& line,
                                 bool model, std::stop_token stop) {
  BoardLink link(line);
  const bool emulated = job.settings.emulated;
  const std::string lost = gone(target, emulated);

  // many boards start again as their port opens, and say nothing for a moment
  std::optional<BoardHello> hello;
  link.on_hello = [&](const BoardHello& h) { hello = h; };
  const auto opened_at = line.now();
  auto asked = opened_at;
  while (!(hello && (hello->version != sbp::VERSION || hello->program == program.id))) {
    if (stop.stop_requested()) return;
    if (!link.poll(50ms)) throw BoardRefusal("lost", lost);
    if (line.now() - opened_at > 5s) throw BoardRefusal("send", silent_after(target, emulated));
    if (line.now() - asked > 1s) {
      link.ask();
      asked = line.now();
    }
  }
  if (hello->version != sbp::VERSION)
    throw BoardRefusal("send",
                       "the library of " + target.id + " speaks another version of the line: update the package");

  if (model && !hello->pins)
    throw BoardRefusal("package",
                       "the library of " + target.id + " can't run a model behind its pins: update the package");
  if (model) return follow_model(job, target, std::move(program), line, link, stop);

  const std::string id = job.id;
  const double dt = job.settings.dt, duration = job.settings.duration;
  const std::vector<std::pair<std::string, std::string>> signals = program.signals;
  const bool worked_on = !program.inputs.empty();
  json started = {{"type", "run.started"}, {"run", id}, {"duration", duration}};
  if (json formulas = formulas_of(job); !formulas.empty()) started["formulas"] = std::move(formulas);
  const std::optional<json> note = emulated ? unwired(target, program) : std::nullopt;
  host.emit(started);
  if (note) host.emit(*note);
  started_running(job, target, std::move(program), false);

  double reached = 0, counted = 0;  // the run's time the board has said, and what the page was last told of it
  std::uint32_t step_us = 0, late = 0;
  std::optional<BoardStopped> ended;
  link.on_signals = [&](const BoardSignals& s) {
    const double t = s.step * dt;
    step_us = std::max<std::uint32_t>(step_us, s.step_us);
    late = s.late;
    if (duration > 0 && t > duration + dt / 2) return;
    reached = t;
    for (std::size_t i = 0; i < s.values.size() && i < signals.size(); ++i) say_signal(signals[i], t, s.values[i]);
    say_controls(t);  // with them
  };
  link.on_stopped = [&](const BoardStopped& s) { ended = s; };
  bool restarted = false;
  link.on_restarted = [&] { restarted = true; };
  link.go(every_for(dt, !signals.empty() || worked_on));

  const auto went = line.now();
  auto told = went;
  bool there = true;
  while (!stop.stop_requested() && !ended && !restarted) {
    send_pending(link, line.now(), dt);
    if (!(there = link.poll(50ms))) break;
    // how far a run with a length is, as a run on this computer says it: the page's clock is the length times this
    if (duration > 0 && reached > counted) {
      counted = reached;
      host.emit({{"type", "run.progress"}, {"run", id}, {"fraction", std::min(1.0, reached / duration)}});
    }
    // by the board's steps, or, should none say so, by this computer's clock
    if (duration > 0 &&
        (reached >= duration - dt / 2 || line.now() - went > std::chrono::duration<double>(duration) + 1s))
      break;
    if (line.now() - told >= 1s && step_us > 0) {
      {
        std::lock_guard lock(mutex);
        stats = {step_us, late};
      }
      publish(on, port, nullptr, false);
      step_us = 0;
      told = line.now();
    }
  }

  const bool cancelled = stop.stop_requested();
  const bool by_board = ended && ended->why != sbp::BY_COMPUTER;
  if (there) {
    link.stop();  // every output off
    const auto stopping = line.now();
    while (!ended && line.now() - stopping < 500ms && link.poll(20ms)) {
    }
  }
  const bool failed = !there || by_board || restarted;
  if (duration > 0 && !cancelled && !failed) host.emit({{"type", "run.progress"}, {"run", id}, {"fraction", 1.0}});
  host.emit({{"type", "run.finished"}, {"run", id}, {"status", cancelled ? "cancelled" : failed ? "failed" : "done"}});
  if (cancelled) return;
  if (!there) throw BoardRefusal("lost", lost);
  if (restarted)
    throw BoardRefusal("stopped", "the " + called(target, emulated) + " started again in the middle of the run" +
                                      (emulated ? "" : ": does what hangs on it take more current than USB gives?"));
  if (by_board && ended->why == sbp::LATE)
    throw BoardRefusal("stopped", "a step started late, and the flow's Late step is Stop: the board stopped");
  if (by_board)
    throw BoardRefusal("stopped", ended->why == sbp::LOST ? "the board didn't hear the computer, and stopped"
                                                          : "the board stopped by itself");
}

// A run with a model behind the pins. The model runs here, a major step at a time, and the board takes a step each time
// the model has what its program reads; what the board writes stands until its next step. No pin of the board is set up.
void BoardSession::State::follow_model(const BoardJob& job, const toolkit::Target& target, Program program,
                                       BoardPort& line, BoardLink& link, std::stop_token stop) {
  using Clock = std::chrono::steady_clock;
  const auto seconds = [](double s) {
    return std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(s));
  };
  const std::string id = job.id;
  const double dt = job.settings.dt;

  std::optional<BoardOuts> came;  // the last the board sent
  std::optional<BoardStopped> ended;
  bool restarted = false, there = true, silent = false;
  link.on_outs = [&](const BoardOuts& o) { came = o; };
  link.on_stopped = [&](const BoardStopped& s) { ended = s; };
  link.on_restarted = [&] { restarted = true; };
  const auto over = [&] { return stop.stop_requested() || ended || restarted || !there || silent; };
  // Sends what the model gives the pins for step k, again while no answer comes, until the board's answer for it (or
  // for a later step, where one of its own took long) is here. False: the run is over.
  const auto answered = [&](std::uint32_t k, bool clockless, std::span<const float> values) {
    // a step on the board's clock is answered at its tick, at the latest a period after its values came
    const Clock::duration again = std::max<Clock::duration>(100ms, seconds(1.5 * dt));
    const auto from = line.now();
    auto asked = from;
    link.pins(k, clockless, values);
    while (!over() && !(came && came->step >= k)) {
      send_pending(link, line.now(), dt);
      if (!(there = link.poll(20ms))) break;
      if (line.now() - asked >= again) {
        link.pins(k, clockless, values);
        asked = line.now();
      }
      silent = !(came && came->step >= k) && line.now() - from > 2s + seconds(dt);
    }
    return !over();
  };

  // How long a step takes over the line, before anything runs: the board answers each at once until it is told to go.
  // The first isn't timed: a board that started again as its port opened answers it only once it is up.
  const std::vector<float> nothing(program.reads.size(), 0.0f);
  constexpr int kProbes = 20;
  Clock::duration slowest{};
  for (int i = 0; i <= kProbes; ++i) {
    came.reset();
    const auto from = line.now();
    if (!answered(0, false, nothing)) break;
    if (i > 0) slowest = std::max(slowest, line.now() - from);
  }
  // a shorter step can't keep the board's clock: the steps go as fast as the line takes them
  const bool clockless = slowest >= seconds(dt);
  came.reset();
  answered(0, clockless, nothing);  // the board reads at go how its steps are to run
  // Every answer before go says step 0, as step 0's own does, and a board that started slowly is still answering what
  // waited for it. It answers in order, so once it acknowledges this, none of those is on its way any more. (No
  // program has a value 255: the board sets nothing by it.)
  link.set(255, 0);
  for (auto heard = line.now(); !over() && !link.settled();) {
    came.reset();
    if (!(there = link.poll(20ms))) break;
    if (came) heard = line.now();
    silent = !link.settled() && line.now() - heard > 2s + seconds(dt);
  }
  if (stop.stop_requested()) return;
  if (!there) throw BoardRefusal("lost", gone(target, job.settings.emulated));
  if (over()) throw BoardRefusal("send", silent_after(target, job.settings.emulated));
  if (clockless)
    host.log("warn", "a step over the line takes about " +
                         toolkit::number_text(std::ceil(std::chrono::duration<double, std::milli>(slowest).count())) +
                         " ms, and the flow's is " + toolkit::number_text(dt * 1000) +
                         " ms: the run is slower than real time");

  const std::vector<std::pair<std::string, std::string>> signals = program.signals;
  const std::size_t reads = program.reads.size(), writes = program.writes.size();
  // what the board says of a block, the model's run doesn't say again where the block stands on both sides
  std::set<std::pair<std::string, std::string>> boards(signals.begin(), signals.end());
  for (const ProgramInput& input : program.inputs) boards.insert({input.node, "in"});
  json finished;  // the model's run.finished, said here once the board has stopped
  const json formulas = formulas_of(job);
  const Emit emit = [&](const json& m) {
    const std::string type = m.value("type", "");
    if (type == "run.finished") {
      finished = m;
    } else if (type == "run.started") {
      json started = m;
      if (!formulas.empty()) started["formulas"] = formulas;
      host.emit(started);
      started_running(job, target, std::move(program), true);
    } else if (type != "signal" || !boards.contains({m.value("node", ""), m.value("port", "in")})) {
      host.emit(m);
    }
  };
  json settings = settings_json(job.settings);
  settings.erase("solvers");
  const KeysNow held = [this] {
    std::lock_guard lock(mutex);
    return keys;
  };
  const VariablesNow changed = [this]() -> std::optional<json> {
    std::lock_guard lock(mutex);
    return std::exchange(model_variables, std::nullopt);
  };
  std::uint32_t step_us = 0, late = 0, waited = 0;  // of the board's steps, as it says them
  auto told = line.now();
  bool told_go = false;
  const BoardStep::Exchange exchange = [&](double t, std::span<const double> read, std::span<double> written) {
    if (over()) return false;
    if (!std::exchange(told_go, true)) {
      came.reset();  // the answer before go says step 0 too: step 0's values are still to be sent
      link.go(1);
    }
    const auto k = static_cast<std::uint32_t>(std::llround(t / dt));
    // (a block has a port on each side: where the program reads or writes nothing, one is left unused)
    const std::vector<float> values(read.begin(), read.begin() + static_cast<std::ptrdiff_t>(reads));
    if (!(came && came->step >= k) && !answered(k, clockless, values)) return false;
    if (came->values.size() != writes + signals.size()) {
      silent = true;
      return false;
    }
    for (std::size_t i = 0; i < writes; ++i) written[i] = came->values[i];
    step_us = std::max<std::uint32_t>(step_us, came->step_us);
    late = came->late;
    waited = came->waited;
    for (std::size_t i = 0; i < signals.size(); ++i) say_signal(signals[i], t, came->values[writes + i]);
    say_controls(t);
    if (line.now() - told >= 1s && step_us > 0) {
      {
        std::lock_guard lock(mutex);
        stats = {step_us, late};
      }
      publish(on, port, nullptr, false);
      step_us = 0;
      told = line.now();
    }
    send_pending(link, line.now(), dt);
    return true;
  };

  const json side = model_side(with_station_pins(job), program);
  const std::stop_source unstopped;  // the board's steps say when the model's run is over
  job.page->run(id, side, job.station, job.variables, settings, emit, nullptr,
                {.keys = held, .tune = changed, .paced = false, .board = exchange}, unstopped.get_token());

  const bool cancelled = stop.stop_requested();
  const bool by_board = ended && ended->why != sbp::BY_COMPUTER;
  if (there) {
    link.stop();
    const auto stopping = line.now();
    while (!ended && line.now() - stopping < 500ms && link.poll(20ms)) {
    }
  }
  const bool failed = !there || silent || by_board || restarted;
  if (finished.is_null()) finished = {{"type", "run.finished"}, {"run", id}, {"status", "failed"}};
  if (cancelled) finished["status"] = "cancelled";
  else if (failed) finished["status"] = "failed";
  host.emit(finished);
  if (cancelled) return;
  const std::string name = called(target, job.settings.emulated);
  if (!there) throw BoardRefusal("lost", gone(target, job.settings.emulated));
  if (silent) throw BoardRefusal("stopped", "the " + name + " stopped answering");
  if (restarted) throw BoardRefusal("stopped", "the " + name + " started again in the middle of the run");
  if (by_board && ended->why == sbp::LATE)
    throw BoardRefusal("stopped", "a step started late, and the flow's Late step is Stop: the board stopped");
  if (by_board) throw BoardRefusal("stopped", "the board stopped by itself");
  if (waited > 0 && !clockless)
    host.log("warn",
             toolkit::integer_text(waited) +
                 " of the board's steps waited for the model: it and the line take longer than the flow's step");
}

void BoardSession::State::take_keys(const toolkit::KeySet& held, double dt) {
  for (Input& input : inputs) {
    toolkit::Context ctx;
    ctx.dt = dt;
    ctx.node = input.of.node;
    ctx.keys_down = &held;
    const auto value = static_cast<float>(toolkit::get_or(input.of.block->step(ctx, {}), input.of.port, 0.0));
    if (value == input.latest) continue;
    input.latest = value;
    if (input.to_send.size() < 2) input.to_send.push_back(value);
    else input.to_send.back() = value;
  }
}

void BoardSession::State::keys_changed() {
  if (running) return take_keys(keys, running->job.settings.dt);
  // no run follows yet: kept in order, so that a switch flipped twice meanwhile is where it was
  if (before.size() == 64) before.erase(before.begin());
  before.push_back(keys);
}

// What the flow's variables make of the running program, against what the board has. Nothing while no run follows it
// yet: the run sends it as it starts.
void BoardSession::State::send_variables() {
  std::lock_guard one(apply_mutex);
  std::unique_lock lock(mutex);
  if (!running || !latest) return;
  const Running now = *running;
  const json list = *latest;
  lock.unlock();

  RunSettings settings = now.job.settings;
  if (varies(settings.solver)) settings.solver = varies(now.job.spec->run.solver) ? "rk4" : now.job.spec->run.solver;
  Program next;
  try {
    const ProgramBoard board{.target = now.target, .model = now.model};
    next = write_program(*now.job.spec, now.job.graph, settings, now.job.station, tuned(now.job.variables, list),
                         now.job.name, &board);
  } catch (const std::exception& e) {
    host.log("warn", std::string("the board keeps its values: ") + e.what());
    return;
  }

  lock.lock();
  if (!running || running->program.values != next.values || next.values.size() != running->program.starts.size()) {
    lock.unlock();
    host.log("warn", "the board takes this change with the next Run or Upload");
    return;
  }
  // what the flow says now that it didn't before: what target.set changed stays, and a control is the person's
  for (std::size_t i = 0; i < next.starts.size(); ++i)
    if (next.starts[i] != running->program.starts[i] && !running->program.input(i))
      pending.emplace_back(static_cast<std::uint8_t>(i), next.starts[i]);
  running->program.starts = next.starts;
  const bool other = next.id != running->program.id && next.id != running->warned;
  if (other) running->warned = next.id;
  lock.unlock();
  // a setting that is written into the program changed with them
  if (other) host.log("warn", "part of this change needs the next Run or Upload");
}

BoardSession::BoardSession(BoardHost host) : state_(std::make_unique<State>(std::move(host))) {}

BoardSession::~BoardSession() { stop(); }

void BoardSession::watch(const std::string& on, const std::string& port) {
  State& s = *state_;
  {
    std::lock_guard lock(s.mutex);
    if (on != s.watched || port != s.watched_port) s.met = nullptr;
    if (!s.working) s.on_emulator = false;  // a board is asked after
    s.watched = on;
    s.watched_port = port;
  }
  if (on.empty()) return;
  s.publish(on, port, nullptr, true);
  if (s.watcher.joinable()) return;
  s.watcher = std::jthread([&s](std::stop_token stop) {
    std::mutex tick;
    std::unique_lock lock(tick);
    while (!stop.stop_requested()) {
      s.wake.wait_for(lock, stop, 1s, [] { return false; });
      if (stop.stop_requested()) return;
      std::string seen, at;
      {
        std::lock_guard held(s.mutex);
        if (s.working && s.on == s.watched) continue;  // the job says its own
        seen = s.watched;
        at = s.watched_port;
      }
      if (!seen.empty()) s.publish(seen, at, nullptr, false);
    }
  });
}

void BoardSession::start(BoardJob job) {
  State& s = *state_;
  // taken before the job under way ends: between the two there is no moment with neither
  std::shared_ptr<void> counted = s.host.counted ? s.host.counted() : nullptr;
  s.worker.request_stop();
  if (s.worker.joinable()) s.worker.join();
  {
    std::lock_guard lock(s.mutex);
    s.working = true;
    s.on = job.on;
    s.port = job.port;
    s.on_emulator = job.settings.emulated;
    s.phase = "ready";
    s.latest.reset();
    s.met = nullptr;
    s.run_job = job.kind == BoardJob::Kind::run;
  }
  s.worker = std::jthread([&s, job = std::move(job), counted = std::move(counted)](std::stop_token stop) mutable {
    s.work(std::move(job), stop);
    counted.reset();
  });
}

bool BoardSession::cancel() {
  State& s = *state_;
  if (!busy()) return false;
  s.worker.request_stop();
  return true;
}

void BoardSession::stop() {
  state_->worker.request_stop();
  if (state_->worker.joinable()) state_->worker.join();
}

bool BoardSession::busy() const {
  std::lock_guard lock(state_->mutex);
  return state_->working;
}

std::string BoardSession::run() const {
  std::lock_guard lock(state_->mutex);
  return state_->run;
}

bool BoardSession::set(const std::string& node, const std::string& setting, double value) {
  State& s = *state_;
  std::lock_guard lock(s.mutex);
  if (!s.running || !std::isfinite(value)) return false;
  const auto& values = s.running->program.values;
  const auto at = std::ranges::find(values, std::pair{node, setting});
  const auto i = static_cast<std::size_t>(at - values.begin());
  if (at == values.end() || setting == "name" || s.running->program.input(i)) return false;
  s.pending.emplace_back(static_cast<std::uint8_t>(i), static_cast<float>(value));
  return true;
}

void BoardSession::key(const std::string& key, bool down) {
  State& s = *state_;
  std::lock_guard lock(s.mutex);
  if (!s.run_job || key.empty()) return;
  if (down) s.keys.insert(key);
  else s.keys.erase(key);
  s.keys_changed();
}

void BoardSession::control(const std::string& node, double value) {
  State& s = *state_;
  std::lock_guard lock(s.mutex);
  if (!s.run_job || !std::isfinite(value)) return;
  toolkit::set_control(s.keys, node, value);
  s.keys_changed();
}

void BoardSession::variables(const json& list) {
  State& s = *state_;
  {
    std::lock_guard lock(s.mutex);
    if (!s.working) return;
    s.latest = list;
    if (s.running && s.running->model) s.model_variables = list;
  }
  s.send_variables();
}

void use_boards() {
  set_boards([](BoardsHost session) -> std::unique_ptr<Boards> {
    BoardHost host;
    static_cast<BoardsHost&>(host) = std::move(session);
    host.boards = [] { return find_boards(); };
    host.open = [](const std::string& path, std::uint32_t baud) { return open_serial(path, baud); };
    host.in_the_way = [](const FoundBoard& board) { return in_the_way(board); };
    host.without_port = [](const std::vector<FoundBoard>& boards) { return without_port(boards); };
    host.holder = [](const std::string& path) { return port_holder(path); };
    host.tools = toolkit::paperboat_home() / "tools";
    host.remembered = toolkit::paperboat_home() / "cache" / "simplicial" / "boards.json";
    return std::make_unique<BoardSession>(std::move(host));
  });
}

}  // namespace paperboat::core
