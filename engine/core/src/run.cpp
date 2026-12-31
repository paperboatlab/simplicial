#include "paperboat/core/run.hpp"

#include "paperboat/core/board_step.hpp"

#include "paperboat/core/executor.hpp"

#include "measuring.hpp"

#include <paperboat/toolkit/breaks.hpp>
#include <paperboat/toolkit/model.hpp>
#include <paperboat/toolkit/number.hpp>
#include <paperboat/toolkit/series_data.hpp>
#include <paperboat/toolkit/solve.hpp>
#include <paperboat/toolkit/target.hpp>
#include <paperboat/toolkit/variables.hpp>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <new>
#include <optional>
#include <set>
#include <stdexcept>
#include <thread>
#include <variant>

namespace paperboat::core {

namespace {

json log_msg(const std::string& level, const std::string& text) {
  return {{"type", "log"}, {"level", level}, {"text", text}};
}

std::string format_values(const toolkit::Values& values) {
  std::string out;
  for (const auto& [k, v] : values) {
    if (const double* number = std::get_if<double>(&v))
      out += (out.empty() ? "" : ", ") + k + " = " + toolkit::number_text(*number, 4);
  }
  return out;
}

// Whether `id` is a block of `graph` or an object of `station` (else a variable's name).
bool names_node(const json& graph, const json& station, const std::string& id) {
  auto has = [&](const json& doc, const char* list) {
    if (!doc.is_object() || !doc.contains(list)) return false;
    return std::ranges::any_of(doc.at(list), [&](const json& n) { return n.value("id", std::string{}) == id; });
  };
  return !id.empty() && (has(graph, "nodes") || has(station, "objects"));
}

// What the Variable block reads: a number, a boolean as 1 or 0, a matrix as a matrix, the rest as text.
toolkit::Values variable_values(const toolkit::Variables& vars) {
  toolkit::Values out;
  const json all = vars.values();
  for (const auto& [name, v] : all.items()) {
    if (v.is_number()) out[name] = v.get<double>();
    else if (v.is_boolean()) out[name] = v.get<bool>() ? 1.0 : 0.0;
    else if (v.is_string() && vars.type_of(name) == "matrix") {
      // a matrix as a matrix ("1 2; 3 4", Julix's rows included), as a param bound to it takes it
      try {
        out[name] = toolkit::parse_matrix_rows(v.get<std::string>(), name);
      } catch (const std::invalid_argument&) {
        out[name] = v.get<std::string>();  // not rows: the Variable block passes the text, as before
      }
    } else if (v.is_string()) out[name] = v.get<std::string>();
  }
  return out;
}

json entities_json(const std::vector<toolkit::Entity>& list) {
  json out = json::array();
  for (const auto& e : list) out.push_back(entity_json(e));
  return out;
}

// A block a run-once took from the cache: it gives the outputs and draws what it did then.
class Reused final : public toolkit::Block {
 public:
  explicit Reused(std::shared_ptr<const RunCache::Entry> entry) : entry_(std::move(entry)) {}
  toolkit::Values step(const toolkit::Context&, const toolkit::Values&) override { return entry_->outputs; }
  std::vector<toolkit::Entity> entities() const override { return entry_->entities; }
  bool stateless() const override { return true; }

