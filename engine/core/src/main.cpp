// A station's command line: serve the protocol, or run the starter once (`--run`) for a
// test that checks a station's result without a UI.

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "paperboat/core/server.hpp"
#include "paperboat/core/record.hpp"

namespace paperboat::core {
namespace {

std::mutex g_restart_mutex;
std::vector<std::string> g_restart_args;
std::function<void()> g_restart_handler;

}  // namespace

void remember_args(int argc, char** argv) {
  std::vector<std::string> args;
  args.reserve(static_cast<std::size_t>(std::max(argc, 0)));
  for (int i = 0; i < argc; ++i) {
    if (argv[i]) args.emplace_back(argv[i]);
  }
  remember_args(std::move(args));
}

void remember_args(std::vector<std::string> args) {
  std::lock_guard lock(g_restart_mutex);
  g_restart_args = std::move(args);
}

void set_restart_handler(std::function<void()> on_restart) {
  std::lock_guard lock(g_restart_mutex);
  g_restart_handler = std::move(on_restart);
}

void exec_remembered_args() {
  std::vector<std::string> args;
  {
    std::lock_guard lock(g_restart_mutex);
    args = g_restart_args;
  }
  if (args.empty()) return;
#if defined(_WIN32)
  // The CLI keeps its station in a kill-on-close job: a process started here would die with the
  // CLI when it sees us exit. Ask it to start us again instead, so the rebuilt binary runs.
  if (const char* supervised = std::getenv(kSupervisedEnv); supervised && *supervised) std::exit(kRestartExit);
  // Otherwise start the same program again, detached, and end this one, so the binary that serves
  // the port next is the one just rebuilt (a toolkit install asks for this).
  std::string command;
  for (const auto& arg : args) {
    if (!command.empty()) command += ' ';
    command += '"';
    for (char c : arg) {
      if (c == '"') command += '\\';
      command += c;
    }
    command += '"';
  }
  STARTUPINFOA startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  if (CreateProcessA(nullptr, command.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, nullptr, &startup, &process)) {
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
  }
  std::exit(0);
#else
  std::vector<char*> argv;
  argv.reserve(args.size() + 1);
  for (auto& a : args) argv.push_back(a.data());
  argv.push_back(nullptr);
  execvp(argv[0], argv.data());
#endif
}

bool restart_process() {
  std::function<void()> handler;
  bool has_args = false;
  {
    std::lock_guard lock(g_restart_mutex);
    handler = g_restart_handler;
    has_args = !g_restart_args.empty();
  }
  if (handler) {
    handler();
    return true;
  }
  if (!has_args) return false;
  exec_remembered_args();
  return false;
}

Options parse_options(int argc, char** argv, int default_port) {
  Options options{.port = default_port, .run = false};
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--run") {
      options.run = true;
    } else if (arg == "--catalog") {
      options.catalog = true;
    } else if (arg == "--port" && i + 1 < argc) {
      options.port = std::stoi(argv[++i]);
    } else if (arg == "--var" && i + 1 < argc) {
      const std::string setting = argv[++i];
      const auto eq = setting.find('=');
      if (eq == std::string::npos || eq == 0) throw std::invalid_argument("--var takes name=value, not " + setting);
      options.vars.emplace_back(setting.substr(0, eq), setting.substr(eq + 1));
    } else if (arg == "--duration" && i + 1 < argc) {
      options.duration = std::stod(argv[++i]);
    } else if (arg == "--psf" && i + 1 < argc) {
      options.psf = argv[++i];
    } else {
      throw std::invalid_argument("unknown option " + arg + " (use --port N, --run, --catalog, --duration S, --psf P, --var name=value)");
    }
  }
  return options;
}

namespace {

// `vars` (name, text) set over the variable list `list`, each value read as its variable's type.
json set_vars(json list, const std::vector<std::pair<std::string, std::string>>& vars) {
  for (const auto& [name, text] : vars) {
    auto it = std::ranges::find_if(list, [&](const json& v) { return v.at("name") == name; });
    if (it == list.end()) {
      std::string known;
      for (const auto& v : list) known += (known.empty() ? "" : ", ") + v.at("name").get<std::string>();
      throw std::invalid_argument("--var " + name + ": no such variable" + (known.empty() ? "" : " (this station has " + known + ")"));
    }
    const auto type = it->at("type").get<std::string>();
    json value = text;
    if (type == "number") {
      std::size_t used = 0;
      double x = 0;
      try {
        x = std::stod(text, &used);
      } catch (const std::exception&) {
        used = 0;
      }
      if (used == 0 || used != text.size()) throw std::invalid_argument("--var " + name + ": a number, not \"" + text + "\"");
      value = x;
    } else if (type == "boolean") {
      if (text != "true" && text != "false") throw std::invalid_argument("--var " + name + ": true or false, not \"" + text + "\"");
      value = text == "true";
    }
    it->erase("expr");  // a formula's value set by hand
    (*it)["value"] = std::move(value);
  }
  return list;
}

}  // namespace