 private:
  std::shared_ptr<const RunCache::Entry> entry_;
};

// A value in a cache signature: exact (a number keeps every digit; inf and nan are named).
json signature_value(const toolkit::Value& value) {
  const auto number = [](double x) -> json {
    if (std::isnan(x)) return "nan";
    if (std::isinf(x)) return x > 0 ? "inf" : "-inf";
    return x;
  };
  if (const double* x = std::get_if<double>(&value)) return number(*x);
  if (const auto* v = std::get_if<toolkit::Vector>(&value)) {
    json out = json::array();
    for (double x : *v) out.push_back(number(x));
    return out;
  }
  if (const auto* table = std::get_if<toolkit::Table>(&value)) {
    json out = json::array();
    for (const auto& row : *table) {
      json r = json::array();
      for (double x : row) r.push_back(number(x));
      out.push_back(std::move(r));
    }
    return out;
  }
  if (const auto* text = std::get_if<std::string>(&value)) return json{{"text", *text}};
  const auto& handle = std::get<toolkit::Handle>(value);
  return json{{"handle", handle.kind}, {"at", reinterpret_cast<std::uintptr_t>(handle.data.get())}};
}

json ports_json(const std::vector<toolkit::PortDef>& ports) {
  json out = json::array();
  for (const auto& p : ports) {
    json components = json::array();
    for (const auto& c : p.components) components.push_back({c.id, c.unit});
    out.push_back({p.id, p.type, p.unit, p.dimension ? json(*p.dimension) : json(), components, p.broadcast});
  }
  return out;
}

// A list of points as a readout (#24): how many, and the first few. A signal sample carries a
// number, text or a vector, not a table.
std::string points_text(const toolkit::Table& points) {
  const auto number = [](double v) { return toolkit::number_text(v, 4); };
  std::string out = toolkit::integer_text(points.size()) + (points.size() == 1 ? " point" : " points");
  constexpr std::size_t kShown = 4;
  for (std::size_t i = 0; i < points.size() && i < kShown; ++i) {
    out += i == 0 ? ": (" : ", (";
    for (std::size_t c = 0; c < points[i].size(); ++c) out += (c ? ", " : "") + number(points[i][c]);
    out += ")";
  }
  if (points.size() > kShown) out += ", …";
  return out;
}

// A matrix as a readout: its shape and its top-left corner, up to 8 × 8, row by row ("1, 2; 3, 4").
// A row cut short ends ", …", a corner with rows left out ends "; …". The Display shows as much of
// it as its card holds (a display, not a plot).
std::string matrix_text(const toolkit::Table& matrix) {
  const auto number = [](double v) { return toolkit::number_text(v, 4); };
  const std::size_t columns = matrix.empty() ? 0 : matrix.front().size();
  std::string out = toolkit::integer_text(matrix.size()) + " × " + toolkit::integer_text(columns) + " matrix";
  constexpr std::size_t kShown = 8;
  for (std::size_t r = 0; r < matrix.size() && r < kShown; ++r) {
    out += r == 0 ? ": " : "; ";
    const auto& row = matrix[r];
    for (std::size_t c = 0; c < row.size() && c < kShown; ++c) out += (c ? ", " : "") + number(row[c]);
    if (row.size() > kShown) out += ", …";
  }
  if (matrix.size() > kShown) out += "; …";
  return out;
}

void validate_vector_outputs(const Node& node, const toolkit::Values& values) {
  for (const auto& port : node.def.outputs) {
    const auto value = values.find(port.id);
    if (value == values.end()) continue;
    if (const auto mismatch = toolkit::vector_value_mismatch(port, value->second))
      throw GraphError(node.id, "output " + node.id + "." + port.id + " " + *mismatch);
  }
}

constexpr std::string_view kNotFinite = "simplicial.msg.not-finite";
constexpr std::string_view kNotANumber = "simplicial.msg.not-a-number";

// A value that is no finite number reached a state of the solver's, and the run stops there (Run::end). `node` is where
// it began (Run::origin_of); `said`, which of the page's messages says it and the line (Run::stopped_at).
struct Unbounded : GraphError {
  Unbounded(const std::string& began, const std::pair<std::string_view, std::string>& said)
      : GraphError(began, said.second), msg(said.first) {}
  std::string_view msg;
};

// Whether `test` holds of a number in `v` (a text or a handle has none).
template <class Test>
bool any_number(const toolkit::Value& v, Test test) {
  if (const auto* x = std::get_if<double>(&v)) return test(*x);
  if (const auto* x = std::get_if<toolkit::Vector>(&v)) return std::ranges::any_of(*x, test);
  if (const auto* x = std::get_if<toolkit::Table>(&v))
    return std::ranges::any_of(*x, [&](const auto& row) { return std::ranges::any_of(row, test); });
  return false;
}

// A solver that picks its own steps.
bool own_steps(std::string_view solver) { return solver == "rk45" || solver == "cvode" || solver == "ida"; }

// Where the first of `x` that is not a finite number is; x.size() when all are.
std::size_t first_unbounded(std::span<const double> x) {
  return static_cast<std::size_t>(std::ranges::find_if_not(x, [](double v) { return std::isfinite(v); }) - x.begin());
}

// An element-wise block fed a list whose length only the run knows, with a state: it steps itself, on a solver.
bool steps_itself_by_lane(const Node& n) {
  if (n.lanes != std::size_t{0}) return false;
  try {
    return n.entry->make(n.params, n.text)->states() > 0;
  } catch (const std::exception&) {
    return false;  // the block says it at its first step
  }
}

}  // namespace

Calling::Calling(toolkit::Context& ctx, std::string_view node, std::string& failed) : ctx_(ctx), failed_(failed) {
  ctx_.node = node;
}

// The run makes a Calling only in a call, never while an exception unwinds, so any exception in flight here is
// the call's: std::uncaught_exceptions() is asked once, not twice (it is slow under WebAssembly's exceptions, #258).
Calling::~Calling() {
  if (std::uncaught_exceptions() > 0 && failed_.empty()) failed_ = std::string(ctx_.node);
  ctx_.node = {};
}

Run::Run(std::string id, const Station& spec, RunSettings settings, Emit emit, KeysNow keys, std::stop_token stop,
         VariablesNow tune, SpeedNow speed, RunCache* cache, Records records)
    : id_(std::move(id)),
      spec_(spec),
      settings_(settings),
      emit_(std::move(emit)),
      records_(records ? std::move(records) : as_signal_messages(emit_)),
      keys_now_(std::move(keys)),
      tune_now_(std::move(tune)),
      speed_now_(std::move(speed)),
      stop_(std::move(stop)),
      cache_(cache) {
  ctx_.dt = settings_.dt;
  ctx_.stop = stop_;
  ctx_.keys_down = {&keys_, &keys_looked_at_};
  ctx_.variables = &live_variables_;
  log_ = [this](std::string_view node, std::string_view level, std::string_view text) {
    if (recording_ && node == recording_->node) recording_->logs.emplace_back(level, text);
    json msg = log_msg(std::string(level), std::string(text));
    if (!node.empty()) msg["node"] = node;
    emit_(msg);
  };
  ctx_.log_fn = &log_;
  set_variable_ = [this](std::string_view name, const toolkit::Value& value) {
    if (recording_) recording_->set_variable = true;
    return set_variable(name, value);
  };
  ctx_.set_variable_fn = &set_variable_;
  variable_read_ = [this](std::string_view name, const toolkit::Value* value) {
    if (recording_ && ctx_.node == recording_->node)
      recording_->variables.try_emplace(std::string(name), value ? std::optional(*value) : std::nullopt);
  };
  ctx_.variable_read_fn = &variable_read_;
  metric_ = [this](std::string_view node, std::string_view series, std::optional<double> x, double y,
                   std::string_view unit) { metric(node, series, x, y, unit); };
  ctx_.metric_fn = &metric_;
  monitor_state_ = [this](std::string_view node, toolkit::MonitorState state, double value, std::string_view port) {
    monitor_state(node, state, value, port);
  };
  ctx_.monitor_state_fn = &monitor_state_;
}

bool Run::start(const json& graph_given, const json& station_given, const json& variables,
                std::vector<SeriesInput> series) {
  pace_wall_ = std::chrono::steady_clock::now();
  pace_t_ = 0;
  paced_ = true;
  last_lag_warn_ = pace_wall_ - std::chrono::seconds(2);  // the first lag warns at once
  json started = {{"type", "run.started"}, {"run", id_}};
  if (settings_.mode == RunSettings::Mode::Clock) started["duration"] = settings_.duration;
  json graph_json, station_json;
  try {  // variables first (#36): blocks and objects get the values they stand for
    vars_ = toolkit::Variables(variables);
    graph_json = toolkit::resolve_graph(graph_given, *spec_.catalog, vars_);
    station_json = toolkit::resolve_station(station_given, *spec_.catalog, vars_);
    graph_given_ = graph_given;
    station_given_ = station_given;
    variables_given_ = variables;
    live_variables_ = variable_values(vars_);
    if (json formulas = board_formulas(graph_given, graph_json, *spec_.catalog); !formulas.empty())
      started["formulas"] = std::move(formulas);
  } catch (const toolkit::VariableError& err) {
    emit_(started);
    fail(names_node(graph_given, station_given, err.where) ? err.where : "",
         std::string("invalid variables: ") + err.what());
    finish("failed");
    return false;
  } catch (const std::exception&
               err) {  // a graph or a Station of another shape (a node's id a number, #297): never out of the run
    emit_(started);
    fail("", std::string("invalid flow: ") + err.what());
    finish("failed");
    return false;
  }
  emit_(started);
  try {
    objects_ = make_station(station_json, *spec_.catalog);
    // A program has the board's pins behind it and a run here the station: the other way round can't be had (yet).
    if ((settings_.behind == "real") != real_pins_ && has_station_pins(graph_json, *spec_.catalog, objects_)) {
      fail("", real_pins_ ? "a program that runs by itself has the real pins behind it: choose Real pins"
                          : "this computer has no real pins: run the flow on a board, or choose Model");
      finish("failed");
      return false;
    }
    if (spec_.state) state_ = spec_.state();
    ctx_.state = state_.get();
    g_ = prepare_graph(graph_json, *spec_.catalog, objects_);
    if (board_) {
      if (spec_.executor) {
        fail("", "this station runs its graphs its own way, which can't be taken a step at a time");
        finish("failed");
        return false;
      }
      for (auto& [_, node] : g_.nodes)
        if (auto* step = dynamic_cast<BoardStep*>(node.block.get())) step->exchange = board_;
    }
    std::set<std::string, std::less<>> given;
    for (SeriesInput& input : series) {
      try {
        set_series_data(input.node, input.columns, std::move(input.samples));
      } catch (const std::exception& err) {
        throw GraphError(input.node, std::string("series data: ") + err.what());
      }
      given.insert(input.node);
    }
    if (read_) read_series(given);
    plan();
    {  // what each random block draws from (simplicial#465): a results file keeps it, a run again with it is the same
      json seeds = json::array();
      for (const auto& [id, n] : g_.nodes)  // in id order
        if (const auto seed = n.block && !n.commented ? n.block->seed() : std::nullopt)
          seeds.push_back({{"node", id}, {"seed", *seed}});
      if (!seeds.empty()) emit_({{"type", "run.seeds"}, {"run", id_}, {"seeds", std::move(seeds)}});
    }
    for (auto& [gid, story] : g_.stories) {
      // A story's pass: its blocks, once. Its monitors' latest samples wait for the next frame,
      // except Scopes, which are instruments and sample every pass.
      story.step->until_now = [this, node = &g_.nodes.at(gid)] { return toolkit::get_or(inputs_of(*node), "until"); };
      story.step->pass = [this, order = nodes_of(story.order)] { keep_story(pass_over(order)); };
      if (!story.release.empty()) {
        // Released outputs read as unwired once the path leaves: a story that drives
        // something stops driving it, while its results hold for what comes after.
        story.step->on_leave = [this, release = &story.release] {
          for (const auto& [node, port] : *release)
            if (auto it = outputs_.find(node); it != outputs_.end() && it->second.erase(port) > 0)
              ++outputs_shape_;  // a port gone: the wires that read it look again (#258)
        };
      }
      if (story.reset) {
        // Fresh blocks each time a path arrives: a story run twice (in a loop) starts over.
        story.step->on_enter = [this, order = &story.order] {
          for (const auto& id : *order) {
            auto& node = g_.nodes.at(id);
            const auto call = calling(id);
            if (node.block) node.block = make_block(node);
            node.last_hit = node.last_hit_index = std::nullopt;  // the fresh block took no sample yet
            if (node.block && std::ranges::any_of(continuous_, [&](const Continuous& c) { return c.block == &node; })) {
              node.block->integrated();  // its fresh state is the run's from here (#126)
              if (solver_) solver_->restart();
            }
            if (node.monitor) node.monitor = node.entry->make(node.params, node.text);
            outputs_[id].clear();
            ++outputs_shape_;
          }
        };
      }
    }
  } catch (const GraphError& err) {
    std::string_view why = err.what();  // some already start with the node's name, which fail() writes first
    if (const std::string named = err.node + ": "; why.starts_with(named)) why.remove_prefix(named.size());
    fail(err.node, "invalid graph: " + std::string(why));
    finish("failed");
    return false;
  } catch (const std::exception& err) {  // malformed JSON
    emit_(log_msg("error", std::string("invalid graph: ") + err.what()));
    finish("failed");
    return false;
  }
  {
    const json first = scene_message(objects_, state_.get(), spec_.view);
    for (const auto& e : first["entities"]) shown_[e.value("id", "")] = e;
    emit_(first);
  }
  live();
  const auto is_model = [](const StationItem& item) {
    return dynamic_cast<const toolkit::Model*>(item.instance.get()) != nullptr;
  };
  // The solver advances Models, blocks with a state (an Integrator) and a toolkit's blocks whose `solver` is auto
  // (a Lag): a station whose objects step themselves (x += v·dt) and no such block can't follow a solver or tolerance
  // picked in Run settings. Say so rather than change nothing silently.
  const bool auto_block = std::ranges::any_of(g_.nodes, [&](const auto& entry) {
    const Node& n = entry.second;
    const auto text = n.text.find("solver");
    return !n.commented &&
           ((n.block && (n.block->states() > 0 || steps_itself_by_lane(n))) ||
            (std::ranges::any_of(n.def.params, [](const toolkit::ParamDef& p) { return p.id == "solver"; }) &&
             (text == n.text.end() || text->second.empty() || text->second == "auto")));
  });
  // A step of the board takes what it reads and gives what it writes once: no loop through it can be solved.
  for (const auto& [first, loop] : g_.loops)
    if (std::ranges::find(loop.blocks, kBoardType) != loop.blocks.end()) {
      fail("",
           "the model passes what the flow writes on a pin straight to what it reads on one, with no step between: "
           "put a state there (a Transfer function, an Integrator or a Delay)");
      finish("failed");
      return false;
    }
  try {
    sample_times();
  } catch (const GraphError& err) {
    fail(err.node, err.what());
    finish("failed");
    return false;
  }
  // The last step's end stands for the next one's start only when nothing but the pass runs between them (#258):
  // no domain state, no station object that steps itself, no story and no Step flow.
  crossings_reusable_ =
      !state_ && !g_.has_steps && g_.stories.empty() && std::ranges::all_of(objects_, [&](const auto& item) {
        return std::ranges::any_of(continuous_, [&](const Continuous& c) { return c.model == item.instance.get(); });
      });
  // A continuous block (a Sine) is evaluated at the solver's steps, so it follows the solver too.
  // (With no continuous state, the hits of a discrete block hold every step to the clock: nothing follows it then.)
  const bool follows = std::ranges::any_of(objects_, is_model) || auto_block ||
                       (continuous_blocks_ && !g_.has_steps && (!continuous_.empty() || !hits_));
  if (settings_.mode == RunSettings::Mode::Clock &&
      (settings_.solver != spec_.run.solver || !(settings_.solver_options == spec_.run.solver_options)) && !follows)
    log("warn",
        "the solver settings change nothing here: no station object is a Model and no block follows the run's "
        "solver (they step themselves every clock step, so only the clock step changes them)");
  // the major steps are the solver's only when it is adaptive and no discrete block holds them to the clock
  const bool adaptive = settings_.solver == "rk45" || settings_.solver == "cvode" || settings_.solver == "ida";
  integrated_ = settings_.mode != RunSettings::Mode::Clock || !follows ? "none"
                : continuous_blocks_ && !hits_ && adaptive             ? "solver"
                                                                       : "clock";
  return true;
}

std::string Run::go(const json& graph, const json& station, const json& variables, std::vector<SeriesInput> series) {
  if (!start(graph, station, variables, std::move(series))) return "failed";
  try {
    auto executor = spec_.executor ? spec_.executor(g_, settings_) : nullptr;
    if (!executor) executor = default_executor(g_, settings_);
    return finish(executor->execute(*this));
  } catch (const BoardOver&) {
    return finish(cancelled() ? "cancelled" : "failed");
  } catch (const std::exception& err) {
    return end(err);
  }
}

void Run::read_series(const std::set<std::string, std::less<>>& given) {
  for (const auto& [id, node] : g_.nodes) {
    const auto* source =
        node.block && !node.commented ? dynamic_cast<const toolkit::SeriesSource*>(node.block.get()) : nullptr;
    if (!source || source->data_file().empty() || source->data_signal().empty() || given.contains(id)) continue;
    try {
      SeriesInput input = read_(id, source->data_file(), source->data_signal());
      if (input.columns != source->data_columns())
        throw std::runtime_error("has " + toolkit::integer_text(input.columns) + " values in each sample, not the " +
                                 toolkit::integer_text(source->data_columns()) + " its columns name");
      set_series_data(id, input.columns, std::move(input.samples));
    } catch (const SeriesFileError& err) {
      throw GraphError(id,
                       "the file " + std::filesystem::path(source->data_file()).filename().string() + " " + err.what());
    } catch (const std::exception& err) {
      throw GraphError(id, "signal '" + source->data_signal() + "' of " +
                               std::filesystem::path(source->data_file()).filename().string() + ": " + err.what());
    }
  }
}

void Run::set_series_data(std::string_view id, uint32_t columns, toolkit::SeriesData data) {
  const auto it = g_.nodes.find(id);
  if (it == g_.nodes.end()) throw std::out_of_range("no block " + std::string(id));
  const Node& node = it->second;
  auto* source = node.block ? dynamic_cast<toolkit::SeriesSource*>(node.block.get()) : nullptr;
  if (!source || node.commented) throw std::invalid_argument(std::string(id) + " is not an active series source");
  const std::size_t width = source->data_columns();
  if (columns != width)
    throw std::invalid_argument(std::string(id) + ": expected " + toolkit::integer_text(width) + " columns, got " +
                                toolkit::integer_text(columns));
  source->set_data(std::move(data));
}

std::string Run::end(const std::string& status) { return finish(status); }

std::string Run::end(const std::exception& error) {
  // the block at fault: a Calling's, else the one a hot path's call left named when it threw (#258)
  const std::string at = failed_.empty() ? std::string(ctx_.node) : failed_;
  ctx_.node = {};
  if (dynamic_cast<const std::bad_alloc*>(&error))  // the run as a whole keeps too much: no block is at fault
    fail("", std::string(kOutOfMemory));
  else if (const auto* lost = dynamic_cast<const Unbounded*>(&error)) fail(lost->node, lost->what(), lost->msg);
  else if (const auto* gave_up = dynamic_cast<const toolkit::solve::NotFinite*>(&error); gave_up && !at.empty()) {
    Origin from = origin_of(at, {});  // a block or object stepping itself
    if (from.node == at) from.nan = gave_up->nan;
    const Unbounded stop(from.node, stopped_at(from, ctx_.t + ctx_.dt));
    fail(stop.node, stop.what(), stop.msg);
  } else if (const auto* err = dynamic_cast<const GraphError*>(&error))  // a path looped, a Step flow without a hat…
    fail(err->node.empty() ? at : err->node, err->what());
  else  // a block found its inputs unusable, or failed: the run fails, never the station
    fail(at, error.what());
  return finish("failed");
}

// An error, tagged with the block (or station object) at fault, which the UI marks.
void Run::fail(const std::string& node, const std::string& text, std::string_view msg) {
  json line = log_msg("error", node.empty() ? text : node + ": " + text);
  if (!msg.empty()) line["msg"] = msg;  // of the page's catalogue (web/src/messages.ts): its toast says it
  if (!node.empty()) {
    line["node"] = node;
    node_state(node, "failed");
  }
  emit_(line);
}

std::string Run::finish(const std::string& as) {
  std::string status = as;
  if (measuring_) {
    if (const auto news = measuring_->news()) emit_(*news);
    if (const auto last = measuring_->end("The run ended before the plant was measured")) emit_(*last);
    measuring_.reset();
  }
  end_recordings();  // and the samples a To series with a limit kept, done or not
  if (status == "done" && cache_ && evaluated_) {  // what the graph no longer has needn't be kept
    std::set<std::string, std::less<>> ids;
    for (const auto& [id, node] : g_.nodes) ids.insert(id);
    cache_->keep_only(ids);
  }
  if (status == "done") {
    if (state_)
      if (auto summary = state_->summary()) emit_(log_msg("info", *summary));
    // A NumericModel the run integrated was never stepped: it is read where its state is, under its inputs there
    for (const auto& c : continuous_)
      if (c.numeric) c.numeric->read_at(states_t_, model_inputs(c));
    for (const auto& item : objects_) {
      try {
        if (auto values = format_values(item.instance->read()); !values.empty())
          emit_(log_msg("info", item.id + ": " + values));
      } catch (const std::exception& err) {  // a read() that gives what its definition doesn't have, in no flow
        fail(item.id, err.what());
        status = "failed";
      }
    }
    if (settings_.duration > 0) emit_({{"type", "run.progress"}, {"run", id_}, {"fraction", 1.0}});
  }
  json done = {{"type", "run.finished"}, {"run", id_}, {"status", status}, {"keys", keys_looked_at_}};
  if (!integrated_.empty()) done["integrated"] = integrated_;
  emit_(done);
  return status;
}

bool Run::cancelled() {
  if (!stop_.stop_requested()) return false;
  emit_(log_msg("warn", "run cancelled"));
  return true;
}

void Run::log(std::string_view level, std::string_view text) { emit_(log_msg(std::string(level), std::string(text))); }

void Run::node_state(std::string_view node, std::string_view state) {
  emit_({{"type", "node.state"}, {"node", node}, {"state", state}});
}

void Run::warn_once(std::string_view node, const std::string& key, const std::string& text) {
  if (told_.insert(std::string(node) + "\n" + key).second) log_(node, "warn", text);
}

void Run::send_event(json message) {
  if (recording_ && message.value("node", std::string{}) == recording_->node) recording_->events.push_back(message);
  emit_(message);
}

// A sample's x: the run clock to the nanosecond, as signals have it: k·dt's rounding noise
// (0.30000000000000004) goes, an adaptive solver's own step times stay.
static double sample_time(double t) { return std::round(t * 1e9) / 1e9; }

void Run::metric(std::string_view node, std::string_view series, std::optional<double> x, double y,
                 std::string_view unit) {
  if (node.empty()) return;
  if (series.empty()) return warn_once(node, "metric:name", "metric: a series needs a name");
  auto& next = metric_next_[std::string(node) + "\n" + std::string(series)];
  const double at = x.value_or(next);
  if (!x) ++next;  // the index moves on even past a point dropped, so the next keeps its place
  if (!std::isfinite(at) || !std::isfinite(y)) return;
  json msg = {{"type", "metric"}, {"node", node}, {"series", series}, {"x", at}, {"y", y}};
  if (!unit.empty()) msg["unit"] = unit;
  send_event(std::move(msg));
}

void Run::monitor_state(std::string_view node, toolkit::MonitorState state, double value, std::string_view port) {
  if (node.empty()) return;
  const std::string name(toolkit::monitor_state_name(state));
  const std::string key = std::string(node) + "\n" + std::string(port);
  const auto said = monitor_said_.find(key);
  // Every monitor starts at ok: only a change is news.
  if (said == monitor_said_.end() ? state == toolkit::MonitorState::Ok : said->second == name) return;
  monitor_said_.insert_or_assign(key, name);
  json msg = {{"type", "monitor.state"}, {"node", node}, {"state", name}, {"t", sample_time(ctx_.t)}};
  if (std::isfinite(value)) msg["v"] = value;
  if (!port.empty()) msg["port"] = port;
  send_event(std::move(msg));
}

void Run::at_time(double t) {
  ctx_.t = t;
  ++step_;
  if (keys_now_) keys_ = keys_now_();
  if (tune_now_)
    if (const auto given = tune_now_()) given->is_object() ? measure_asked(*given) : tune(*given);
  if (!measuring_) return;
  // a run that is for a measuring alone has no end of its own: that comes where the run would have ended
  if (only_measures_ && settings_.duration > 0 && t >= settings_.duration - toolkit::same_time(settings_.duration))
    settings_.duration = 0;
  if (measuring_->move()) {
    ++params_epoch_;
    if (solver_) solver_->restart();
  }
}

void Run::measure_asked(const json& ask) {
  if (measuring_)
    if (const auto last = measuring_->end("Stopped")) emit_(*last);
  measuring_.reset();
  const json& what = ask.at("measure");
  // a run that was started to measure ends with its measuring: done, stopped or refused
  only_measures_ = only_measures_ || (what.is_object() && what.value("alone", false));
  if (what.is_object() && !what.value("stop", false)) {
    try {
      measuring_ = std::make_shared<Measuring>(g_, what, only_measures_ ? settings_.duration : ctx_.t);
      return;
    } catch (const std::exception& err) {
      json no = {{"type", "tune.measured"},
                 {"id", what.value("id", "")},
                 {"pid", what.value("pid", "")},
                 {"error", err.what()}};
      if (const auto* at = dynamic_cast<const toolkit::LoopError*>(&err)) no["block"] = at->block;
      emit_(no);
    }
  }
  if (only_measures_) settings_.duration = 0;  // nothing is left for the run to do (measured())
}

void Run::measure() {
  if (!measuring_) return;
  measuring_->sample(ctx_.t, [this](const PortRef& from) {
    const auto& out = outputs_of(g_.nodes.at(from.first));
    const auto value = out.find(from.second);
    const double* number = value == out.end() ? nullptr : std::get_if<double>(&value->second);
    return number ? *number : std::numeric_limits<double>::quiet_NaN();
  });
}

bool Run::measured() const { return only_measures_ && settings_.duration <= 0 && (!measuring_ || measuring_->over()); }

void Run::live() {
  if (settings_.speed > 0 || !settings_.real_time) return;
  std::string why;
  for (const auto& [id, node] : g_.nodes)
    if (node.def.interactive && !node.commented && why.find(node.def.label) == std::string::npos)
      why += (why.empty() ? "" : ", ") + node.def.label;
  if (!why.empty()) why = "the flow has interactive blocks (" + why + ")";
  std::string tunable;  // tuned from the Variables card as it runs (#75)
  if (variables_given_.is_array())
    for (const auto& v : variables_given_)
      if (v.value("tunable", false) && !v.contains("expr"))
        tunable += (tunable.empty() ? "" : ", ") + v.value("name", std::string{});
  if (!tunable.empty()) why += (why.empty() ? "" : "; ") + ("the flow has tunable variables (" + tunable + ")");
  // until cancelled, as fast as it can would stream without end, with nothing to replay until then
  if (why.empty() && settings_.duration <= 0) why = "it runs until cancelled";
  if (why.empty()) return;
  settings_.speed = 1;
  emit_({{"type", "run.speed"}, {"run", id_}, {"speed", 1.0}});
  log("info", "running live, in real time: " + why);
}

void Run::sample_times() {
  if (settings_.mode != RunSettings::Mode::Clock) return;
  // A Step flow keeps the clock (its steps tick at it); its blocks, its stories' too, are integrated by the
  // run's solver (a story's only while a path is at it, #126). Its Models step themselves.
  const bool steps = g_.has_steps;
  using Ids = std::set<std::string, std::less<>>;
  const auto add = [](std::string& list, const std::string& what) {
    if (list.find(what) == std::string::npos) list += (list.empty() ? "" : ", ") + what;
  };
  const auto feeds = [&](const Ids& from, const std::string& id) {
    return std::ranges::any_of(g_.wires,
                               [&](const auto& w) { return w.first.first == id && from.contains(w.second.first); });
  };
  Ids continuous;  // nodes whose outputs change between sample hits
  Ids constant;  // nodes whose outputs never change during the run
  std::vector<std::string> discrete;  // what runs on the hits, in words
  Ids states;  // the continuous states' nodes: integrated Models' linked blocks, blocks with states
  json kinds = json::object();  // run.sample_times: each node's resolved sample time
  const auto kind = [&](const std::string& id, std::string_view what) {
    kinds[id] = what == "discrete" ? json{{"kind", "discrete"}, {"period", settings_.dt}} : json{{"kind", what}};
  };
  const auto at_rate = [&](const std::string& id, const Rate& r) {
    kinds[id] = {{"kind", "discrete"}, {"period", r.period}};
    if (r.offset > 0) kinds[id]["offset"] = r.offset;
  };
  std::map<Rate, std::string> rated;  // in words: what runs at each rate of its own
  // A block's own sample time (#126): its number param `sample_time` (s) > 0, with `sample_offset`.
  const auto own_rate = [](const Node& n) -> std::optional<Rate> {
    const auto number = [&](std::string_view p) {
      const bool has = std::ranges::any_of(n.def.params,
                                           [&](const toolkit::ParamDef& d) { return d.id == p && d.type == "number"; });
      return has ? toolkit::get_or(n.params, std::string(p), 0.0) : 0.0;
    };
    // where a block has the choice (Transfer function, Zero-pole-gain), sample_time is z's alone
    const auto domain = n.text.find("domain");
    const double ts = domain != n.text.end() && domain->second == "s" ? 0.0 : number("sample_time");
    if (!(ts > 0) || !std::isfinite(ts)) return std::nullopt;
    const double offset = number("sample_offset");  // its first hit, also when that is after a whole period
    if (!(offset >= 0) || !std::isfinite(offset)) throw GraphError(n.id, "sample_offset: expected 0 or more");
    return Rate{.period = ts, .offset = offset};
  };
  for (auto& item : objects_) {
    auto* model = dynamic_cast<toolkit::Model*>(item.instance.get());
    const auto linked = g_.nodes.find(item.id);
    const bool passive = linked != g_.nodes.end() && linked->second.commented && linked->second.comment_mode == "out";
    if (model && model->follows_run() && !steps) {
      const Node* from = linked != g_.nodes.end() && linked->second.object && !passive ? &linked->second : nullptr;
      continuous_.push_back({.model = model,
                             .numeric = dynamic_cast<toolkit::NumericModel*>(model),
                             .linked = from,
                             .size = model->x().size()});
      continuous.insert(item.id);
      states.insert(item.id);
      kind(item.id, "continuous");
    } else {
      discrete.push_back(item.id);  // it steps itself (a discrete Model, or any in a Step flow) at the hits
      kind(item.id, "discrete");
    }
  }
  if (state_) discrete.push_back("the station's domain");
  if (steps) discrete.push_back("the Step flow");
  // Pure: a function of its inputs (and of t, for a block declared continuous: a Sine, Now).
  const auto pure = [](const Node& n) {
    return n.block && n.block->states() == 0 &&
           (((n.commented || n.block->stateless()) && n.def.cacheable != false) || n.def.sample_time == "continuous");
  };
  for (auto& [id, n] : g_.nodes)
    if (n.block && !n.commented && n.block->states() > 0) states.insert(id);
  // What a continuous state reaches, through blocks: a loop there must be solved at every minor step.
  Ids reached = states;
  for (bool more = true; more;) {
    more = false;
    for (const auto& [to, from] : g_.wires)
      if (reached.contains(from.first) && !reached.contains(to.first) && g_.nodes.at(to.first).block)
        more = reached.insert(to.first).second;
  }
  // An algebraic loop runs at the hits, solved as before (inherited: discrete), unless it is made only
  // of pure blocks and a continuous state reaches it: there it has no solution at the minor steps.
  Ids looped;
  for (const auto& [first, loop] : g_.loops) {
    const bool all_pure = std::ranges::all_of(loop.blocks, [&](const std::string& b) { return pure(g_.nodes.at(b)); });
    if (all_pure && std::ranges::any_of(loop.blocks, [&](const std::string& b) { return reached.contains(b); })) {
      std::string through;
      for (const auto& b : loop.blocks) through += (through.empty() ? "" : ", ") + b;
      throw GraphError(first, "an algebraic loop through continuous blocks (" + through +
                                  "): the solver evaluates them at its minor steps, where the loop has no solution; "
                                  "put a block with state in it (a Delay, an Integrator) or close it through a Model");
    }
    looped.insert(loop.blocks.begin(), loop.blocks.end());
  }
  std::string fast, slow, fixed;  // in words: what runs at the solver's steps, at the hits, never changes
  std::map<std::string, Rate, std::less<>> inherited;  // the rate a discrete node runs at: its own, or its inputs'
  for (const auto& id : g_.order)
    if (const auto r = g_.nodes.at(id).block && !steps ? own_rate(g_.nodes.at(id)) : std::nullopt) inherited[id] = *r;
  std::vector<std::string> evaluated;  // the continuous nodes, in order
  std::vector<std::string> all = g_.order;  // and a Step flow's stories' blocks, each story's in its order
  for (const auto& [gid, story] : g_.stories) all.insert(all.end(), story.order.begin(), story.order.end());
  for (const auto& id : all) {
    Node& n = g_.nodes.at(id);
    if (n.commented && n.comment_mode == "out") continue;
    if (n.object) {
      if (continuous.contains(id)) {
        evaluated.push_back(id);
        add(fast, id);
      } else {
        n.steps_itself = !n.commented;
      }
      continue;
    }
    if (n.records) {  // To series with a sample time of its own: the run steps onto its hits
      if (const auto own = steps || n.commented ? std::nullopt : own_rate(n)) {
        n.rate_period = own->period;
        n.rate_offset = own->offset;
        if (std::ranges::find(rates_, *own) == rates_.end()) rates_.push_back(*own);
        add(rated[*own], n.def.label);
        at_rate(id, *own);
      }
      continue;
    }
    if (n.def.instrument == "speaker") {  // its input is the sound of one clock step: taken once at each
      n.on_clock = true;
      discrete.push_back(n.def.label);
      add(slow, n.def.label);
      continue;
    }
    if (!n.block) continue;  // a monitor: it samples the major steps
    const bool wired = std::ranges::any_of(g_.wires, [&](const auto& w) { return w.first.first == id; });
    // Declared continuous, it reads the run clock: a Sine with its t unwired, Now, f(t) with t unwired. With t
    // wired, or an f(t) of other inputs only, it is a function of its inputs and inherits, as Simulink's Fcn.
    const bool has_t = std::ranges::any_of(n.def.inputs, [](const toolkit::PortDef& p) { return p.id == "t"; });
    const bool clock =
        n.def.sample_time == "continuous" && (has_t ? !g_.wires.contains({id, "t"}) : n.def.inputs_from.empty());
    if (n.block->states() > 0 && !n.commented) {
      const auto in_story = g_.story_of.find(id);
      continuous_.push_back({.block = &n,
                             .story = in_story == g_.story_of.end() ? nullptr : g_.stories.at(in_story->second).step,
                             .size = n.block->states()});
      n.block->integrated();  // its step() now gives outputs only
    } else if (const auto own = steps || n.commented ? std::nullopt : own_rate(n)) {  // discrete, at its own hits
      n.rate_period = own->period;
      n.rate_offset = own->offset;
      if (std::ranges::find(rates_, *own) == rates_.end()) rates_.push_back(*own);
      add(rated[*own], n.def.label);
      at_rate(id, *own);
      continue;
    } else if (!pure(n) ||
               (n.block->states() > 0 &&
                !n.commented)) {  // state of its own, a clock, keys or randomness (cacheable false): a discrete block
      n.on_clock = true;  // it runs at the clock's hits only
      discrete.push_back(n.def.label);
      add(slow, n.def.label);
      kind(id, "discrete");
      continue;
    } else if (looped.contains(id) ||
               (wired && !clock && !feeds(continuous, id) && !std::ranges::all_of(g_.wires, [&](const auto& w) {
                  return w.first.first != id || constant.contains(w.second.first);
                }))) {
      // inherited from discrete inputs (a loop solved at the hits): their one rate, else the clock's
      std::optional<Rate> one;
      bool same = !looped.contains(id);
      for (const auto& [to, from] : g_.wires) {
        if (to.first != id || constant.contains(from.first)) continue;
        const auto r = inherited.find(from.first);
        if (r == inherited.end() || (one && !(*one == r->second))) same = false;
        else one = r->second;
      }
      if (same && one) {
        inherited[id] = *one;
        add(rated[*one], n.def.label);
        at_rate(id, *one);
      } else {
        add(slow, n.def.label);
        kind(id, "discrete");
      }
      continue;
    } else if (n.def.sample_time == "constant" || (!clock && !feeds(continuous, id))) {
      constant.insert(id);  // a Constant, or inherited from constants only (or from nothing)
      n.constant = true;
      add(fixed, n.def.label);
      kind(id, "constant");
      continue;
    }
    continuous.insert(id);
    evaluated.push_back(id);
    add(fast, n.def.label);
    kind(id, "continuous");
  }
  for (auto& rec : recordings_) {  // a discrete signal holds between its samples
    if (rec.what.interpolation != "auto") continue;
    const auto wire = g_.wires.find({rec.node->id, "u"});
    const bool stepped = rec.node->rate_period > 0 || (wire != g_.wires.end() && kinds.contains(wire->second.first) &&
                                                       kinds[wire->second.first].value("kind", "") == "discrete");
    rec.what.interpolation = stepped ? "hold" : "linear";
  }
  emit_({{"type", "run.sample_times"}, {"run", id_}, {"nodes", kinds}});
  for (const auto& id : evaluated) {
    continuous_nodes_.push_back(&g_.nodes.at(id));
    if (const auto s = g_.story_of.find(id); s != g_.story_of.end())
      story_of_node_[&g_.nodes.at(id)] = g_.stories.at(s->second).step;
    // A series source gets its breakpoints after graph preparation, when the host gives it data.
    if (const Node& n = g_.nodes.at(id);
        n.block && (dynamic_cast<toolkit::SeriesSource*>(n.block.get()) || std::isfinite(n.block->next_breakpoint(0))))
      breakpoint_nodes_.push_back(&g_.nodes.at(id));
  }
  // What a Scope or Graph logs between major steps: the continuous blocks and the monitors (discrete outputs hold).
  if (!steps && (settings_.refine > 1 || settings_.output_step > 0)) {
    const std::set<std::string, std::less<>> fast_ids(evaluated.begin(), evaluated.end());
    for (const auto& id : g_.order) {
      const Node& n = g_.nodes.at(id);
      if (fast_ids.contains(id) || (!n.block && !n.object && !n.step && !(n.commented && n.comment_mode == "out")))
        logged_.push_back(&g_.nodes.at(id));
    }
  }
  lane_states_.clear();
  for (const auto& id : all)
    if (const Node& n = g_.nodes.at(id); !n.commented && n.block && steps_itself_by_lane(n)) lane_states_.push_back(&n);
  if (settings_.solver == "discrete") {  // a Model may be a difference equation; a block with states integrates
    for (const auto& id : all) {
      const Node& n = g_.nodes.at(id);
      if (n.commented || !n.block || (n.block->states() == 0 && !steps_itself_by_lane(n))) continue;
      const std::string& type = n.def.type;
      const auto has = [&](std::string_view param) {
        return std::ranges::any_of(n.def.params, [&](const toolkit::ParamDef& p) { return p.id == param; });
      };
      std::string way;  // out of it, where the block has one of its own besides the run's solver
      if (type == "transfer_fn" || type == "zpk" || type == "derivative")
        way = ", or z in Transfer function or Zero-pole-gain";
      else if (has("sample_time") && !has("domain")) way = ", or give it a sample_time";
      throw GraphError(id, "the run's solver \"discrete\" doesn't integrate it: choose " +
                               toolkit::solve::integrating_text() + " in the run settings" + way);
    }
  }
  continuous_blocks_ = !continuous.empty();
  hits_ = !discrete.empty();
  char clock[48];
  std::snprintf(clock, sizeof clock, "%s s", toolkit::number_text(settings_.dt).c_str());
  std::ranges::sort(rates_, [](const Rate& a, const Rate& b) {
    return a.period < b.period || (a.period == b.period && a.offset < b.offset);
  });
  std::string at_rates;  // "; discrete, every 0.05 s: PD; discrete, every 0.2 s (offset 0.1 s): Delay"
  for (const auto& r : rates_) {
    char every[96];
    // nan-ok: a rate's period and its offset are finite (own_rate, above)
    std::snprintf(every, sizeof every, r.offset > 0 ? "%g s (offset %g s)" : "%g s", r.period, r.offset);
    at_rates += "; discrete, every " + std::string(every) + ": " + rated[r];
  }
  if (!continuous_blocks_) {  // nothing continuous: every block runs at its hits, as it always has
    if (!rates_.empty())
      log("info", "sample times: discrete" +
                      (slow.empty() ? std::string() : ", every " + std::string(clock) + ": " + slow) + at_rates +
                      (fixed.empty() ? std::string() : "; constant: " + fixed) + " (the run steps from hit to hit)");
    return;
  }
  if (steps)  // its steps tick at the clock, and so do its discrete blocks
    log("info", "sample times, at the Step flow's clock (every " + std::string(clock) + "): continuous: " + fast +
                    (slow.empty() ? std::string() : "; discrete: " + slow) +
                    (fixed.empty() ? std::string() : "; constant: " + fixed));
  // The minor steps evaluate only what a continuous state's derivatives read; the rest of the
  // continuous blocks (a chain to a Scope) take their values at the major steps, exact there.
  Ids needed;  // seeded with what the states' own inputs come from
  for (const auto& [to, from] : g_.wires)
    if (states.contains(to.first) && continuous.contains(from.first)) needed.insert(from.first);
  for (bool more = true; more;) {
    more = false;
    for (const auto& [to, from] : g_.wires)
      if (needed.contains(to.first) && continuous.contains(from.first) && !needed.contains(from.first))
        more = needed.insert(from.first).second;
  }
  for (const auto& id : evaluated)
    if (needed.contains(id))
      minor_.push_back(&g_.nodes.at(id));  // a Model's outputs are read at the minor step's state
    else crossings_rest_.push_back(&g_.nodes.at(id));
  // Held discrete outputs the minor steps read: when one changes at a hit, the solver starts afresh.
  for (const auto& [to, from] : g_.wires) {
    if (!(needed.contains(to.first) || states.contains(to.first)) || continuous.contains(from.first)) continue;
    Node& source = g_.nodes.at(from.first);
    const auto& outs = source.def.outputs;
    const auto port = std::ranges::find(outs, from.second, &toolkit::PortDef::id);
    if (source.out_slot && port != outs.end()) {  // read in the run's slots (#258, E1b)
      held_.push_back(
          {.from = from, .source = &source, .slot = source.out_slot + static_cast<std::uint32_t>(port - outs.begin())});
      continue;
    }
    if (source.out_slot) source.mirror = true;  // read as a Value
    held_.push_back({.from = from});
  }
  if (!continuous_.empty()) solver_ = toolkit::solve::make(settings_.solver, settings_.solver_options);
  if (steps) return;
  log("info", "sample times: continuous, at " + settings_.solver + "'s steps: " + fast +
                  (hits_ ? "; discrete, every " + std::string(clock) + " (" + settings_.solver +
                               "'s steps stop at each)" + (slow.empty() ? std::string() : ": " + slow)
                         : std::string()) +
                  at_rates + (fixed.empty() ? std::string() : "; constant: " + fixed));
}

void Run::put_states(std::span<const double> x) {
  std::size_t at = 0;
  for (auto& c : continuous_) {
    const auto part = x.subspan(at, c.size);  // handed over as it is, no copy between (#258, E1b)
    if (c.model) c.model->set_x_from(part);
    else if (auto* numeric = numeric_of(*c.block)) numeric->set_state_from(part);
    else {
      c.scratch.assign(part.begin(), part.end());
      c.block->block->set_state(c.scratch);
    }
    at += c.size;
  }
}

toolkit::solve::State Run::derivatives(double t, const toolkit::solve::State& x) {
  toolkit::solve::State dx(x.size(), 0.0);
  derivatives_into(t, x, dx);
  return dx;
}

void Run::derivatives_into(double t, std::span<const double> x, std::span<double> dx) {
  const Minor inside(ctx_);
  ctx_.t = t;
  put_states(x);
  for (Node* node : minor_) {
    if (asleep(node)) continue;  // in a story no path is at: it holds
    ctx_.node = node->id;  // the call (#258: no guard per call; a call that throws leaves it set for end())
    give_outputs(*node);
  }
  ctx_.node = {};
  std::size_t at = 0;
  for (const auto& c : continuous_) {
    const auto part = dx.subspan(at, c.size);
    at += c.size;
    if (c.story && !c.story->active()) {  // a story no path is at: its states hold
      std::ranges::fill(part, 0.0);
      continue;
    }
    const std::string_view id =
        c.model ? (c.linked ? std::string_view(c.linked->id) : std::string_view()) : c.block->id;
    ctx_.node = id;
    if (c.numeric) {  // u and dx as arrays (#258)
      std::ranges::fill(part, 0.0);
      c.numeric->derivatives_into(t, c.model->x(), model_inputs(c), part);
      continue;
    }
    if (!c.model)
      if (auto* numeric = numeric_of(*c.block)) {  // into dx, no vector made (#258)
        const auto in = numbers_in(*c.block);
        std::ranges::fill(part, 0.0);
        numeric->derivatives_into(ctx_, in.x, part);
        continue;
      }
    const auto values = c.model
                            ? c.model->derivatives(t, c.model->x(), c.linked ? inputs_of(*c.linked) : toolkit::Values{})
                            : c.block->block->derivatives(ctx_, inputs_of(*c.block));
    if (values.size() != c.size)
      throw std::runtime_error((id.empty() ? std::string("a Model") : std::string(id)) + " gave " +
                               toolkit::integer_text(values.size()) + " derivatives for " +
                               toolkit::integer_text(c.size) + " states");
    std::ranges::copy(values, part.begin());
  }
  ctx_.node = {};
}

// Which hit of rate `r` (0, 1, …) `t` is at, within the times' rounding; none between two.
static std::optional<double> hit(const Rate& r, double t) {
  const double k = (t - r.offset) / r.period, nearest = std::round(k);
  // toolkit::same_time, counted in periods (from the offset, where a hit's time is computed)
  if (nearest >= 0 && std::abs(k - nearest) < std::min(1e-9 * std::max(1.0, k), 1e-6 / r.period)) return nearest;
  return std::nullopt;
}

// The next hit of rate `r` after `t`; the one `t` is at is taken.
static double next_hit(const Rate& r, double t) {
  const auto at = hit(r, t);
  const double k = at ? *at + 1 : std::max(0.0, std::floor((t - r.offset) / r.period) + 1);
  return r.offset + k * r.period;
}

double Run::next_step(double t, double left) {
  double h = base_step(t, left);
  if (!rates_.empty()) {
    // the hits of every rate are forced major steps (#126), and with nothing continuous or on the clock, the run
    // steps from hit to hit; on the clock, to its next multiple
    double next = std::numeric_limits<double>::infinity();
    for (const auto& r : rates_) next = std::min(next, next_hit(r, t));
    if (hits_ || continuous_blocks_) {
      if (hits_) h = next_hit({.period = settings_.dt, .offset = 0}, t) - t;
      h = std::min(h, next - t);
    } else {
      h = next - t;
    }
    if (left > 0 && h > left) h = left;
  }
  if (measuring_ && !measuring_->over())
    h = std::min(h, settings_.dt);  // no solver's long step: its PID moves between two steps
  return to_breakpoint(t, h);
}

// A step `h` from `t`, ended at the nearest block breakpoint (a Pulse's edge, #158 review): every step the solver
// takes comes through here, from a flow (next_step) or a Step flow (story_step). Within the times' rounding, a
// breakpoint at `t` is where the run is and one at the step's end is that end: (k+1)·dt − k·dt can be a rounding
// short of dt, and a fixed step keeps its grid, with no step of one rounding after it.
double Run::to_breakpoint(double t, double h) const {
  const double eps = toolkit::same_time(t);
  double first = std::numeric_limits<double>::infinity();
  for (Node* n : breakpoint_nodes_) {
    if (asleep(n)) continue;
    double gap = n->block->next_breakpoint(t) - t;
    if (gap <= eps) gap = n->block->next_breakpoint(t + eps) - t;
    first = std::min(first, gap);
  }
  return first < h - eps ? first : h;
}

double Run::story_step(double t) {
  const Rate grid{.period = settings_.dt, .offset = 0};
  double h = hit(grid, t) ? settings_.dt : next_hit(grid, t) - t;
  for (const auto& [gid, story] : g_.stories)
    if (const auto end = story.step->ends_at(); end && *end > t + 1e-9 * std::max(1.0, t)) h = std::min(h, *end - t);
  return to_breakpoint(t, h);
}

// Steps added one by one drift off the clock's grid by their rounding, after an event has ended one between its hits.
// Late in a run that drift would pass same_time and cost a step of a rounding, so there a time at a hit is the hit.
double Run::on_clock(double t) const {
  if (t <= 1000) return t;  // same_time is 1e-9 of t up to here, which the drift stays far under
  const Rate grid{.period = settings_.dt, .offset = 0};
  const auto at = hit(grid, t);
  return at ? *at * settings_.dt : t;
}

double Run::base_step(double t, double left) {
  // on the clock: its step, or back onto its grid after an event ended a step between its hits
  const Rate grid{.period = settings_.dt, .offset = 0};
  const double clock = hit(grid, t) ? settings_.dt : next_hit(grid, t) - t;
  if (!continuous_blocks_ || hits_) return clock;
  // No continuous state: nothing for the tolerances to control, so an adaptive solver takes its
  // largest step, as Simulink's does (a fixed-step one, the clock step).
  const bool adaptive = settings_.solver == "rk45" || settings_.solver == "cvode" || settings_.solver == "ida";
  double h = solver_ ? solver_->next_step() : adaptive ? std::numeric_limits<double>::infinity() : 0;
  if (h > 0) {
    const auto& o = settings_.solver_options;
    h = std::min(h, o.max_step > 0           ? o.max_step
                    : settings_.duration > 0 ? std::max(settings_.dt, settings_.duration / 50)
                                             : 50 * settings_.dt);
    if (left > 0 && h > left) h = left;
  } else {
    h = clock;  // a fixed-step solver: the clock's
  }
  return h;
}

// Tunable variables (#75). Only a variable the run started with, marked `tunable`, and not a
// formula, changes: it takes its latest value from `list` (a different type, or a value its
// range refuses, is ignored). Formulas over it follow. Then every number param bound to a
// variable that came to something else is changed on its block, which says whether it can.
void Run::tune(const json& list) {
  if (!list.is_array() || !variables_given_.is_array()) return;
  json next = variables_given_;
  for (auto& v : next) {
    if (!v.value("tunable", false) || v.contains("expr")) continue;
    const auto sent = std::ranges::find_if(
        list, [&](const json& x) { return x.value("name", std::string{}) == v.value("name", std::string{}); });
    if (sent != list.end() && !sent->contains("expr") && sent->contains("value") &&
        sent->value("type", std::string{}) == v.value("type", std::string{}))
      v["value"] = sent->at("value");
  }
  apply_variables(next);
}

void Run::apply_variables(const json& next) {
  if (next == variables_given_) return;
  try {
    const toolkit::Variables now(next);
    if (const auto* nodes =
            graph_given_.is_object() && graph_given_.contains("nodes") ? &graph_given_.at("nodes") : nullptr) {
      for (const auto& n : *nodes) {
        const auto found = g_.nodes.find(n.value("id", std::string{}));
        if (found == g_.nodes.end() || !n.contains("params") || !n["params"].is_object()) continue;
        Node& node = found->second;
        for (const auto& [param, given] : n["params"].items()) {
          const auto def = std::ranges::find(node.def.params, param, &toolkit::ParamDef::id);
          if (!toolkit::is_reference(given) || def == node.def.params.end() || !def->is_number()) continue;
          const json value = now.value_for(given, *def, node.id);
          if (value != vars_.value_for(given, *def, node.id))
            change_param(node, *def, value.is_boolean() ? (value.get<bool>() ? 1.0 : 0.0) : value.get<double>());
        }
      }
    }
    if (station_given_.is_object() && station_given_.contains("objects")) {
      for (const auto& o : station_given_.at("objects")) {
        const auto* entry = spec_.catalog->find_object(o.value("type", std::string{}));
        if (!entry || !o.contains("props") || !o["props"].is_object()) continue;
        const auto id = o.value("id", std::string{});
        for (const auto& [prop, given] : o["props"].items()) {
          const auto def = std::ranges::find(entry->def.props, prop, &toolkit::ParamDef::id);
          if (!toolkit::is_reference(given) || def == entry->def.props.end()) continue;
          if (now.value_for(given, *def, id) != vars_.value_for(given, *def, id) &&
              told_.insert(id + "." + prop).second)
            log("warn",
                id + "." + prop + " changes with the next run: a station object takes its properties when it is made");
        }
      }
    }
    vars_ = now;
    variables_given_ = next;
    live_variables_ = variable_values(vars_);
  } catch (const toolkit::VariableError& err) {
    log("warn", std::string("variable change ignored: ") + err.what());
  }
}

// A block's write (#166). Only what the UI may tune: a variable of the run, marked `tunable`,
// not a formula, of the value's type and within its range. A refusal warns once per variable
// and reason, so a block that writes every step doesn't flood the Console.
bool Run::set_variable(std::string_view name, const toolkit::Value& value) {
  const std::string who(name);
  const auto refuse = [&](const std::string& why) {
    if (told_.insert("set:" + who + ":" + why).second) log_(ctx_.node, "warn", "set_variable(\"" + who + "\"): " + why);
    return false;
  };
  if (!variables_given_.is_array()) return refuse("no such variable");
  json next = pending_.is_null() ? variables_given_ : pending_;
  const auto v = std::ranges::find_if(next, [&](const json& x) { return x.value("name", std::string{}) == who; });
  if (v == next.end()) return refuse("no such variable");
  if (v->contains("expr")) return refuse("a formula can't be set; set the variables it uses");
  if (!v->value("tunable", false)) return refuse("not tunable");
  const std::string type = v->value("type", std::string("number"));
  if (const double* number = std::get_if<double>(&value)) {
    if (type == "number") (*v)["value"] = *number;
    else if (type == "boolean") (*v)["value"] = *number != 0;
    else return refuse("is " + type + ", not a number");
  } else if (const auto* text = std::get_if<std::string>(&value)) {
    if (type != "enum" && type != "text" && type != "file" && type != "matrix")
      return refuse("is " + type + ", not text");
    (*v)["value"] = *text;
  } else {
    return refuse("takes a number or text");
  }
  try {
    const toolkit::Variables check(next);  // range, whole, enum options
  } catch (const toolkit::VariableError& err) {
    return refuse(err.what());
  }
  pending_ = std::move(next);
  return true;
}

void Run::commit_variables() {
  if (pending_.is_null()) return;
  const json next = std::move(pending_);
  pending_ = nullptr;
  const json before = vars_.values();
  apply_variables(next);
  const json after = vars_.values();
  json changed = json::object();
  for (const auto& [name, v] : after.items())
    if (!before.contains(name) || before.at(name) != v) changed[name] = v;
  if (!changed.empty()) emit_({{"type", "variables.patch"}, {"values", changed}});
}

// One block's number param to `value`: by the block, else (a block with no state) by making it
// again. Otherwise the user is told once that it waits for the next run.
bool Run::change_param(Node& node, const toolkit::ParamDef& def, double value) {
  auto params = node.params;
  params[def.id] = value;
  if (node.block) {
    if (node.block->set_param(def.id, value)) {
      node.params = std::move(params);
      ++params_epoch_;
      return true;
    }
    if (node.block->stateless()) {
      try {
        node.block = node.entry->make(params, node.text);
        node.params = std::move(params);
        ++params_epoch_;
        return true;
      } catch (const std::exception& err) {
        log("warn", node.id + "." + def.id + ": not changed: " + err.what());
        return false;
      }
    }
  }
  if (told_.insert(node.id + "." + def.id).second)
    log("warn",
        node.id + "." + def.id + " changes with the next run: " + node.def.label + " can't take it during a run");
  return false;
}

// The input a monitor shows: `in`, or its first when none is called that.
static std::size_t shown_input(const toolkit::BlockDef& def) {
  const auto in = std::ranges::find(def.inputs, "in", &toolkit::PortDef::id);
  return in == def.inputs.end() ? 0 : static_cast<std::size_t>(in - def.inputs.begin());
}

// Where a number comes from that a monitor computed (its step's `value`): not its input's source, whose unit it hasn't.
static const toolkit::PortDef kOwnValue{.id = "value", .components = {{"value", ""}}};

// Every node's outputs, wiring and loop as pointers, and g_.order as nodes: what a pass reads every step.
void Run::plan() {
  for (auto& [id, n] : g_.nodes) n.out = &outputs_[id];
  for (auto& [id, n] : g_.nodes) {
    n.wired.clear();
    for (const auto& port : n.def.inputs)
      if (const auto wire = g_.wires.find({id, port.id}); wire != g_.wires.end())
        n.wired.push_back({.port = &port,
                           .from = &outputs_[wire->second.first],
                           .from_port = wire->second.second,
                           .checked = port.matrix || port.type == "points" || toolkit::is_vector_type(port.type),
                           .number = port.type == "signal" && !port.matrix,
                           .vectors = port.broadcast && (!n.def.elementwise || n.lanes),
                           .index = static_cast<std::size_t>(&port - n.def.inputs.data())});
    if (const auto loop = g_.loops.find(id); loop != g_.loops.end()) n.loop = &loop->second;
  }
  // What samples (#258): each monitor input (or instrument) a series of its own, and the output wired into each
  // input, for a vector's component names, so a pass looks neither up by name.
  every_pass_.clear();
  recordings_.clear();
  recording_of_.clear();
  for (auto& [id, n] : g_.nodes) {
    n.sources.assign(n.def.inputs.size(), nullptr);
    for (std::size_t i = 0; i < n.def.inputs.size(); ++i)
      if (const auto wire = g_.wires.find({id, n.def.inputs[i].id}); wire != g_.wires.end())
        if (const auto source = g_.nodes.find(wire->second.first); source != g_.nodes.end()) {
          const auto& outs = source->second.def.outputs;
          const auto it = std::ranges::find(outs, wire->second.second, &toolkit::PortDef::id);
          n.sources[i] = it == outs.end() ? nullptr : &*it;
        }
    n.series = static_cast<std::uint32_t>(every_pass_.size());
    const bool samples = !(n.object || n.block) || !n.def.instrument.empty();
    if (!samples) continue;
    // a To series records every pass, as a Scope shows it
    const bool scope = n.def.instrument == "scope" || n.def.instrument == "graph" || n.records.has_value();
    every_pass_.insert(every_pass_.end(), std::max<std::size_t>(1, n.def.inputs.size()),
                       scope                           ? EveryPass::plot
                       : n.def.instrument == "speaker" ? EveryPass::sound
                                                       : EveryPass::no);
    recording_of_.resize(every_pass_.size(), -1);
    if (n.records && !n.commented) {
      recording_of_[n.series] = static_cast<int>(recordings_.size());
      recordings_.push_back({.node = &n, .what = *n.records});
    }
  }
  plan_slots();
  order_ = nodes_of(g_.order);
  ++outputs_shape_;
}

// How many numbers a node reads and gives: its ports, and for a numeric Model also those its object declares and this
// block doesn't have, after them (graph.cpp's ids_of).
static std::size_t inputs_read(const Node& n) {
  return n.numeric_model ? n.numeric_model->input_ids().size() : n.def.inputs.size();
}
static std::size_t outputs_given(const Node& n) {
  return n.numeric_model ? n.numeric_model->output_ids().size() : n.def.outputs.size();
}

// The pass on slots (#258, E1b). In a clock run without a Step flow, every numeric block's and numeric Model's
// outputs live in one buffer of doubles: a numeric block reads its inputs there by index (in place when they are one
// run of slots) and writes its outputs there, with no map, variant or copy per call; a reader of Values (a monitor,
// a Values block) reads a slot as a number. Their Values are written too only where something reads them as such:
// a block with an instrument (its first output, sampled) and the held outputs the solver watches (advance()).
// Commented, looped and lane nodes, and run-once and Step flows, keep their outputs in Values alone, as before.
void Run::plan_slots() {
  slots_.assign(1, 0.0);
  std::size_t widest = 0;
  for (const auto& item : objects_)  // one that no block is linked to reads zeros too (#864)
    if (const auto* m = dynamic_cast<const toolkit::NumericModel*>(item.instance.get()))
      widest = std::max(widest, m->input_ids().size());
  for (auto& [id, n] : g_.nodes) {
    n.out_slot = 0;
    n.written = n.in_slotted = n.in_ready = false;
    n.mirror = true;
    n.in_run = 0;
    n.in_slots.clear();
    n.sample_wire = nullptr;
    for (auto& w : n.wired) {
      w.source = nullptr;
      w.source_slot = 0;
    }
    widest = std::max(widest, n.def.inputs.size());
  }
  zeros_.assign(widest, 0.0);
  if (settings_.mode != RunSettings::Mode::Clock || g_.has_steps || !g_.stories.empty()) return;
  const auto numeric = [](Node& n) {
    return !n.commented && !n.in_loop && !n.lanes && (n.numeric_model || (n.block && numeric_of(n)));
  };
  for (auto& [id, n] : g_.nodes)
    if (numeric(n)) {
      n.out_slot = static_cast<std::uint32_t>(slots_.size());
      slots_.resize(slots_.size() + outputs_given(n), 0.0);
      n.mirror = !n.def.instrument.empty();  // a block with an instrument samples its first output from `out`
    }
  for (auto& [id, n] : g_.nodes) {
    bool all = true;
    for (auto& w : n.wired) {
      const auto wire = g_.wires.find({id, w.port->id});
      Node& from = g_.nodes.at(wire->second.first);
      const auto& outs = from.def.outputs;
      const auto port = std::ranges::find(outs, w.from_port, &toolkit::PortDef::id);
      if (!from.out_slot || port == outs.end() || w.checked) {  // read as a Value
        all = false;
        if (from.out_slot) from.mirror = true;
        continue;
      }
      w.source = &from;
      w.source_slot = from.out_slot + static_cast<std::uint32_t>(port - outs.begin());
    }
    // a monitor that shows its input as it comes (no conversion, one sample per pass): sampled from the slot
    if (!n.block && !n.object && !n.monitor && !n.def.sample_per_input && !n.commented)
      for (const auto& w : n.wired)
        if (w.index == shown_input(n.def) && w.source_slot) n.sample_wire = &w;
    if (!all || !numeric(n)) continue;
    n.in_slotted = true;
    n.in_slots.assign(n.def.inputs.size(), 0);
    for (const auto& w : n.wired) n.in_slots[w.index] = w.source_slot;
    n.x.assign(inputs_read(n), 0.0);
    bool run = !n.in_slots.empty() && n.in_slots.front() != 0 && n.x.size() == n.in_slots.size();
    for (std::size_t i = 1; run && i < n.in_slots.size(); ++i) run = n.in_slots[i] == n.in_slots.front() + i;
    n.in_run = run ? n.in_slots.front() : 0;
  }
}

std::vector<Node*> Run::nodes_of(const std::vector<std::string>& ids) {
  std::vector<Node*> out;
  out.reserve(ids.size());
  for (const auto& id : ids) out.push_back(&g_.nodes.at(id));
  return out;
}

// A number's input got something else: a text, or a vector from a port that says "any". The run fails there.
static void check_number(const Node& node, const Node::Wired& w) {
  if (const auto mismatch = toolkit::number_value_mismatch(*w.value, w.vectors))
    throw GraphError(node.id, "input " + node.id + "." + w.port->id + " " + *mismatch);
}

// A number's input got a matrix: one of 1 by 1 is its number (the u of a state feedback u = -Kx), and any other stops
// the run, which says its size.
static double one_number(const Graph& g, const Node& node, const Node::Wired& w, const toolkit::Table& matrix) {
  const std::size_t rows = matrix.size(), columns = rows == 0 ? 0 : matrix.front().size();
  if (rows == 1 && columns == 1) return matrix.front().front();
  const std::string tall = toolkit::integer_text(rows);
  const bool an = tall.front() == '8' || rows == 11 || rows == 18;
  throw GraphError(node.id, g.wires.at({node.id, w.port->id}).first + " gives " + (an ? "an " : "a ") + tall + " by " +
                                toolkit::integer_text(columns) + " matrix, and " + w.port->id + " takes one number");
}

const toolkit::Values& Run::inputs_of(const Node& node) {
  auto& in = node.in;  // unconnected inputs stay absent and read as 0
  for (const auto& w : node.wired) {
    if (w.source_slot) {  // a number in the run's slots (#258, E1b): absent until its source gave it
      if (!w.source->written) {
        in.erase(w.port->id);
        w.slot = nullptr;
      } else if (!w.slot) {
        w.slot = &in.insert_or_assign(w.port->id, slots_[w.source_slot]).first->second;
      } else {
        *w.slot = slots_[w.source_slot];
      }
      continue;
    }
    if (w.shape != outputs_shape_) {  // the outputs changed shape since it looked: again, by name
      const auto v = w.from->find(w.from_port);
      w.value = v == w.from->end() ? nullptr : &v->second;
      w.shape = outputs_shape_;
    }
    if (!w.value) {
      in.erase(w.port->id);  // only its own entry goes: the other wires' places stay good
      w.slot = nullptr;
      continue;
    }
    const toolkit::Value* value = w.value;
    // What the input takes, where the wire brings another form of it: a number that reaches a list input is a list of
    // one there (State space's one output), a list that reaches a matrix input is its column, and a matrix of one number
    // is that number at a number's input.
    toolkit::Value as;
    if (w.checked) {
      if (const double* number = std::get_if<double>(value); number && toolkit::is_vector_type(w.port->type))
        value = &(as = toolkit::Vector{*number});
      else if (const auto* list = std::get_if<toolkit::Vector>(value); list && w.port->matrix) {
        toolkit::Table column;
        column.reserve(list->size());
        for (const double v : *list) column.push_back({v});
        value = &(as = std::move(column));
      }
      if (const auto mismatch = toolkit::vector_value_mismatch(*w.port, *value))
        throw GraphError(node.id, "input " + node.id + "." + w.port->id + " " + *mismatch);
    }
    if (w.number) {
      if (const auto* matrix = std::get_if<toolkit::Table>(value)) value = &(as = one_number(g_, node, w, *matrix));
      else check_number(node, w);
    }
    if (!w.slot) w.slot = &in.insert_or_assign(w.port->id, *value).first->second;
    else *w.slot = *value;
  }
  return in;
}

Run::Numbers Run::numbers_in(const Node& node) {
  const std::size_t n = node.def.inputs.size();
  if (node.in_ready) {  // every input a slot, every source given (#258, E1b)
    if (node.in_run) return {std::span<const double>(slots_.data() + node.in_run, n), node.in_mask};
    for (std::size_t i = 0; i < n; ++i) node.x[i] = slots_[node.in_slots[i]];
    return {node.x, node.in_mask};
  }
  node.x.assign(inputs_read(node), 0.0);
  std::uint64_t wired = 0;
  bool ready = node.in_slotted;
  for (const auto& w : node.wired) {
    if (w.source_slot) {
      if (!w.source->written) {  // absent: 0, not wired
        ready = false;
        continue;
      }
      if (w.index < 64) wired |= std::uint64_t{1} << w.index;
      node.x[w.index] = slots_[w.source_slot];
      continue;
    }
    if (w.shape != outputs_shape_) {
      const auto v = w.from->find(w.from_port);
      w.value = v == w.from->end() ? nullptr : &v->second;
      w.shape = outputs_shape_;
    }
    if (!w.value) continue;  // absent: 0, not wired
    if (w.checked)
      if (const auto mismatch = toolkit::vector_value_mismatch(*w.port, *w.value))
        throw GraphError(node.id, "input " + node.id + "." + w.port->id + " " + *mismatch);
    if (w.index < 64) wired |= std::uint64_t{1} << w.index;
    if (const double* v = std::get_if<double>(w.value)) node.x[w.index] = *v;
    else if (const auto* matrix = std::get_if<toolkit::Table>(w.value); matrix && w.number)
      node.x[w.index] = one_number(g_, node, w, *matrix);
    else if (w.number) check_number(node, w);
  }
  if (n > 64) wired = ~std::uint64_t{0};
  node.in_mask = wired;
  if (ready) node.in_ready = true;  // from now on in place or by index: every source keeps giving its outputs
  return {node.x, wired};
}

std::span<const double> Run::model_inputs(const Continuous& c) {
  if (c.linked) return numbers_in(*c.linked).x;
  return {zeros_.data(), c.numeric->input_ids().size()};
}

std::span<double> Run::numbers_out(Node& node) {
  const std::size_t n = outputs_given(node);
  if (!node.out_slot) {
    node.y.assign(n, 0.0);
    return node.y;
  }
  const std::span<double> y(slots_.data() + node.out_slot, n);
  std::ranges::fill(y, 0.0);
  return y;
}

void Run::put_numbers(Node& node, std::span<const double> y) {
  if (node.out_slot) {  // already in its slots
    node.written = true;
    if (!node.mirror) return;
  }
  put_values(node, y);
}

void Run::put_values(Node& node, std::span<const double> y) {
  const auto& ports = node.def.outputs;
  if (node.out_shape != outputs_shape_ || node.out_slots.size() != ports.size()) {
    // its outputs as its ports, each a number: the map made once, then written in place
    const bool fits = node.out->size() == ports.size() &&
                      std::ranges::all_of(ports, [&](const auto& p) { return node.out->contains(p.id); });
    if (!fits) {
      toolkit::Values fresh;
      for (const auto& p : ports) fresh.emplace(p.id, 0.0);
      set_outputs(*node.out, std::move(fresh));
    }
    node.out_slots.clear();
    for (const auto& p : ports) node.out_slots.push_back(&node.out->find(p.id)->second);
    node.out_shape = outputs_shape_;
  }
  for (std::size_t j = 0; j < ports.size(); ++j) *node.out_slots[j] = y[j];
}

void Run::step_numbers(Node& node, toolkit::NumericBlock& block, std::span<double> out) {
  const auto in = numbers_in(node);
  const toolkit::Ports ports{.in = in.x, .out = out, .wired_mask = in.wired};
  if (asks(block) && block.outputs_for_into(ctx_, ports)) return;
  block.step_into(ctx_, ports);
}

const toolkit::Values& Run::outputs_of(Node& node) {
  if (node.out_slot && !node.mirror && node.written)
    put_values(node, std::span<const double>(slots_.data() + node.out_slot, node.def.outputs.size()));
  return *node.out;
}

void Run::set_outputs(toolkit::Values& out, toolkit::Values&& next) {
  const bool same = out.size() == next.size() &&
                    std::ranges::equal(out, next, [](const auto& a, const auto& b) { return a.first == b.first; });
  if (!same) {
    out = std::move(next);
    ++outputs_shape_;
    return;
  }
  auto at = out.begin();
  for (auto& [port, value] : next) (at++)->second = std::move(value);
}

const Samples& Run::pass() {
  auto& samples = pass_samples_;
  pass_over_into(order_, samples);
  commit_variables();  // between passes, so every block saw the same variables this one
  if (!logged_.empty() && settings_.output_step > 0 && !on_output_grid(ctx_.t))  // only the output step's multiples
    std::erase_if(samples, [&](const Sample& s) {
      const int at = s.series < recording_of_.size() ? recording_of_[s.series] : -1;
      return is_scope_sample(s) && (at < 0 || recordings_[static_cast<std::size_t>(at)].node->rate_period <= 0);
    });
  emit_scope_samples_in(samples);
  return samples;
}

void Run::keep_story(Samples samples) {
  Samples rest = emit_scope_samples(std::move(samples));
  std::map<std::string_view, Samples> latest;  // by monitor
  for (auto& sample : rest) latest[sample.node].push_back(std::move(sample));
  for (auto& [node, list] : latest) story_samples_.insert_or_assign(std::string(node), std::move(list));
}

bool Run::reads_numbers(Node& node) {
  if (node.commented && node.comment_mode == "through") return false;
  return node.numeric_model || (!node.object && numeric_of(node));
}

bool Run::reads_anew(Node& node, const Loop* loop) {
  const bool through = node.commented && node.comment_mode == "through";
  if (!through && node.object && !node.model) return false;
  if (!through && node.block && !node.def.feedthrough && node.reads_now.empty()) return false;
  const bool numbers = reads_numbers(node);
  return std::ranges::any_of(node.wired, [&](const Node::Wired& w) {
    if (!through && node.model && !node.model->feedthrough_from(w.index)) return false;
    if (loop && std::ranges::any_of(loop->blocks, [&](const auto& id) { return g_.nodes.at(id).out == w.from; }))
      return false;
    const auto from = w.from->find(w.from_port);
    const toolkit::Value* now = from == w.from->end() ? nullptr : &from->second;  // null: not given, read as 0
    if (numbers) {
      if (w.index >= node.x.size()) return true;  // never called
      if (w.index < 64 && ((node.in_mask >> w.index) & 1) != (now ? 1U : 0U)) return true;
      const double* number = now ? std::get_if<double>(now) : nullptr;
      return !toolkit::same_number(number ? *number : 0.0, node.x[w.index]);
    }
    const auto was = node.in.find(w.port->id);
    return was == node.in.end() ? now != nullptr : !now || !same_value(was->second, *now);
  });
}

void Run::pass_again() {
  again_ = true;
  // One group of blocks in order; whether any was called. A loop is solved whole, when something from outside it changed.
  const auto over = [&](const std::vector<Node*>& order, const auto& keep) {
    std::set<std::string_view> solved;
    bool any = false;
    for (Node* node : order) {
      if (node->loop && std::ranges::any_of(node->loop->blocks, [&](const std::string& id) {
            return reads_anew(g_.nodes.at(id), node->loop);
          }))
        solved.insert(node->loop->blocks.begin(), node->loop->blocks.end());
      if (!(node->in_loop ? solved.contains(node->id) : reads_anew(*node, nullptr))) continue;
      keep(pass_over(std::vector<Node*>{node}));
      any = true;
    }
    return any;
  };
  const auto shown = [&](Samples samples) {
    emit_scope_samples_in(samples);
    for (auto& sample : samples) {
      const auto old = std::ranges::find(pass_samples_, sample.series, &Sample::series);
      if (old == pass_samples_.end()) pass_samples_.push_back(std::move(sample));
      else *old = std::move(sample);
    }
  };
  // A story's blocks read those outside it, and those outside read a story's: once more for each story, at most.
  for (std::size_t round = 0; round <= g_.stories.size(); ++round) {
    bool any = over(order_, shown);
    for (auto& [gid, story] : g_.stories)
      if (story.step->active())
        any = over(nodes_of(story.order), [&](Samples samples) { keep_story(std::move(samples)); }) || any;
    if (!any) break;
  }
  again_ = false;
  commit_variables();
}

bool Run::on_output_grid(double t) const {
  const double k = t / settings_.output_step;
  return std::abs(k - std::round(k)) < 1e-9 * std::max(1.0, k);
}

// The Scopes' and Graphs' samples inside the major step [t0, t0 + h] (#126 c): `refine` − 1 evenly spaced,
// or the multiples of `output_step` strictly inside. The continuous blocks are evaluated there, the states
// interpolated between the step's ends (cubic Hermite, from their derivatives there); discrete outputs hold.
void Run::log_between(double t0, double h, const toolkit::solve::State& x0, const toolkit::solve::State& f0,
                      const toolkit::solve::State& x1) {
  std::vector<double> at;
  if (settings_.output_step > 0) {
    const double step = settings_.output_step, eps = 1e-9 * std::max(1.0, (t0 + h) / step);
    for (auto k = static_cast<long long>(std::floor(t0 / step)) + 1;; ++k) {
      const double tau = static_cast<double>(k) * step;
      if (tau / step >= (t0 + h) / step - eps) break;
      if (tau / step > t0 / step + eps) at.push_back(tau);
    }
  } else {
    for (int i = 1; i < settings_.refine; ++i) at.push_back(t0 + h * i / settings_.refine);
  }
  // never past the run's end (its last pass is there; the step after it is the solver's own, #114)
  if (settings_.duration > 0) std::erase_if(at, [&](double tau) { return tau > settings_.duration * (1 + 1e-12); });
  // a sliver of a step (the clock's rounding at the end) has nothing inside it
  if (at.empty() || h <= 1e-9 * std::max(1.0, std::abs(t0))) return;
  const auto f1 = x1.empty() ? toolkit::solve::State{} : derivatives(t0 + h, x1);
  toolkit::solve::State x(x1.size());
  logging_ = true;
  const Minor inside(ctx_);
  for (const double tau : at) {
    if (!x1.empty()) {
      const double s = (tau - t0) / h, s2 = s * s, s3 = s2 * s;
      for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = (2 * s3 - 3 * s2 + 1) * x0[i] + (s3 - 2 * s2 + s) * h * f0[i] + (-2 * s3 + 3 * s2) * x1[i] +
               (s3 - s2) * h * f1[i];
      put_states(x);
    }
    ctx_.t = tau;
    auto& samples = between_samples_;
    pass_over_into(logged_, samples);
    std::erase_if(samples, [&](const Sample& s) { return !is_scope_sample(s); });
    emit_samples(samples);
  }
  logging_ = false;
  if (!x1.empty()) put_states(x1);
}

bool Run::is_scope_sample(const Sample& sample) const {
  // A graph plots over time too: both sample every pass, so they show every step a solver took.
  return sample.series < every_pass_.size() && every_pass_[sample.series] == EveryPass::plot;
}

bool Run::goes_every_pass(const Sample& sample) const {
  return sample.series < every_pass_.size() && every_pass_[sample.series] != EveryPass::no;
}

Samples Run::emit_scope_samples(Samples samples) {
  emit_scope_samples_in(samples);
  return samples;
}

void Run::emit_scope_samples_in(Samples& samples) {
  // the Scopes' and Speakers' in order, then the rest kept in theirs for frame(); no buffer made (#258, E1b): a pass
  // whose samples are all theirs (or none) sends them as they are
  const auto scope = [&](const Sample& s) { return goes_every_pass(s); };
  const auto count = static_cast<std::size_t>(std::ranges::count_if(samples, scope));
  if (count == samples.size()) {
    emit_samples(samples);
    samples.clear();
    return;
  }
  if (count == 0) return;
  scope_samples_.clear();
  for (auto& s : samples)
    if (scope(s)) scope_samples_.push_back(std::move(s));
  emit_samples(scope_samples_);
  std::erase_if(samples, scope);  // a moved-from sample keeps its series
}

Samples Run::pass_over(const std::vector<std::string>& order) { return pass_over(nodes_of(order)); }

Samples Run::pass_over(const std::vector<Node*>& order) {
  Samples samples;
  pass_over_into(order, samples);
  return samples;
}

void Run::pass_over_into(const std::vector<Node*>& order, Samples& samples) {
  samples.clear();
  memo_valid_ = false;  // the blocks evaluated again, at the pass's time
  // What an instrument shows, `shown` (null: nothing, read as 0), as `signal` samples. `port` is the output it came
  // from, for a vector's component names, or kOwnValue. `input` names the monitor's input it came in by, for one with
  // several (`sample_per_input`), else "". `series` is the sample's (Node::series). No string is copied (#258).
  const auto sample = [&](const Node& node, const toolkit::Value* shown, const toolkit::PortDef* port,
                          std::string_view input, std::uint32_t series) {
    const double t = sample_time(ctx_.t);
    const std::string_view id = node.id;
    if (const auto* text = shown ? std::get_if<std::string>(shown) : nullptr) {
      samples.push_back({.node = id, .port = input, .t = t, .v = *text, .series = series});
    } else if (const auto* vector = shown ? std::get_if<toolkit::Vector>(shown) : nullptr) {
      if (node.def.whole_vector || settings_.mode == RunSettings::Mode::Clock) {
        // A readout or scope shows the whole vector, and a graph in a clock run draws one trace per component
        // over time: the vector is one sample. A Graph in a run-once plots it by index (x is
        // the index), useful for point series.
        samples.push_back({.node = id, .port = input, .t = t, .v = *vector, .components = port, .series = series});
      } else {
        for (std::size_t i = 0; i < vector->size(); ++i)
          samples.push_back({.node = id,
                             .port = input,
                             .t = static_cast<double>(i),
                             .index = true,
                             .v = (*vector)[i],
                             .series = series});
      }
    } else if (const auto* points = shown ? std::get_if<toolkit::Table>(shown) : nullptr) {
      if (port != nullptr && port->matrix) {
        samples.push_back({.node = id, .port = input, .t = t, .v = matrix_text(*points), .series = series});
      } else if (!node.def.whole_vector && settings_.mode == RunSettings::Mode::Once) {
        // A Graph in a run-once plots a list of points as a curve: the second coordinate over
        // the first (a point of one coordinate over its index).
        for (std::size_t i = 0; i < points->size(); ++i) {
          const auto& p = (*points)[i];
          const bool xy = p.size() >= 2;
          samples.push_back({.node = id,
                             .port = input,
                             .t = xy ? p[0] : static_cast<double>(i),
                             .v = xy          ? p[1]
                                  : p.empty() ? 0.0
                                              : p[0],
                             .series = series});
        }
      } else {
        samples.push_back({.node = id, .port = input, .t = t, .v = points_text(*points), .series = series});
      }
    } else {
      const double* number = shown ? std::get_if<double>(shown) : nullptr;  // anything else reads 0, as get_or
      samples.push_back({.node = id,
                         .port = input,
                         .t = t,
                         .v = number ? *number : 0.0,
                         .components = port == &kOwnValue ? port : nullptr,
                         .series = series});
    }
  };
  // The output port wired into `node`'s input `i` (plan()), for a vector's component names.
  const auto source_port = [](const Node& node, std::size_t i) -> const toolkit::PortDef* {
    return i < node.sources.size() ? node.sources[i] : nullptr;
  };
  // A block with a rate of its own runs only at its hits, its dt the time since its last one (#126).
  // A discrete block on the clock likewise, at the clock's hits only: another rate's hit, or an event, between
  // them is not its (#155 review); there it holds, and its dt is the clock step.
  // A hit is taken once. Two steps can be at the same one: an event may end a step just before or after it, within the
  // times' rounding, and the first of them takes it. The linked block of an object that steps itself holds while the
  // object is ahead of the run (advance_station).
  const auto clock_hit = hit({.period = settings_.dt, .offset = 0}, ctx_.t);
  const auto hit_of = [&](const Node& n) {
    return n.on_clock ? clock_hit : hit({.period = n.rate_period, .offset = n.rate_offset}, ctx_.t);
  };
  const auto off_hit = [&](const Node& n) {
    if (again_) return false;
    if (!n.on_clock && n.rate_period <= 0) return n.steps_itself && station_ahead();
    const auto at = hit_of(n);
    return !at || (at == n.last_hit_index && n.last_hit_step != step_);
  };
  struct OwnDt {  // its dt while it is called, then the pass's again
    toolkit::Context& ctx;
    double was;
    OwnDt(toolkit::Context& c, std::optional<double> dt) : ctx(c), was(c.dt) {
      if (dt) ctx.dt = *dt;
    }
    OwnDt(const OwnDt&) = delete;
    OwnDt& operator=(const OwnDt&) = delete;
    ~OwnDt() { ctx.dt = was; }
  };
  const auto own_dt = [&](const Node& n) -> std::optional<double> {
    if (n.on_clock) return settings_.dt;
    if (n.rate_period <= 0) return std::nullopt;
    return n.last_hit ? ctx_.t - *n.last_hit : n.rate_period;
  };
  for (Node* at : order) {
    auto& node = *at;
    const auto& id = node.id;
    if (node.loop) solve_loop(*node.loop);
    node.holds = off_hit(node);
    if (node.holds) {
      if (node.rate_period > 0 && !node.last_hit) give_initial(node);
      // it holds; what it would have read is kept, for a Step run that ends here (pass_again())
      if (!g_.has_steps) continue;
      if (reads_numbers(node)) numbers_in(node);
      else inputs_of(node);
      continue;
    }
    ctx_.node = id;  // the call (#258: no guard per call; a call that throws leaves it set for end())
    const OwnDt dt(ctx_, own_dt(node));
    if (node.commented && node.comment_mode == "through") {
      give_outputs(node);
      continue;
    }
    if (node.object || node.block) {
      give_outputs(node);
    } else if (const auto* w = node.sample_wire) {  // a monitor on a slot (#258, E1b): absent (0) until given
      const toolkit::Value shown = slots_[w->source_slot];
      sample(node, w->source->written ? &shown : nullptr, nullptr, {}, node.series);
      continue;
    } else {  // a monitor: what it shows is its "value" output, or its input
      const auto& in = inputs_of(node);
      const auto& inputs = node.def.inputs;
      if (node.records) {  // To series: a number or a vector as it comes, a matrix row by row
        const auto it = in.find("u");
        const toolkit::Value* shown = it == in.end() ? nullptr : &it->second;
        toolkit::Value flat;
        if (const auto* matrix = shown ? std::get_if<toolkit::Table>(shown) : nullptr) {
          std::vector<double> values;
          for (const auto& row : *matrix) {
            if (row.size() != matrix->front().size())
              throw GraphError(node.id, node.id + ": To series takes a matrix with rows of one length");
            values.insert(values.end(), row.begin(), row.end());
          }
          if (const int kept = recording_of_[node.series]; kept >= 0)
            recordings_[static_cast<std::size_t>(kept)].rows = matrix->size();
          flat = std::move(values);
          shown = &flat;
        } else if (shown && !std::holds_alternative<double>(*shown) &&
                   !std::holds_alternative<toolkit::Vector>(*shown)) {
          throw GraphError(node.id, node.id + ": To series records a number, a vector or a matrix");
        }
        sample(node, shown, source_port(node, 0), {}, node.series);
        continue;
      }
      if (node.def.sample_per_input) {  // one sample per wired input, tagged with it
        for (std::size_t i = 0; i < inputs.size(); ++i)
          if (const auto v = in.find(inputs[i].id); v != in.end())
            sample(node, &v->second, source_port(node, i), inputs[i].id, node.series + static_cast<std::uint32_t>(i));
        continue;
      }
      const std::size_t shows = shown_input(node.def);
      const auto it = shows < inputs.size() ? in.find(inputs[shows].id) : in.end();
      const toolkit::Value* shown = it == in.end() ? nullptr : &it->second;
      const toolkit::PortDef* port = source_port(node, shows);
      toolkit::Values converted;
      if (node.monitor)
        if (converted = node.monitor->step(ctx_, in); converted.contains("value")) {
          shown = &converted.at("value");
          if (std::holds_alternative<double>(*shown)) port = &kOwnValue;
        }
      sample(node, shown, port, {}, node.series);
      continue;
    }
    // A block with an instrument and outputs (a Switch) shows its first output.
    if (!node.def.instrument.empty() && !node.def.outputs.empty()) {
      const auto& port = node.def.outputs.front();
      const auto it = node.out->find(port.id);
      sample(node, it == node.out->end() ? nullptr : &it->second, &port, {}, node.series);
    }
  }
  ctx_.node = {};
  // Blocks without feedthrough take this pass's inputs now that every block has run (not at a logged point
  // inside a step: there they only give their outputs).
  for (Node* at : logging_ ? std::vector<Node*>{} : order) {
    auto& node = *at;
    if (!node.block || node.def.feedthrough || node.commented || node.holds) continue;
    ctx_.node = node.id;
    const OwnDt dt(ctx_, own_dt(node));
    if (auto* numeric = numeric_of(node)) {
      node.y.assign(node.def.outputs.size(), 0.0);  // not read: its outputs were given in the pass
      step_numbers(node, *numeric, node.y);
    } else {
      node.block->step(ctx_, inputs_of(node));
    }
  }
  ctx_.node = {};
  if (logging_) return;
  for (Node* at : order) {
    if ((!at->on_clock && at->rate_period <= 0) || at->holds) continue;
    at->last_hit = ctx_.t;
    at->last_hit_index = hit_of(*at);
    at->last_hit_step = step_;
  }
}

// Before its first hit a block with a rate of its own gives what it starts with, its outputs from its state: one
// without feedthrough, or with an `initial`. Any other (a Zero-order hold) has no outputs yet.
void Run::give_initial(Node& node) {
  if (!node.block) return;
  const auto& params = node.def.params;
  if (node.def.feedthrough && std::ranges::find(params, "initial", &toolkit::ParamDef::id) == params.end()) return;
  if (auto* numeric = numeric_of(node)) {
    const auto y = numbers_out(node);
    numeric->outputs_into(y);
    put_numbers(node, y);
  } else if (auto out = node.block->outputs(); !out.empty()) {
    set_outputs(*node.out, std::move(out));
  }
}

void Run::give_outputs(Node& node) {
  if (node.commented && node.comment_mode == "through") {
    toolkit::Values in = inputs_of(node);
    toolkit::Values out;
    for (const auto& out_p : node.def.outputs) {
      if (auto it = in.find(out_p.id); it != in.end()) {
        out[out_p.id] = it->second;
      } else if (out_p.id == "out" && in.contains("in")) {
        out["out"] = in.at("in");
      } else if (node.def.inputs.size() == 1 && node.def.outputs.size() == 1) {
        if (!in.empty()) {
          out[out_p.id] = in.begin()->second;
        }
      }
    }
    set_outputs(*node.out, std::move(out));
  } else if (node.numeric_model) {  // the same as arrays (#258): only inputs with feedthrough_from(), else 0
    const auto& m = *node.numeric_model;
    const std::size_t n = m.input_ids().size();
    bool any = false, all = true;
    for (std::size_t i = 0; i < n; ++i) {
      const bool on = m.feedthrough_from(i);
      any = any || on;
      all = all && on;
    }
    std::span<const double> u;
    if (!any) {
      u = {zeros_.data(), n};
    } else if (all) {
      u = numbers_in(node).x;
    } else {
      const auto in = numbers_in(node).x;
      model_u_.assign(n, 0.0);
      for (std::size_t i = 0; i < n && i < in.size(); ++i)
        if (m.feedthrough_from(i)) model_u_[i] = in[i];
      u = model_u_;
    }
    const auto y = numbers_out(node);
    m.outputs_into(ctx_.t, m.x(), u, y);
    put_numbers(node, y);
    return;
  } else if (node.model) {  // g(t, x, in) at the pass's time and state (#256); only inputs with feedthrough_from()
    const auto& m = *node.model;
    const std::size_t n = node.def.inputs.size();
    bool any = false, all = true;
    for (std::size_t i = 0; i < n; ++i) {
      const bool on = m.feedthrough_from(i);
      any = any || on;
      all = all && on;
    }
    toolkit::Values in;
    if (all && n > 0) {
      in = inputs_of(node);
    } else if (any) {
      const auto full = inputs_of(node);
      for (std::size_t i = 0; i < n; ++i)
        if (m.feedthrough_from(i))
          if (const auto it = full.find(node.def.inputs[i].id); it != full.end())
            in[node.def.inputs[i].id] = it->second;
    }
    set_outputs(*node.out, m.outputs(ctx_.t, m.x(), in));
  } else if (node.object) {
    set_outputs(*node.out, node.object->read());
  } else if (auto* numeric = numeric_of(node)) {  // numbers in, numbers out: no map made (#258)
    const auto y = numbers_out(node);
    if (node.def.feedthrough) {
      step_numbers(node, *numeric, y);
    } else if (node.reads_now.empty()) {
      numeric->outputs_into(y);  // its inputs come after the pass
    } else {  // all but those it reads now
      const auto in = numbers_in(node);
      numeric->outputs_for_into(ctx_, {.in = in.x, .out = y, .wired_mask = in.wired});
    }
    put_numbers(node, y);
    return;
  } else if (!node.def.feedthrough) {  // its inputs come after the pass, all but those it reads now
    auto given = node.reads_now.empty() ? std::nullopt : node.block->outputs_for(ctx_, inputs_of(node));
    set_outputs(*node.out, given ? std::move(*given) : node.block->outputs());
  } else {
    const auto& in = inputs_of(node);
    auto given = asks(*node.block) ? node.block->outputs_for(ctx_, in) : std::nullopt;
    set_outputs(*node.out, given ? std::move(*given) : node.block->step(ctx_, in));
  }
  validate_vector_outputs(node, *node.out);
}

void Run::solve_loop(const Loop& loop) {
  const std::string& first = loop.blocks.front();
  std::string through;
  for (const auto& id : loop.blocks) through += (through.empty() ? "" : ", ") + id;
  const auto fail_with = [&](const std::string& why) {
    throw GraphError(
        first, "algebraic loop through " + through + ": " + why +
                   ". Break it with a block that doesn't pass its input straight through (a delay, an integrator)");
  };
  // A block with state gives its outputs without stepping (Block::outputs_for) while the loop
  // is solved; step() advances it once, in the pass, from the solution.
  const auto bypassed = [](const Node& node) { return node.commented && node.comment_mode == "through"; };
  const auto give = [&](const std::string& id) {
    auto& node = g_.nodes.at(id);
    ctx_.node = node.id;  // the call (#258: no guard per call)
    if (!node.block || bypassed(node) || node.block->stateless()) {
      give_outputs(node);
    } else {
      auto out = node.block->outputs_for(ctx_, inputs_of(node));
      if (!out) fail_with(id + " keeps state and can't give its outputs without stepping (Block::outputs_for)");
      set_outputs(outputs_[id], std::move(*out));
      validate_vector_outputs(node, outputs_[id]);
    }
    ctx_.node = {};
  };
  // Each torn output as numbers: a number is one, a vector its elements.
  std::vector<std::size_t> sizes;  // per torn output; 0: a number
  const auto read = [&](bool learn) {
    std::vector<double> x;
    for (std::size_t i = 0; i < loop.torn.size(); ++i) {
      const auto& [node, port] = loop.torn[i];
      const auto& out = outputs_[node];
      const auto it = out.find(port);
      std::size_t n = 0;
      if (it == out.end() || std::holds_alternative<double>(it->second)) {
        x.push_back(it == out.end() ? 0.0 : std::get<double>(it->second));
      } else if (const auto* v = std::get_if<toolkit::Vector>(&it->second)) {
        n = v->size();
        x.insert(x.end(), v->begin(), v->end());
      } else {
        fail_with(node + "." + port + " carries something other than numbers");
      }
      if (learn) sizes.push_back(n);
      else if (sizes[i] != n) fail_with(node + "." + port + " changed its length while the loop was solved");
    }
    return x;
  };
  const auto write = [&](const std::vector<double>& x) {
    std::size_t at = 0;
    for (std::size_t i = 0; i < loop.torn.size(); ++i) {
      const auto& [node, port] = loop.torn[i];
      auto& out = outputs_[node];
      const auto [it, made] = out.try_emplace(port);
      if (made) ++outputs_shape_;
      if (sizes[i] == 0) it->second = x[at++];
      else it->second = toolkit::Vector(x.data() + at, x.data() + at + sizes[i]);
      at += sizes[i];
    }
  };
  const auto f = [&](const std::vector<double>& x) {  // what the loop gives back for x
    write(x);
    for (const auto& id : loop.blocks) give(id);
    return read(false);
  };
  const auto norm = [](const std::vector<double>& v) {
    double m = 0;
    for (double e : v) m = std::max(m, std::abs(e));
    return m;
  };
  // The first guess: the loop once, from last pass's values (0 on the first).
  for (const auto& id : loop.blocks) give(id);
  std::vector<double> x = read(true);
  const std::size_t n = x.size();
  // ponytail: dense Newton with a Jacobian of differences, n + 1 loop calls per iteration;
  // fine for a few torn wires, a sparse or Broyden update if loops get wide.
  for (int iteration = 0; iteration < 50; ++iteration) {
    std::vector<double> y = f(x), r(n);
    for (std::size_t i = 0; i < n; ++i) r[i] = y[i] - x[i];
    if (!std::isfinite(norm(r))) fail_with("its values grew without bound");
    // J = d(f(x) - x)/dx, one column per difference; then J dx = -r by elimination. Formed
    // even when x already fits, so a loop with many solutions (x = x) fails rather than
    // keeping whichever it started from.
    std::vector<std::vector<double>> J(n, std::vector<double>(n + 1));
    for (std::size_t j = 0; j < n; ++j) {
      const double h = 1e-7 * std::max(1.0, std::abs(x[j]));
      auto xh = x;
      xh[j] += h;
      const auto yh = f(xh);
      for (std::size_t i = 0; i < n; ++i) J[i][j] = (yh[i] - y[i]) / h - (i == j ? 1 : 0);
    }
    for (std::size_t i = 0; i < n; ++i) J[i][n] = -r[i];
    for (std::size_t c = 0; c < n; ++c) {
      std::size_t p = c;
      for (std::size_t i = c + 1; i < n; ++i)
        if (std::abs(J[i][c]) > std::abs(J[p][c])) p = i;
      if (std::abs(J[p][c]) < 1e-9) fail_with("it has no single solution (its gain around the loop is 1)");
      std::swap(J[c], J[p]);
      for (std::size_t i = 0; i < n; ++i) {
        if (i == c) continue;
        const double k = J[i][c] / J[c][c];
        for (std::size_t k2 = c; k2 <= n; ++k2) J[i][k2] -= k * J[c][k2];
      }
    }
    if (norm(r) <= 1e-10 * (1 + norm(x))) {
      write(y);
      return;
    }
    for (std::size_t i = 0; i < n; ++i) x[i] += J[i][n] / J[i][i];
  }
  fail_with("its solution didn't converge in 50 iterations");
}

std::optional<std::string> Run::cache_signature(const Node& node) const {
  if (!cache_ || !node.block || node.object || node.commented || !node.def.feedthrough || node.in_loop)
    return std::nullopt;
  if (!node.def.cacheable.value_or(node.block->stateless())) return std::nullopt;
  json params = json::object();
  for (const auto& [k, v] : node.params) params[k] = signature_value(v);
  json files = json::object();  // a file param's file may change between runs: its time and size
  for (const auto& p : node.def.params) {
    if (p.type != "file") continue;
    const auto text = node.text.find(p.id);
    if (text == node.text.end() || text->second.empty()) continue;
    std::filesystem::path path(text->second);
    if (path.is_relative()) path = spec_.catalog->dir / path;
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(path, ec);
    const auto size = ec ? 0 : std::filesystem::file_size(path, ec);
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(time.time_since_epoch()).count();
    files[p.id] = ec ? json("missing") : json{static_cast<std::int64_t>(ns), static_cast<std::uint64_t>(size)};
  }
  const auto& o = settings_.solver_options;
  const json signature = {
      {"catalog", reinterpret_cast<std::uintptr_t>(spec_.catalog)},
      {"type", node.def.type},
      {"template", node.entry && node.entry->from ? node.entry->from->name : ""},
      {"inputs", ports_json(node.def.inputs)},
      {"outputs", ports_json(node.def.outputs)},
      {"params", params},
      {"text", node.text},
      {"files", files},
      {"lanes", node.lanes ? json(*node.lanes) : json()},
      {"t", signature_value(ctx_.t)},
      {"dt", signature_value(ctx_.dt)},
      {"solver",
       {settings_.solver, signature_value(o.rtol), signature_value(o.atol), signature_value(o.min_step),
        signature_value(o.max_step), o.max_steps, o.sub_steps}},
  };
  return signature.dump();
}

Samples Run::evaluate(const std::string& id) {
  evaluated_ = true;
  auto& node = g_.nodes.at(id);
  std::optional<std::string> signature;
  toolkit::Values inputs;
  std::shared_ptr<const RunCache::Entry> hit;
  {
    const auto call = calling(id);
    signature = cache_signature(node);
    if (signature) {
      inputs = inputs_of(node);
      hit = cache_->find(id, *signature, inputs, live_variables_);
    }
  }
  if (hit) {  // what it gave last time, through the pass like any block (its instrument shows it)
    node.block = std::make_unique<Reused>(hit);
    node_state(id, "cached");  // with no running before it: it isn't called
    for (const auto& [level, text] : hit->logs) log_(id, level, text);
    for (const auto& event : hit->events) {  // its metrics and monitor states, as when it ran
      if (event["type"] == "monitor.state")
        monitor_said_.insert_or_assign(id + "\n" + event.value("port", std::string{}),
                                       event["state"].get<std::string>());
      emit_(event);
    }
    ++reused_;
    return pass_over({id});
  }
  node_state(id, "running");
  if (signature) recording_ = Recording{.node = id, .variables = {}, .logs = {}, .events = {}, .set_variable = false};
  Samples samples;
  try {
    samples = pass_over({id});
  } catch (...) {
    recording_.reset();  // a block that failed keeps what it had (a result for other inputs)
    throw;
  }
  const auto recorded = std::exchange(recording_, std::nullopt);
  // Kept unless it did more than give outputs (set a variable), or the run was cancelled before
  // it was done: a block cut short may have given less than its result.
  if (recorded && recorded->set_variable) {
    cache_->erase(id);
  } else if (recorded && !stop_.stop_requested()) {
    cache_->store(id, {.signature = std::move(*signature),
                       .inputs = std::move(inputs),
                       .variables = recorded->variables,
                       .outputs = outputs_[id],
                       .entities = node.block->entities(),
                       .logs = recorded->logs,
                       .events = recorded->events});
  }
  node_state(id, "done");
  return samples;
}

void Run::store_step_outputs() {
  for (auto& [id, node] : g_.nodes)
    if (node.step) store_step_outputs(id);
}

void Run::store_step_outputs(const std::string& id) {
  const auto call = calling(id);
  if (auto values = g_.nodes.at(id).step->outputs(); !values.empty()) {
    validate_vector_outputs(g_.nodes.at(id), values);
    set_outputs(outputs_[id], std::move(values));
  }
}

void Run::take_due_events() {
  taken_at_start_.clear();
  if (whole_steps_ || g_.has_steps || !continuous_blocks_) return;
  // Into `need`, what gives `node` its inputs; false where one of them can't give its outputs before the first pass, or
  // is `asking` itself: a loop through it runs as it always did.
  const auto gives = [&](const auto& self, const Node& node, const Node& asking, std::set<const Node*>& need,
                         bool feedthrough_only = false) -> bool {
    for (const auto& [to, from] : g_.wires) {
      if (to.first != node.id) continue;
      if (feedthrough_only && node.model) {
        const auto& inputs = node.def.inputs;
        const auto it = std::ranges::find(inputs, to.second, &toolkit::PortDef::id);
        if (it != inputs.end() && !node.model->feedthrough_from(static_cast<std::size_t>(it - inputs.begin())))
          continue;
      }
      Node& source = g_.nodes.at(from.first);
      if (&source == &asking || source.commented || source.in_loop) return false;
      if (need.contains(&source)) continue;
      if (source.object) {
        need.insert(&source);
        if (source.model) {
          bool any = false;
          for (std::size_t i = 0; i < source.def.inputs.size(); ++i) any = any || source.model->feedthrough_from(i);
          if (any && !self(self, source, asking, need, true)) return false;
        }
      } else if (source.block &&
                 (source.constant || std::ranges::find(continuous_nodes_, &source) != continuous_nodes_.end())) {
        need.insert(&source);
        if ((source.def.feedthrough || !source.reads_now.empty()) && !self(self, source, asking, need)) return false;
      } else {
        return false;  // a block with a sample time, or one that steps: it takes its own at the pass
      }
    }
    return true;
  };
  const auto across = [](double a, double b) { return (a < 0 && b >= 0) || (a > 0 && b <= 0); };
  const double t = ctx_.t, after = t + toolkit::same_time(t);
  for (std::size_t c = 0; c < continuous_.size(); ++c) {
    const auto& item = continuous_[c];
    if (!item.model || item.story) continue;
    // one with no events has nothing due (their number is the same on every call)
    if (item.numeric ? item.numeric->event_count() == 0
                     : item.model->events(t, item.model->x(), toolkit::Values{}).empty())
      continue;
    std::set<const Node*> need;
    const auto events_at = [&](double at) {
      if (item.numeric) {
        std::vector<double> g(item.numeric->event_count(), 0.0);
        item.numeric->events_into(at, item.model->x(), model_inputs(item), g);
        return g;
      }
      return item.model->events(at, item.model->x(), item.linked ? inputs_of(*item.linked) : toolkit::Values{});
    };
    if (item.linked && !gives(gives, *item.linked, *item.linked, need)) continue;
    {
      const Minor inside(ctx_);  // evaluated as at a solver's minor step: nothing is sampled or stepped
      for (Node* node : order_) {
        if (!need.contains(node)) continue;
        ctx_.node = node->id;
        give_outputs(*node);
      }
      ctx_.node = {};
    }
    ctx_.node = item.linked ? std::string_view(item.linked->id) : std::string_view();  // the call (#258)
    const auto before = events_at(t), soon = events_at(after);
    std::vector<std::size_t> due;
    for (std::size_t i = 0; i < before.size() && i < soon.size(); ++i)
      if (across(before[i], soon[i])) due.push_back(i);
    for (const auto which : due) {
      auto x = item.model->x();
      if (item.numeric) item.numeric->take_event(which, t, x, model_inputs(item));
      else item.model->on_event(which, t, x, item.linked ? inputs_of(*item.linked) : toolkit::Values{});
      item.model->set_x(x);
    }
    if (!due.empty()) {
      const auto side = events_at(after);
      for (const auto which : due)
        if (which < side.size()) taken_at_start_.push_back({{c, which}, side[which]});
    }
    ctx_.node = {};
  }
}

std::optional<std::string> Run::advance() {
  // what runs on the clock first, from this pass's outputs; then the continuous states over the step
  auto ended = advance_station();
  advance_states();
  return ended;
}

bool Run::station_ahead() const { return station_t_ > ctx_.t + 1e-9 * std::max(1.0, std::abs(ctx_.t)); }

std::optional<std::string> Run::advance_station() {
  // They step over the whole step, before advance_states finds an event in it that ends the run's sooner. Then they are
  // ahead of the run, and go on from where they are once it is past them.
  const double t = ctx_.t, dt = ctx_.dt;
  if (station_ahead()) {
    if (t + dt <= station_t_ + 1e-9 * std::max(1.0, std::abs(t))) return std::nullopt;
    ctx_.t = station_t_;
    ctx_.dt = t + dt - station_t_;
  }
  station_t_ = t + dt;
  const auto ended = step_station();
  ctx_.t = t;
  ctx_.dt = dt;
  return ended;
}

std::optional<std::string> Run::step_station() {
  for (auto& item : objects_) {
    if (std::ranges::any_of(continuous_, [&](const Continuous& c) { return c.model == item.instance.get(); })) continue;
    ctx_.node = item.id;  // the call (#258: no guard per call)
    auto linked = g_.nodes.find(item.id);
    const bool passive = linked != g_.nodes.end() && linked->second.commented && linked->second.comment_mode == "out";
    item.instance->step(ctx_, linked != g_.nodes.end() && linked->second.object && !passive ? inputs_of(linked->second)
                                                                                            : toolkit::Values{});
    ctx_.node = {};
    // a Model the run would integrate steps itself here (a Step flow), on a solver all the same
    if (const auto* model = dynamic_cast<const toolkit::Model*>(item.instance.get()); model && model->follows_run())
      if (first_unbounded(model->x()) < model->x().size()) {
        const Origin from = origin_of(item.id, model->x());
        throw Unbounded(from.node, stopped_at(from, ctx_.t + ctx_.dt));
      }
  }
  return state_ ? state_->step(ctx_) : std::nullopt;
}

void Run::advance_states() {
  const double t0 = ctx_.t;
  // the run's end: its state stays there, never a solver step past it (#114)
  // (what steps itself took its last update above, as Simulink's discrete states at the final time do)
  if (settings_.duration > 0 && t0 >= settings_.duration - toolkit::same_time(settings_.duration)) {
    // the continuous part evaluated once at the stop time, no step: what a Model works out in derivatives() (a
    // room's ambient temperature) and the continuous blocks' outputs are the stop time's in the final log and scene,
    // as Simulink computes its outputs at the final time; before #156 the step past the end did it
    if (!continuous_.empty()) {
      toolkit::solve::State x;
      states_into(x);
      check_states(x, t0);
      toolkit::solve::State dx(x.size(), 0.0);
      derivatives_into(t0, x, dx);
      put_states(x);
      ctx_.t = t0;
    }
    ctx_.dt = 0;
    states_t_ = t0;
    return;
  }
  for (const Node* n : lane_states_)  // stepped in the pass, over this step: to its end
    if (const auto x = n->block->state(); first_unbounded(x) < x.size()) {
      const Origin from = origin_of(n->id, x);
      throw Unbounded(from.node, stopped_at(from, t0 + ctx_.dt));
    }
  // the step's ends, when it is logged inside (log_between) or has an event: empty while the run has no state
  auto& x0 = step_x0_;
  auto& x1 = step_x1_;
  x0.clear();
  x1.clear();
  toolkit::solve::State f0;
  // Whether the last step's end gives the event functions at this step's start (#258), asked right after the pass:
  // the solver's stages below move the continuous blocks' outputs and the Models' states (std::nullopt: not asked)
  std::optional<bool> end_holds;
  const auto rates = [this](double at, std::span<const double> s, std::span<double> dx) {
    derivatives_into(at, s, dx);
    if (first_unbounded(dx) < dx.size()) note_wild(s, dx);
  };
  // the solver's f: the run's derivatives into its arrays (#258)
  // (on a solver whose last evaluation is at the step's end, it also keeps where it evaluated: memo_minor)
  const toolkit::solve::DerivInto f =
      solver_ && solver_->evaluates_at_end()
          ? toolkit::solve::DerivInto([this, &rates](double at, std::span<const double> s, std::span<double> dx) {
              rates(at, s, dx);
              memo_minor(at, s);
            })
          : toolkit::solve::DerivInto(rates);
  // The solver over [from, from + h]. One that gives up on values that are no finite numbers (rk45, cvode, ida) ends
  // the run too, where the last of them began.
  const auto solve = [&](toolkit::solve::State& x, double from, double h) {
    try {
      solver_->step_into(x, from, h, f);
    } catch (const toolkit::solve::NotFinite&) {
      Origin origin;
      if (latest_wild_) origin = wild_.at(*latest_wild_);
      else if (past_) {  // no rate was wild at a finite state: the solver's own sum got past every number first
        origin = origin_of(state_owner(*past_), {});
        origin.nan = false;  // whatever that sum left there
      } else throw;
      ctx_.t = t0;
      throw Unbounded(origin.node, stopped_at(origin, from + h));
    }
  };
  if (!continuous_.empty()) {
    states_into(x1);  // the step's start, then its end once the solver took it
    check_states(x1, t0);
    // A held discrete output the continuous part reads changed at this hit: what the solver carries
    // (rk45's step, a BDF's history) was for the old one, so it starts afresh (Simulink's reset).
    const auto same = [](const std::optional<toolkit::Value>& a, const std::optional<toolkit::Value>& b) {
      if (!a || !b || a->index() != b->index()) return !a && !b;
      if (const auto* u = std::get_if<double>(&*a)) return *u == std::get<double>(*b);
      if (const auto* u = std::get_if<toolkit::Vector>(&*a)) return *u == std::get<toolkit::Vector>(*b);
      if (const auto* u = std::get_if<toolkit::Table>(&*a)) return *u == std::get<toolkit::Table>(*b);
      if (const auto* u = std::get_if<std::string>(&*a)) return *u == std::get<std::string>(*b);
      return false;  // a handle: taken as changed
    };
    bool changed = false;
    for (auto& held : held_) {
      if (held.slot) {  // a number in the run's slots (#258, E1b), absent until its source gave it
        const bool now = held.source->written;
        const double value = slots_[held.slot];
        // nan-ok: a NaN is taken for a change, as the Values compare below takes it
        if (now != held.had || (now && !(value == held.number))) changed = true;
        held.had = now;
        held.number = value;
        continue;
      }
      const auto& out = outputs_[held.from.first];
      const auto now = out.find(held.from.second);
      std::optional<toolkit::Value> value = now == out.end() ? std::nullopt : std::optional(now->second);
      if (!same(value, held.last)) {
        changed = true;
        held.last = std::move(value);
      }
    }
    if (changed) solver_->restart();
    const double t = ctx_.t;
    x0 = x1;
    if (!whole_steps_ && crossings_ && continuous_blocks_) end_holds = end_crossings_hold(t, x0);
    if (!logged_.empty()) {  // for the logging between the step's ends (log_between) alone
      f0 = derivatives(t, x0);
      put_states(x0);
    }
    // the step's end, where crossings() looks next, for a solver whose last evaluation is there
    memo_t_ = t + ctx_.dt;
    memo_valid_ = false;
    solve(x1, t, ctx_.dt);
    put_states(x1);
    ctx_.t = t;
  }
  // Zero crossings (#114): a sign change of a block's or a Model's event function inside the step ends the
  // step there, to 1e-12 s (1e-12 of the time past 1 s, up to 1e-9 s).
  auto& events = step_events_;  // (continuous_ index, its event) at the step's end
  events.clear();
  if (!whole_steps_ && crossings_ && continuous_blocks_) {
    // Watching changes nothing the run computes: a story's outputs (no pass outside it gives them again) are
    // put back after.
    std::vector<std::pair<Node*, toolkit::Values>> kept;
    for (const auto& [n, story] : story_of_node_) kept.emplace_back(const_cast<Node*>(n), *n->out);
    // the functions at the step's start: as the last step's end gave them, when that still holds (#258)
    auto& g0 = step_g0_;
    if (end_holds ? *end_holds : end_crossings_hold(t0, x0)) g0.swap(end_g_);
    else crossings(t0, x0, g0);
    end_valid_ = false;
    // a function take_due_events() took looks from the side that left it on, so that it isn't taken twice
    for (const auto& [owner, side] : taken_at_start_)
      for (std::size_t i = 0; i < g0.size() && i < crossing_owner_.size(); ++i)
        if (crossing_owner_[i] == owner) g0[i] = side;
    taken_at_start_.clear();
    if (rest_side_.size() != g0.size()) rest_side_.clear();  // a story came or went: other functions
    // a function the last event left at zero (a Model reset its state there: a ball on the floor) is on the side it
    // came from, so it crosses again when it goes back over (the ball falling once more), not when it moves off zero
    // the other way (the bounce)
    for (std::size_t i = 0; i < g0.size() && i < rest_side_.size(); ++i)
      if (rest_side_[i] != 0 && g0[i] == 0) g0[i] = rest_side_[i] * 1e-300;
    auto& g1 = step_g1_;
    crossings(t0 + ctx_.dt, x1, g1);
    const bool g1_keeps = crossing_inputs_ok_;
    const auto& owners = step_owners_;  // as the bisection's crossings() leave crossing_owner_
    step_owners_.assign(crossing_owner_.begin(), crossing_owner_.end());
    crossings_ = !g1.empty();
    const auto across = [](double a, double b) { return (a < 0 && b >= 0) || (a > 0 && b <= 0); };
    // a function whose events chatter (a ball coming to rest: ever closer bounces, a Zeno point) no longer ends
    // steps: it is taken at the end of a step it crossed in (#156 review), so the run goes on
    const auto key = [&](std::size_t i) { return owners[i].first == kNoModel ? std::pair{kNoModel, i} : owners[i]; };
    const auto cuts = [&](std::size_t i) { return !chatter_[key(i)].on; };
    const auto crossed = [&](const toolkit::solve::State& a, const toolkit::solve::State& b) {
      for (std::size_t i = 0; i < a.size() && i < b.size(); ++i)
        if (cuts(i) && across(a[i], b[i])) return true;
      return false;
    };
    rest_side_.assign(g1.size(), 0.0);
    auto& fired = step_fired_;
    fired.assign(g1.size(), false);
    const bool located = g0.size() == g1.size() && crossed(g0, g1);
    if (located) {
      const double h = ctx_.dt;
      // the state at t0 + s: integrated afresh from the step's start (events are rare; exact to the tolerances)
      const auto state_at = [&](double s) {
        if (x0.empty()) return toolkit::solve::State{};
        solver_->restart();
        auto x = x0;
        solve(x, t0, s);
        return x;
      };
      // The step ends where halving it again and again would put the first change of sign. Looking at every half
      // would take some thirty looks, so a narrow bracket is closed round the change first (nothing crossed at a,
      // something at b), and a half that falls outside it is answered without a look. For functions that change sign
      // once in the step, that is halving's answer, bit for bit.
      // (never coarser than 1e-9 s, far under the 1e-6 s that counts as chatter below, unless doubles are)
      const double end = t0 + h, spacing = std::nextafter(end, std::numeric_limits<double>::infinity()) - end;
      const double near = std::max(std::min(1e-12 * std::max(1.0, end), 1e-9), 4 * spacing);
      double a = 0, b = h;
      auto& ga = step_ga_;
      auto& gb = step_gb_;
      ga = g0;
      gb = g1;
      std::optional<bool> moved;  // the end the last look moved: true, b
      const auto look = [&](double s) {
        crossings(t0 + s, state_at(s), step_g_);
        const bool over = crossed(g0, step_g_);
        // An end that stays put two looks running has its values weakened, by how little the new ones at the other
        // end differ from those they replace (Anderson and Björck), so that the secant goes over to its side.
        if (over == moved) {
          auto& stayed = over ? ga : gb;
          const auto& replaced = over ? gb : ga;
          for (std::size_t k = 0; k < stayed.size() && k < replaced.size() && k < step_g_.size(); ++k) {
            const double less = 1 - step_g_[k] / replaced[k];
            stayed[k] *= less > 0 ? less : 0.5;
          }
        }
        moved = over;
        (over ? b : a) = s;
        (over ? gb : ga).swap(step_g_);
      };
      // The bracket closes by the secant through its ends, held near enough to the middle that a function that jumps,
      // or lies flat, never takes more than a few looks over what halving would.
      const double eps = near / 4;  // half the width it closes to
      const int most = std::ilogb(h / (2 * eps)) + 5;
      for (int i = 0; i < 100 && b - a > 2 * eps; ++i) {
        const double mid = (a + b) / 2;
        double s = b;  // of the functions that crossed by b, the first to meet zero on its secant
        for (std::size_t k = 0; k < g0.size() && k < ga.size() && k < gb.size(); ++k)
          if (cuts(k) && across(g0[k], gb[k])) s = std::min(s, a + (b - a) * (ga[k] / (ga[k] - gb[k])));
        s = std::clamp(s, a + eps, b - eps);
        const double room = eps * std::ldexp(1.0, most - i) - (b - a) / 2;
        if (std::abs(s - mid) > room) s = s < mid ? mid - room : mid + room;
        look(s > a && s < b ? s : mid);
      }
      double lo = 0, hi = h;
      for (int i = 0; i < 100 && hi - lo > near; ++i) {
        const double mid = (lo + hi) / 2;
        if (mid > a && mid < b) look(mid);
        (mid >= b ? hi : lo) = mid;
      }
      x1 = state_at(hi);
      auto& g = step_g_;
      crossings(t0 + hi, x1, g);
      for (std::size_t i = 0; i < g.size() && i < g0.size(); ++i) fired[i] = cuts(i) && across(g0[i], g[i]);
      ctx_.dt = hi;  // the step taken: to the crossing
      if (solver_) solver_->restart();
    } else if (g0.size() == g1.size()) {
      for (std::size_t i = 0; i < g1.size(); ++i)
        fired[i] = !cuts(i) && across(g0[i], g1[i]);  // chattering, at the step's end
    }
    for (std::size_t i = 0; i < fired.size(); ++i) {
      if (!fired[i]) continue;
      rest_side_[i] = g0[i] > 0 ? 1.0 : -1.0;
      if (owners[i].first != kNoModel) events.push_back(owners[i]);
      // events of one function closer than 1e-6 s, ten in a row: chattering (ever closer bounces, a state held on
      // its switching surface). However long the run has been: a periodic event stays apart by its period
      auto& c = chatter_[key(i)];
      const double at = t0 + ctx_.dt;
      c.close = at - c.last < 1e-6 ? c.close + 1 : 0;
      c.last = at;
      if (c.close >= 10 && !c.on) {
        c.on = true;
        char when[64];
        std::snprintf(when, sizeof when, "%s s", toolkit::number_text(at).c_str());
        const auto& who =
            owners[i].first == kNoModel ? std::string("a block's zero crossing")
            : continuous_[owners[i].first].linked
                ? continuous_[owners[i].first].linked->id + "'s event " + toolkit::integer_text(owners[i].second)
                : std::string("a Model's event");
        log("warn", who + " chatters at " + when +
                        " (a Zeno point: ever closer events): from here it is taken at each step's end");
      }
    }
    for (auto& [n, out] : kept) set_outputs(*n->out, std::move(out));
    // A step that ran whole with no event: its end's functions stand for the next step's start if nothing they
    // are of changes in between (end_crossings_hold)
    if (crossings_reusable_ && g1_keeps && !located && std::ranges::none_of(fired, [](bool one) { return one; })) {
      end_g_.swap(g1);
      end_inputs_.swap(crossing_inputs_);
      end_x_ = x1;
      end_epoch_ = params_epoch_;
      end_valid_ = true;
    }
  }
  if (!logged_.empty()) {
    log_between(t0, ctx_.dt, x0, f0, x1);
    ctx_.t = t0;
  }
  if (!x1.empty()) put_states(x1);
  // A Model's events: it takes them at the crossing, changing its state (a bounce)
  for (const auto& [c, which] : events) {
    auto& item = continuous_[c];
    auto x = item.model->x();
    ctx_.node = item.linked ? std::string_view(item.linked->id) : std::string_view();  // the call (#258)
    if (item.numeric) item.numeric->take_event(which, t0 + ctx_.dt, x, model_inputs(item));
    else item.model->on_event(which, t0 + ctx_.dt, x, item.linked ? inputs_of(*item.linked) : toolkit::Values{});
    item.model->set_x(x);
    ctx_.node = {};
  }
  ctx_.t = t0;
  states_t_ = t0 + ctx_.dt;  // an event may have ended the step sooner
}

Run::Origin Run::origin_of(const std::string& id, std::span<const double> own) {
  const auto unbounded = [](double v) { return !std::isfinite(v); };
  const auto nan = [](double v) { return std::isnan(v); };
  std::set<const Node*> seen;
  auto node = g_.nodes.find(id);  // none: a station object no block is linked to
  while (node != g_.nodes.end() && seen.insert(&node->second).second) {
    auto from = g_.nodes.end();
    for (const auto& w : node->second.wired) {
      const auto source = g_.nodes.find(g_.wires.at({node->first, w.port->id}).first);
      const auto& out = outputs_of(source->second);
      if (const auto v = out.find(w.from_port); v != out.end() && any_number(v->second, unbounded)) {
        from = source;
        break;
      }
    }
    if (from == g_.nodes.end()) break;
    node = from;
  }
  Origin at{.node = node == g_.nodes.end() ? id : node->first};
  at.state = std::ranges::any_of(continuous_, [&](const Continuous& c) { return c.block && c.block->id == at.node; }) ||
             std::ranges::any_of(lane_states_, [&](const Node* n) { return n->id == at.node; }) ||
             std::ranges::any_of(objects_, [&](const StationItem& o) {
               const auto* model = dynamic_cast<const toolkit::Model*>(o.instance.get());
               return o.id == at.node && model && model->follows_run();
             });
  if (at.node == id && std::ranges::any_of(own, unbounded)) at.nan = std::ranges::any_of(own, nan);
  else if (node != g_.nodes.end())
    at.nan = std::ranges::any_of(outputs_of(node->second), [&](const auto& o) { return any_number(o.second, nan); });
  return at;
}

std::pair<std::string_view, std::string> Run::stopped_at(const Origin& from, double t) const {
  const std::string when = "the run stopped at " + toolkit::number_text(t) + " s.";
  const bool adaptive = own_steps(settings_.solver);
  if (from.nan && adaptive)
    return {kNotANumber, "it gave a value that isn't a number: " + when +
                             " Look at what it computes there, as a root of a negative number."};
  if (!from.state) return {kNotFinite, "its output is no longer finite: " + when};
  return {kNotFinite, "its state is no longer finite: " + when +
                          " The clock step may be too long for it: make it smaller" +
                          (adaptive ? "." : ", or choose RK45 in Run settings.")};
}

void Run::note_wild(std::span<const double> x, std::span<const double> dx) {
  // asked at a state that is itself past every number, it says nothing of where that began
  if (const auto i = first_unbounded(x); i < x.size()) {
    if (!past_) past_ = i;
    return;
  }
  latest_wild_ = first_unbounded(dx);
  // where it began is where it showed first; on a solver that tries again, where it showed last
  for (auto i = *latest_wild_; i < dx.size(); ++i)
    if (!std::isfinite(dx[i]) && (own_steps(settings_.solver) || !wild_.contains(i)))
      wild_.insert_or_assign(i, origin_of(state_owner(i), dx.subspan(i, 1)));
}

void Run::check_states(std::span<const double> x, double t) {
  if (const auto i = first_unbounded(x); i < x.size()) {
    const auto noted = wild_.find(i);
    const Origin from = noted != wild_.end() ? noted->second : origin_of(state_owner(i), x.subspan(i, 1));
    throw Unbounded(from.node, stopped_at(from, t));
  }
  wild_.clear();
  latest_wild_.reset();
  past_.reset();
}

std::string Run::state_owner(std::size_t at) const {
  for (const auto& c : continuous_) {
    if (at >= c.size) {
      at -= c.size;
      continue;
    }
    if (c.block) return c.block->id;
    return std::ranges::find_if(objects_, [&](const StationItem& o) { return o.instance.get() == c.model; })->id;
  }
  return {};
}

// Every continuous block evaluated at (t, x), then their zero crossings and the Models' events, in order;
// crossing_owner_ says whose each is.
void Run::states_into(toolkit::solve::State& x) {
  x.clear();
  for (const auto& c : continuous_) {
    if (c.model) {
      x.insert(x.end(), c.model->x().begin(), c.model->x().end());
    } else if (auto* numeric = numeric_of(*c.block)) {
      const auto at = x.size();
      x.resize(at + c.size);
      ctx_.node = c.block->id;  // the call: a state of another size than it said ends the run, naming it
      numeric->state_into(std::span<double>(x).subspan(at, c.size));
      ctx_.node = {};
    } else {
      const auto part = c.block->block->state();
      x.insert(x.end(), part.begin(), part.end());
    }
  }
}

void Run::memo_minor(double t, std::span<const double> x) {
  memo_valid_ = crossings_reusable_ && crossings_;
  // nan-ok: bits on purpose, the same point exactly
  memo_valid_ = memo_valid_ && std::bit_cast<std::uint64_t>(t) == std::bit_cast<std::uint64_t>(memo_t_);
  if (!memo_valid_) return;
  memo_x_.assign(x.begin(), x.end());
  memo_params_ = params_epoch_;
}

bool Run::at_memo(double t, std::span<const double> x) const {
  if (!memo_valid_ || memo_params_ != params_epoch_) return false;
  // nan-ok: bits on purpose, t and x the same as where the minor steps evaluated, bit for bit
  if (std::bit_cast<std::uint64_t>(t) != std::bit_cast<std::uint64_t>(memo_t_)) return false;
  return x.size() == memo_x_.size() &&
         (x.empty() || std::memcmp(x.data(), memo_x_.data(), x.size() * sizeof(double)) == 0);
}

void Run::crossings(double t, const toolkit::solve::State& x, toolkit::solve::State& g) {
  const Minor inside(ctx_);
  ctx_.t = t;
  // the minor steps' blocks already evaluated here, bit for bit (rk45's last stage, at its step's end): they hold
  const bool held = at_memo(t, x);
  if (!x.empty()) put_states(x);
  for (Node* n : held ? crossings_rest_ : continuous_nodes_) {
    if (asleep(n)) continue;
    ctx_.node = n->id;  // the call (#258: no guard per call)
    give_outputs(*n);
  }
  ctx_.node = {};
  memo_valid_ = false;  // its own evaluation, at a point of its own
  g.clear();
  crossing_owner_.clear();
  crossing_inputs_.assign(1, t);  // what the functions are of (#258): the time, then each one's inputs
  crossing_inputs_ok_ = true;
  // a story's `until`, while a path is at it: it leaves where until turns positive (#126)
  for (auto& [gid, story] : g_.stories)
    if (story.step->until() && story.step->active()) {
      g.push_back(toolkit::get_or(inputs_of(g_.nodes.at(gid)), "until") > 0 ? 1.0 : -1.0);
      crossing_owner_.emplace_back(kNoModel, 0);
      crossing_inputs_ok_ = false;
    }
  for (Node* n : continuous_nodes_)
    if (n->block && !asleep(n)) {
      if (auto* numeric = numeric_of(*n)) {  // into g, no vector made (#258)
        const auto count = numeric->zero_crossing_count();
        if (count == 0) continue;
        const auto in = numbers_in(*n);
        crossing_inputs_.insert(crossing_inputs_.end(), in.x.begin(), in.x.end());
        const auto at = g.size();
        g.resize(at + count, 0.0);
        numeric->zero_crossings_into(ctx_, in.x, std::span<double>(g).subspan(at, count));
        crossing_owner_.insert(crossing_owner_.end(), count, std::pair<std::size_t, std::size_t>{kNoModel, 0});
        continue;
      }
      for (const double v : n->block->zero_crossings(ctx_, inputs_of(*n))) {
        g.push_back(v);
        crossing_owner_.emplace_back(kNoModel, 0);
        crossing_inputs_ok_ = false;  // a Values block's: its inputs aren't kept
      }
    }
  for (std::size_t c = 0; c < continuous_.size(); ++c) {
    const auto& item = continuous_[c];
    if (!item.model) continue;
    if (item.numeric) {  // into g (#258)
      const auto count = item.numeric->event_count();
      if (count == 0) continue;
      const auto at = g.size();
      g.resize(at + count, 0.0);
      const auto u = model_inputs(item);
      crossing_inputs_.insert(crossing_inputs_.end(), u.begin(), u.end());
      crossing_inputs_.insert(crossing_inputs_.end(), item.model->x().begin(), item.model->x().end());
      item.numeric->events_into(t, item.model->x(), u, std::span<double>(g).subspan(at, count));
      for (std::size_t i = 0; i < count; ++i) crossing_owner_.emplace_back(c, i);
      continue;
    }
    const auto e = item.model->events(t, item.model->x(), item.linked ? inputs_of(*item.linked) : toolkit::Values{});
    for (std::size_t i = 0; i < e.size(); ++i) {
      g.push_back(e[i]);
      crossing_owner_.emplace_back(c, i);
    }
    if (!e.empty()) crossing_inputs_ok_ = false;  // a Values Model's: its inputs aren't kept
  }
}

// What crossings(t, ·) reads its functions' inputs from, as the run's outputs are now: without evaluating the
// continuous blocks again, so only right after a pass at t, which just did (#258).
void Run::crossing_inputs_of_owners(double t, std::vector<double>& out) {
  out.assign(1, t);
  for (Node* n : continuous_nodes_)
    if (n->block && !asleep(n))
      if (auto* numeric = numeric_of(*n); numeric && numeric->zero_crossing_count() > 0) {
        const auto in = numbers_in(*n);
        out.insert(out.end(), in.x.begin(), in.x.end());
      }
  for (const auto& item : continuous_)
    if (item.model && item.numeric && item.numeric->event_count() > 0) {
      const auto u = model_inputs(item);
      out.insert(out.end(), u.begin(), u.end());
      out.insert(out.end(), item.model->x().begin(), item.model->x().end());
    }
}

// Whether the last step's end still gives the event functions at this step's start (t, x) (#258). They are
// functions of the time, a block's inputs and state, a Model's inputs, state and discrete state (Block::
// zero_crossings, Model::events): when the time, the state, every function's inputs and the blocks' params are
// those of the last step's end, bit for bit, and no event came between (the step ended whole, with none), so are
// the functions. A pass made the inputs: the continuous blocks give at the pass what they give right after it.
bool Run::end_crossings_hold(double t, std::span<const double> x) {
  if (!end_valid_ || params_epoch_ != end_epoch_ || x.size() != end_x_.size()) return false;
  const auto same = [](std::span<const double> a, std::span<const double> b) {
    // nan-ok: bits
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(double)) == 0);
  };
  if (!same(x, end_x_)) return false;
  crossing_inputs_of_owners(t, inputs_now_);
  return same(inputs_now_, end_inputs_);
}

// To series: a recorder's samples reach the records every `every`th one it takes, the last `limit` of them only when
// the run ends. The others go on as they are, in order.
void Run::record(std::span<const Sample> samples) {
  recorded_.clear();
  for (const Sample& s : samples) {
    const int at = s.series < recording_of_.size() ? recording_of_[s.series] : -1;
    if (at < 0) {
      recorded_.push_back(s);
      continue;
    }
    RecordedSeries& r = recordings_[static_cast<std::size_t>(at)];
    if (r.seen++ % r.what.every != 0) continue;
    const double* number = std::get_if<double>(&s.v);
    const auto* vector = std::get_if<std::vector<double>>(&s.v);
    if (!number && !vector) continue;  // nothing else reaches a recorder
    const auto values = number ? std::span<const double>(number, 1) : std::span<const double>(*vector);
    if (r.width == 0 && !values.empty()) start_recording(r, values.size(), number != nullptr);
    if (values.size() != r.width || values.empty())
      throw GraphError(r.node->id, r.node->id + ": To series records one width: " + toolkit::integer_text(r.width) +
                                       " values, then " + toolkit::integer_text(values.size()));
    r.last.assign(values.begin(), values.end());
    r.last_t = s.t;
    r.unsaid = true;
    if (r.what.limit == 0) {
      recorded_.push_back(s);
    } else {
      const std::size_t slot = r.count % r.what.limit;
      r.times[slot] = s.t;
      std::ranges::copy(values, r.values.begin() + static_cast<std::ptrdiff_t>(slot * r.width));
    }
    ++r.count;
    say_recording(r, false);
  }
  if (!recorded_.empty()) records_(recorded_);
}