json with_vars(const toolkit::Catalog& catalog, const std::vector<std::pair<std::string, std::string>>& vars) {
  return set_vars(catalog.variables.empty() ? json::array() : json::parse(catalog.variables), vars);
}

FlowStart flow_start(const toolkit::Catalog& catalog, const json& psf) {
  FlowStart start{.graph = json::parse(catalog.graph),
                  .station = catalog.station.empty() ? json() : json::parse(catalog.station),
                  .variables = catalog.variables.empty() ? json::array() : json::parse(catalog.variables)};
  if (!psf.is_object()) return start;
  const int format = psf.value("paperboat", 0);
  if (format > 1) throw std::invalid_argument("flow file format " + std::to_string(format) + " is newer than this station reads (1)");
  if (psf.contains("flow") && psf["flow"].is_object()) start.graph = psf["flow"];
  if (psf.contains("run") && psf["run"].is_object()) start.run = psf["run"];
  if (format == 0) {  // full copies
    if (psf.contains("station_objects")) start.station = psf["station_objects"];
    if (psf.contains("variables") && psf["variables"].is_array()) start.variables = psf["variables"];
    return start;
  }
  // Format 1: the overrides over the station's starter, as the page applies them (web/src/project.ts applyOverrides).
  const json overrides = psf.value("overrides", json::object());
  const json variable_changes = overrides.value("variables", json::object());
  for (const auto& [name, change] : variable_changes.items()) {
    auto it = std::ranges::find_if(start.variables, [&](const json& v) { return v.value("name", "") == name; });
    if (it == start.variables.end()) {
      start.misfits.push_back("variables." + name + ": the station has no variable " + name);
    } else if (!change.is_object()) {
      (*it)["value"] = change;
    } else {
      for (const auto& [key, value] : change.items()) {
        if (value.is_null()) it->erase(key);
        else (*it)[key] = value;
      }
    }
  }
  const json changed = overrides.value("objects", json::object());
  const json added = overrides.value("added", json::array());
  if (!start.station.is_object() || !start.station.contains("objects")) {
    for (const auto& [id, o] : changed.items()) start.misfits.push_back("objects." + id + ": the station has no objects");
    for (const auto& o : added) start.misfits.push_back("added." + o.value("id", "") + ": the station has no objects");
  } else {
    const json removed = overrides.value("removed", json::array());
    json objects = json::array();
    for (const auto& o : start.station["objects"])
      if (std::ranges::none_of(removed, [&](const json& r) { return r == o.value("id", ""); })) objects.push_back(o);
    const auto def_of = [&](const std::string& type) -> const toolkit::ObjectDef* {
      for (const auto& e : catalog.objects)
        if (e.def.type == type) return &e.def;
      return nullptr;
    };
    for (const auto& [id, o] : changed.items()) {
      auto it = std::ranges::find_if(objects, [&](const json& x) { return x.value("id", "") == id; });
      if (it == objects.end()) {
        start.misfits.push_back("objects." + id + ": no object " + id);
        continue;
      }
      const toolkit::ObjectDef* def = def_of(it->value("type", ""));
      const json props = o.value("props", json::object()), links = o.value("links", json::object());
      for (const auto& [k, value] : props.items()) {
        if (def && std::ranges::none_of(def->props, [&](const auto& p) { return p.id == k; })) {
          start.misfits.push_back("objects." + id + "." + k + ": " + id + " has no property " + k);
        } else {
          (*it)["props"][k] = value;
        }
      }
      for (const auto& [k, to] : links.items()) {
        if (def && std::ranges::find(def->links, k) == def->links.end()) {
          start.misfits.push_back("objects." + id + "." + k + ": " + id + " has no link " + k);
        } else if (to.is_null()) {
          if (it->contains("links")) (*it)["links"].erase(k);
        } else {
          (*it)["links"][k] = to;
        }
      }
      if (o.contains("pos")) (*it)["pos"] = o["pos"];
    }
    for (const auto& o : added) {
      const std::string id = o.value("id", "");
      if (std::ranges::any_of(objects, [&](const json& x) { return x.value("id", "") == id; })) {
        start.misfits.push_back("added." + id + ": the station has its own " + id);
      } else if (!def_of(o.value("type", ""))) {
        start.misfits.push_back("added." + id + ": the station has no " + o.value("type", "") + " objects");
      } else {
        objects.push_back(o);
      }
    }
    start.station["objects"] = std::move(objects);
  }
  if (psf.contains("variables") && psf["variables"].is_array())  // the flow's own
    for (const auto& v : psf["variables"]) start.variables.push_back(v);
  return start;
}