// A recording's first sample: its ring taken (limit x width), and what the results call it
void Run::start_recording(RecordedSeries& r, std::size_t width, bool scalar) {
  constexpr std::size_t kMostKept = std::size_t{1} << 22;  // values held for a limit: 32 MiB
  const Node& node = *r.node;
  if (r.what.limit > 0 && r.what.limit > kMostKept / width)
    throw GraphError(node.id, node.id + ": keeping the last " + toolkit::integer_text(r.what.limit) + " samples of " +
                                  toolkit::integer_text(width) + " values is more than a run holds (" +
                                  toolkit::integer_text(kMostKept) + " values): lower the limit");
  r.width = width;
  r.scalar = scalar;
  r.times.resize(r.what.limit);
  r.values.resize(r.what.limit * width);
  const toolkit::PortDef* from = node.sources.empty() ? nullptr : node.sources.front();
  json msg = {{"type", "run.recorded"},
              {"run", id_},
              {"node", node.id},
              {"name", r.what.name},
              {"interpolation", r.what.interpolation == "hold" ? "hold" : "linear"}};
  const std::string unit = !r.what.unit.empty() ? r.what.unit : from ? from->unit : std::string();
  if (!unit.empty()) msg["unit"] = unit;
  if (!scalar) {
    msg["shape"] = r.rows ? json::array({r.rows, width / r.rows}) : json::array({width});
    if (!r.rows && from && from->components.size() == width) {
      json labels = json::array();
      for (const auto& c : from->components) labels.push_back(c.id);
      msg["labels"] = std::move(labels);
    }
  }
  if (!r.what.file.empty()) msg["file"] = r.what.file;
  emit_(msg);
}

// What the Board's tile shows, not recorded: the samples kept and the last, at most ~20 a second
void Run::say_recording(RecordedSeries& r, bool now) {
  const auto at = std::chrono::steady_clock::now();
  if (!now && at - r.said < std::chrono::milliseconds(50)) return;
  r.said = at;
  r.unsaid = false;
  json msg = {{"type", "series.state"},
              {"run", id_},
              {"node", r.node->id},
              {"name", r.what.name},
              {"kept", r.what.limit > 0 ? std::min(r.count, r.what.limit) : r.count},
              {"t", r.last_t}};
  if (r.scalar) msg["v"] = r.last.front();
  else msg["v"] = r.last;
  emit_(msg);
}

// The run is over, however it ended: the samples kept for a limit reach the records, in time order
void Run::end_recordings() {
  struct Slot {
    double t;
    std::size_t recording, slot;
  };
  std::vector<Slot> slots;
  for (std::size_t i = 0; i < recordings_.size(); ++i) {
    const RecordedSeries& r = recordings_[i];
    if (r.what.limit == 0 || r.width == 0) continue;
    for (std::size_t k = r.count - std::min(r.count, r.what.limit); k < r.count; ++k)
      slots.push_back({r.times[k % r.what.limit], i, k % r.what.limit});
  }
  std::ranges::stable_sort(slots, {}, &Slot::t);
  recorded_.clear();
  for (const Slot& h : slots) {
    const RecordedSeries& r = recordings_[h.recording];
    Sample s{.node = r.node->id, .port = {}, .t = h.t, .series = r.node->series};
    const auto first = r.values.begin() + static_cast<std::ptrdiff_t>(h.slot * r.width);
    if (r.scalar) s.v = *first;
    else s.v = std::vector<double>(first, first + static_cast<std::ptrdiff_t>(r.width));
    recorded_.push_back(std::move(s));
  }
  if (!recorded_.empty()) records_(recorded_);
  for (auto& r : recordings_)
    if (r.unsaid) say_recording(r, true);
  recordings_.clear();
  recording_of_.clear();
}