std::string run_starter(const Station& station, std::ostream& out, const std::vector<std::pair<std::string, std::string>>& vars,
                        std::optional<double> duration) {
  Station headless = station;
  headless.run.real_time = false;
  if (duration) headless.run.duration = *duration;
  const auto& catalog = *station.catalog;
  if (!catalog.missing_imports.empty()) {
    std::string missing;
    for (const auto& m : catalog.missing_imports) missing += (missing.empty() ? "" : ", ") + m;
    out << json({{"type", "log"}, {"level", "error"}, {"text", "cannot run starter: missing required toolkits: " + missing}}).dump() << '\n';
    out << json({{"type", "run.finished"}, {"run", "run-1"}, {"status", "failed"}}).dump() << '\n';
    out.flush();
    return "failed";
  }
  // The flow file's starter (#253), with --var over its variables.
  FlowStart start = flow_start(catalog, station.initial_psf);
  json graph = std::move(start.graph);
  json station_objects = std::move(start.station);
  json variables = set_vars(std::move(start.variables), vars);
  if (start.run.is_object()) headless.run = with_overrides(headless.run, start.run);
  for (const auto& misfit : start.misfits)
    out << json({{"type", "log"}, {"level", "warn"}, {"text", "flow file: left out " + misfit}}).dump() << '\n';
  // A headless record (#277), when `paperboat run/open --record` asked for one.
  std::optional<RunRecord> record;
  if (auto meta = record_meta_from_env()) {
    record.emplace(std::move(*meta), station.engine,
                   json{{"graph", graph}, {"station", station_objects}, {"variables", variables}, {"settings", settings_json(headless.run)}});
  }
  const auto emit = [&out, &record](const json& msg) {
    if (record) {
      try {
        record->add(msg);
      } catch (const std::exception& err) {
        std::cerr << "error: cannot write run record: " << err.what() << '\n';
        record.reset();
      }
    }
    out << msg.dump() << '\n';
  };
  const auto status = run("run-1", graph, station_objects, headless, emit, nullptr, {}, nullptr, variables);
  out.flush();  // a host may end the process right after (the Python bindings do)
  return status;
}

int main(const Station& station, int argc, char** argv, int default_port) {
  {
    std::lock_guard lock(g_restart_mutex);
    if (g_restart_args.empty()) {  // a host (remote.cpp) may have remembered its own command line first
      for (int i = 0; i < argc; ++i)
        if (argv[i]) g_restart_args.emplace_back(argv[i]);
    }
  }
  Options options;
  try {
    options = parse_options(argc, argv, default_port);
  } catch (const std::exception& err) {
    std::cerr << err.what() << '\n';
    return 2;
  }
  Station b = station;
  if (const char* run = std::getenv("PAPERBOAT_RUN"); run && *run) {  // station.toml's [run], from paperboat
    try {
      b.run = with_overrides(b.run, json::parse(run));
    } catch (const std::exception& err) {
      std::cerr << "error: PAPERBOAT_RUN (station.toml [run]): " << err.what() << '\n';
      return 2;
    }
  }
  if (!options.psf.empty()) {
    try {
      b.initial_psf = load_json(options.psf);
      b.initial_psf_name = std::filesystem::path(options.psf).stem().string();
      if (b.initial_psf_name.ends_with(".paperboat")) {
        b.initial_psf_name = b.initial_psf_name.substr(0, b.initial_psf_name.size() - 10);
      }
    } catch (const std::exception& err) {
      std::cerr << "error: cannot load flow file " << options.psf << ": " << err.what() << '\n';
      return 1;
    }
  }
  if (options.catalog) {
    // What the station really offers, with the blocks and station objects its code registered
    json blocks = json::array(), objects = json::array();
    for (const auto& e : b.catalog->entries) blocks.push_back(e.def.type);
    for (const auto& o : b.catalog->objects) objects.push_back(o.def.type);
    std::cout << json{{"blocks", blocks}, {"objects", objects}}.dump() << '\n';
    return 0;
  }
  if (options.run) {
    try {
      return run_starter(b, std::cout, options.vars, options.duration) == "done" ? 0 : 1;
    } catch (const std::invalid_argument& err) {
      std::cerr << err.what() << '\n';
      return 2;
    }
  }
  return serve(b, options.port);
}

}  // namespace paperboat::core