void Run::frame(const Samples& samples, std::optional<double> progress) {
  emit_samples(samples);
  if (measuring_)
    while (const auto news = measuring_->news()) emit_(*news);
  for (const auto& [node, list] : story_samples_) emit_samples(list);
  story_samples_.clear();
  // what the objects, the domain and the blocks draw, as JSON only when there is any (#258): most flows draw nothing
  frame_entities_.clear();
  entities_of(objects_, frame_entities_);
  if (state_)
    for (auto& e : state_->patch()) frame_entities_.push_back(std::move(e));
  for (const auto& [id, node] : g_.nodes)  // as blocks() lists them
    if (node.block && !(node.commented && node.comment_mode == "out"))
      for (auto& e : node.block->entities()) frame_entities_.push_back(std::move(e));
  if (!frame_entities_.empty()) {  // no JSON made when nothing draws (#258, E1b)
    json patch = json::array();
    for (const auto& e : frame_entities_) patch.push_back(entity_json(e));
    patch = changed(std::move(patch));
    // the state after advance(): the end of the step just taken, not its start (an adaptive step is long)
    if (!patch.empty()) emit_({{"type", "scene.patch"}, {"t", sample_time(ctx_.t + ctx_.dt)}, {"entities", patch}});
  }
  // A run as fast as it can makes thousands of frames a second: a message each cost up to 7% of a small flow's run,
  // and no one sees a bar (or the run notch's clock, at a tenth of a second in a minute's run) move by less than a
  // thousandth (#258). A run in real time sends every frame's, as it always has.
  constexpr double kVisible = 1e-3;
  if (progress && (settings_.real_time || *progress >= 1 || *progress - progress_framed_ >= kVisible)) {
    emit_({{"type", "run.progress"}, {"run", id_}, {"fraction", *progress}});
    progress_framed_ = *progress;
  }
  if (settings_.real_time) {
    take_speed();
    pace();
  }
}

// A patch of what changed since the scene or the last patch, field by field (#126): a mesh that only
// moves sends its pos and rot, not its vertices, every frame. A field an entity dropped goes back to its
// default (entity_json leaves out a zero rot, a unit scale). `patch` holds whole entities (entity_json of
// each, what objects, the domain's patch() and blocks give): a field it lacks is a default, never "unchanged".
json Run::changed(json patch) {
  static const json defaults = {{"rot", {0, 0, 0}}, {"scale", {1, 1, 1}}, {"range", {0, 0}}};
  json out = json::array();
  for (auto& e : patch) {
    const std::string id = e.value("id", "");
    auto [last, fresh] = shown_.try_emplace(id, json());
    if (fresh) {
      last->second = e;
      out.push_back(std::move(e));
      continue;
    }
    json delta = {{"id", id}};
    for (const auto& [key, value] : e.items())
      if (key != "id" && (!last->second.contains(key) || last->second[key] != value)) delta[key] = value;
    for (const auto& [key, value] : last->second.items())
      if (!e.contains(key) && defaults.contains(key) && value != defaults[key]) delta[key] = defaults[key];
    if (delta.size() == 1) continue;
    last->second = std::move(e);
    out.push_back(std::move(delta));
  }
  return out;
}

void Run::take_speed() {
  if (!speed_now_) return;
  const auto next = speed_now_();
  if (!next) return;
  const auto now = std::chrono::steady_clock::now();
  // Re-anchor at now, at the run time the wall clock has reached at the old speed: a run ahead
  // of the wall clock (mid-wait) waits out the rest at the new speed, and one behind it (or at
  // max speed) goes on from where it is, its lag forgiven.
  double at = ctx_.t;
  if (paced_ && settings_.speed > 0)
    at = std::min(ctx_.t, pace_t_ + std::chrono::duration<double>(now - pace_wall_).count() * settings_.speed);
  pace_t_ = at;
  pace_wall_ = now;
  paced_ = true;
  settings_.speed = *next;
  emit_({{"type", "run.speed"}, {"run", id_}, {"speed", *next}});
}

void Run::pace() {
  using clock = std::chrono::steady_clock;
  if (!paced_) {  // an executor that drives frames without go()
    pace_wall_ = clock::now();
    pace_t_ = 0;
    paced_ = true;
  }
  for (bool first = true;; first = false) {
    if (settings_.speed <= 0) return;  // as fast as it can
    const auto now = clock::now();
    // Clamp the wait to an hour before the cast: a tiny speed would otherwise overflow the
    // clock's int64 nanoseconds. The 20 ms slices re-evaluate it, so the run still stalls there.
    const double wait_s = std::min((ctx_.t - pace_t_) / settings_.speed, 3600.0);
    const auto due = pace_wall_ + std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(wait_s));
    if (due <= now) {
      const auto lag = std::chrono::duration<double>(now - due).count();
      if (first && lag > 0.2 && (now - last_lag_warn_ > std::chrono::seconds(2))) {
        last_lag_warn_ = now;
        char buf[96];
        // nan-ok: a steady clock's duration
        std::snprintf(buf, sizeof buf, "computation delay: behind real-time by %.2f s", lag);
        log("warn", buf);
      }
      return;
    }
    if (stop_.stop_requested()) return;
    // A short wait at a time, so a new speed (max, say) takes at once, not after this frame's wait.
    std::this_thread::sleep_for(std::min<clock::duration>(due - now, std::chrono::milliseconds(20)));
    take_speed();
  }
}

json Run::scene(bool with_blocks) const {
  return scene_message(objects_, state_.get(), spec_.view,
                       with_blocks ? blocks() : std::vector<const toolkit::Block*>{});
}

std::vector<const toolkit::Block*> Run::blocks() const {
  std::vector<const toolkit::Block*> out;
  for (const auto& [id, node] : g_.nodes)
    if (node.block && !(node.commented && node.comment_mode == "out")) out.push_back(node.block.get());
  return out;
}

json scene_message(const StationObjects& station, const toolkit::DomainState* state, const json& view,
                   const std::vector<const toolkit::Block*>& blocks) {
  json entities = scene_of(station);
  if (state)
    for (const auto& e : entities_json(state->entities())) entities.push_back(e);
  for (const auto& e : scene_of_blocks(blocks)) entities.push_back(e);
  json msg = {{"type", "scene"}, {"entities", entities}};
  if (!view.is_null()) msg["view"] = view;
  return msg;
}

RunSettings with_overrides(RunSettings base, const json& settings) {
  if (settings.is_null()) return base;
  if (!settings.is_object()) throw std::invalid_argument("run settings must be an object");
  auto number = [&](const char* key, double& into, bool zero_ok) {
    if (!settings.contains(key)) return;
    const auto& v = settings.at(key);
    if (!v.is_number() || !std::isfinite(v.get<double>()) || v.get<double>() < 0 || (!zero_ok && v.get<double>() == 0))
      throw std::invalid_argument(std::string("run setting ") + key +
                                  (zero_ok ? " must be 0 or more" : " must be more than 0"));
    into = v.get<double>();
  };
  number("duration", base.duration, true);
  number("dt", base.dt, false);
  number("speed", base.speed, true);
  number("output_step", base.output_step, true);
  if (settings.contains("refine")) {
    const auto& v = settings.at("refine");
    if (!v.is_number_integer() || v.get<long long>() < 1 || v.get<long long>() > 1000)
      throw std::invalid_argument("run setting refine must be a whole number, 1 to 1000");
    base.refine = v.get<int>();
  }
  if (settings.contains("on")) {
    const auto& v = settings.at("on");
    if (!v.is_string() || !toolkit::is_target_id(v.get<std::string>()))
      throw std::invalid_argument("run setting on must be \"<package>/<target>\"");
    base.on = v.get<std::string>();
  }
  if (settings.contains("port")) {
    const auto& v = settings.at("port");
    if (!v.is_string() || v.get<std::string>().empty()) throw std::invalid_argument("run setting port must be a port");
    base.port = v.get<std::string>();
  }
  if (settings.contains("late")) {
    const auto& v = settings.at("late");
    if (v != "count" && v != "stop") throw std::invalid_argument("run setting late must be \"count\" or \"stop\"");
    base.stop_when_late = v == "stop";
  }
  if (settings.contains("keep")) {
    if (!settings.at("keep").is_boolean()) throw std::invalid_argument("run setting keep must be true or false");
    base.keep = settings.at("keep").get<bool>();
  }
  if (settings.contains("behind")) {
    if (settings.at("behind") != "real") throw std::invalid_argument("run setting behind must be \"real\"");
    base.behind = "real";
  }
  if (settings.contains("emulated")) {
    if (!settings.at("emulated").is_boolean())
      throw std::invalid_argument("run setting emulated must be true or false");
    base.emulated = settings.at("emulated").get<bool>();
  }
  if (settings.contains("solver")) {
    if (!settings.at("solver").is_string()) throw std::invalid_argument("run setting solver must be a string");
    const std::string s = settings.at("solver").get<std::string>();
    const auto& valid = toolkit::solve::names();
    if (std::find(valid.begin(), valid.end(), s) == valid.end()) {
      std::string list;
      for (const auto& name : valid) list += (list.empty() ? "" : ", ") + name;
      throw std::invalid_argument("unknown solver \"" + s + "\" (expected one of: " + list + ")");
    }
    base.solver = s;
  }
  if (settings.contains("solver_options")) {
    const auto& o = settings.at("solver_options");
    if (!o.is_object()) throw std::invalid_argument("run setting solver_options must be an object");
    auto& into = base.solver_options;
    for (const auto& [key, v] : o.items()) {
      const bool whole = key == "max_steps" || key == "sub_steps";
      if (!v.is_number() || (whole && !v.is_number_integer()))
        throw std::invalid_argument("solver option " + key + " must be " + (whole ? "a whole number" : "a number"));
      if (key == "rtol") into.rtol = v.get<double>();
      else if (key == "atol") into.atol = v.get<double>();
      else if (key == "min_step") into.min_step = v.get<double>();
      else if (key == "max_step") into.max_step = v.get<double>();
      else if (key == "max_steps") into.max_steps = v.get<int>();
      else if (key == "sub_steps") into.sub_steps = v.get<int>();
      else
        throw std::invalid_argument("no solver option " + key +
                                    " (rtol, atol, min_step, max_step, max_steps, sub_steps)");
    }
    toolkit::solve::check(into);
  }
  if (base.output_step > 0 && base.duration > 0 && base.duration / base.output_step > 1e7)
    throw std::invalid_argument("run settings: more than 10 million output points (duration / output_step)");
  if (base.duration > 0 && base.duration / base.dt > 1e7)
    throw std::invalid_argument("run settings: more than 10 million clock steps (duration / dt)");
  return base;
}

double checked_speed(const json& speed) {
  if (!speed.is_number() || !std::isfinite(speed.get<double>()) || speed.get<double>() < 0)
    throw std::invalid_argument("speed must be a number, 0 or more (0: as fast as it can)");
  return speed.get<double>();
}

json settings_json(const RunSettings& s) {
  json j = {{"mode", s.mode == RunSettings::Mode::Once ? "once" : "clock"},
            {"duration", s.duration},
            {"dt", s.dt},
            {"speed", s.speed},
            {"refine", s.refine},
            {"output_step", s.output_step}};
  if (!s.solver.empty()) {
    j["solver"] = s.solver;
  }
  if (!s.behind.empty()) j["behind"] = s.behind;
  if (s.emulated) j["emulated"] = true;
  j["solvers"] = toolkit::solve::names();
  const auto& o = s.solver_options;
  j["solver_options"] = {{"rtol", o.rtol},         {"atol", o.atol},           {"min_step", o.min_step},
                         {"max_step", o.max_step}, {"max_steps", o.max_steps}, {"sub_steps", o.sub_steps}};
  return j;
}

json board_formulas(const json& given, const json& resolved, const toolkit::Catalog& catalog) {
  json out = json::object();
  if (!given.is_object() || !given.contains("nodes") || !resolved.contains("nodes")) return out;
  for (const auto& node : given.at("nodes")) {
    if (!node.contains("params") || !node["params"].is_object()) continue;
    const auto id = node.value("id", std::string{});
    for (const auto& [setting, value] : node["params"].items()) {
      if (!value.is_object() || !value.contains("expr")) continue;
      for (const auto& made : resolved.at("nodes")) {
        if (made.value("id", std::string{}) != id) continue;
        const auto* entry = catalog.find(made.value("type", std::string{}));
        if (entry && !entry->def.instrument.empty()) {
          const json& number = made.at("params").at(setting);
          out[id][setting] = number.is_boolean() ? json(number.get<bool>() ? 1 : 0) : number;
        }
        break;
      }
    }
  }
  return out;
}

std::string run(const std::string& id, const json& graph, const json& station, const Station& spec, const Emit& emit,
                const KeysNow& keys, const std::stop_token& stop, const json& settings, const json& variables,
                const VariablesNow& tune, const SpeedNow& speed, RunCache* cache, const Records& records,
                std::vector<SeriesInput> series, SeriesReader read, BoardStep::Exchange board) {
  RunSettings s;
  try {
    s = with_overrides(spec.run, settings);
  } catch (const std::invalid_argument& err) {
    emit({{"type", "run.started"}, {"run", id}});
    emit(log_msg("error", err.what()));
    emit({{"type", "run.finished"}, {"run", id}, {"status", "failed"}});
    return "failed";
  }
  struct Restore {  // this thread's "auto" solvers: the run's while it runs, as they were after
    toolkit::solve::Defaults before = toolkit::solve::defaults();
    ~Restore() { toolkit::solve::set_defaults(before); }
  } restore;
  toolkit::solve::set_defaults({s.solver, s.solver_options});
  if (board) {  // the board keeps the time
    s.real_time = false;
    s.speed = 0;
  }
  Run one(id, spec, s, emit, keys, stop, tune, speed, cache, records);
  one.reads(std::move(read));
  one.behind_pins(std::move(board));
  return one.go(graph, station, variables, std::move(series));
}

namespace {
// This thread's "auto" solvers: the run's while it is made and while it steps, as they were after (as core::run).
struct SolverDefaults {
  explicit SolverDefaults(const RunSettings& s) { toolkit::solve::set_defaults({s.solver, s.solver_options}); }
  SolverDefaults(const SolverDefaults&) = delete;
  SolverDefaults& operator=(const SolverDefaults&) = delete;
  ~SolverDefaults() { toolkit::solve::set_defaults(before); }
  toolkit::solve::Defaults before = toolkit::solve::defaults();
};
}  // namespace

SteppedRun::SteppedRun(std::string id, const json& graph, const json& station, const Station& spec, Emit emit,
                       const json& settings, const json& variables, Records records, KeysNow keys, VariablesNow tune) {
  try {
    settings_ = with_overrides(spec.run, settings);
  } catch (const std::invalid_argument& err) {  // as core::run reports it
    emit({{"type", "run.started"}, {"run", id}});
    emit(log_msg("error", err.what()));
    emit({{"type", "run.finished"}, {"run", id}, {"status", "failed"}});
    status_ = "failed";
    return;
  }
  settings_.real_time = false;  // the host keeps real time
  settings_.speed = 0;
  const SolverDefaults defaults(settings_);
  run_ = std::make_unique<Run>(std::move(id), spec, settings_, std::move(emit), std::move(keys), std::stop_token{},
                               std::move(tune), nullptr, nullptr, std::move(records));
  if (!run_->start(graph, station, variables)) {
    status_ = "failed";
    return;
  }
  if (spec.executor || run_->graph().has_steps || settings_.mode != RunSettings::Mode::Clock) {
    unsupported_ = true;
    run_->log("error", spec.executor ? "this station runs its graphs its own way, which can't be taken a step at a time"
                       : run_->graph().has_steps
                           ? "a Step flow can't be taken a step at a time yet: only a run on the clock can"
                           : "a run-once can't be taken a step at a time: only a run on the clock can");
    status_ = run_->end(std::string("failed"));
    return;
  }
  try {
    steps_ = std::make_unique<ClockSteps>(*run_);
  } catch (const std::exception& err) {
    status_ = run_->end(err);
  }
}

SteppedRun::~SteppedRun() = default;

bool SteppedRun::step() {
  if (!status_.empty()) return false;
  const SolverDefaults defaults(settings_);
  try {
    if (steps_->step()) return true;
    status_ = run_->end(std::string("done"));
  } catch (const std::exception& err) {
    status_ = run_->end(err);
  }
  return false;
}

double SteppedRun::t() const { return steps_ ? steps_->t() : 0.0; }

void SteppedRun::on_pass(std::function<void(Run&)> f) {
  if (steps_) steps_->on_pass = [f = std::move(f), run = run_.get()] { f(*run); };
}

}  // namespace paperboat::core
