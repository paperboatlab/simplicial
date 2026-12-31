#pragma once

// The runtime face of a toolkit block: its definition (what the UI shows) and an
// instance (what runs in a graph). No domain code lives in the toolkit.

#include <array>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <cstdint>
#include <stop_token>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>

namespace paperboat::toolkit {

using Config =
    std::map<std::string, std::string, std::less<>>;  // text by id: set once in a descriptor, or a text param

// A vector component's optional label and unit. Components are ordered; labels are for
// people, and units are checked by position.
struct VectorComponent {
  std::string id = {};
  std::string unit = {};
};

// A port. Its type: "signal" carries a value; "step" carries control in a Step flow (the
// run passes along a step wire from one block to the next). Others ("image", …) carry
// values of that shape. A wire joins an output to an input of the same `type` ("signal", "image",
// "numbers"…), and step ports only to step ports; "any" takes (or gives) any value but a
// step. With a `unit` on both ends ("N", "m", "rad"…) they must agree; a port without one
// connects to anything of its type. A vector port may declare a fixed `dimension`, and
// optionally ordered `components` with labels and per-component units. A `broadcast`
// signal port (on an elementwise block) also joins a vector port: see BlockDef::elementwise.
//
// Lists (#24): "numbers" is a list of numbers (a Vector of any length; it joins "vector"
// ports, a vector being a list of fixed length) and "points" a list of points (a Table, one
// row per point). On a points port, `dimension` and `components` describe each point, not the
// list: [x, z] is 2 coordinates, and their units are checked by position as a vector's are.
// A list's own length is never declared. A matrix is a rectangular Table (rows of columns),
// e.g. [[1, 2], [3, 4]], carried on an ordinary signal port (`matrix = true`); the block that
// consumes one checks its shape.
struct PortDef {
  std::string id = {};
  std::string type = "signal";
  std::string unit = {};
  std::optional<std::size_t> dimension = {};
  std::vector<VectorComponent> components = {};
  bool broadcast = false;
  // A signal carrying a matrix (a rectangular Table). It is still a signal wire; this only
  // selects the matrix shape check and readout.
  bool matrix = false;
  // The id of a boolean param (a switch): the port is there only while it is on. Empty: always.
  std::string if_param = {};
  // A port that counts only in a simulation, drawn dashed, and a block with one is a block for hardware: a pin block's
  // input takes a model's signal in place of the pin, its output gives a model what goes to the pin. On this computer
  // it is a port like any other; what a board's program leaves of it is in codegen/codegen.hpp.
  bool stand_in = false;
  // A station's port that is a pin of its board, the port's id the pin ("D9"): what the pin does. An input, which the
  // board drives: "pwm_out" (a share, 0 to 1) or "digital_out" (on above a half). An output, which the board reads:
  // "analog_in" (0 to 1), "digital_in" (0 or 1) or "pullup_in" (with the pin's pull-up, as the model's level: the flow
  // is given 1 where the pin is low). "": no pin.
  std::string pin = {};
};

// Why a wire may not join output `from` to input `to`, if it may not.
std::optional<std::string> wire_mismatch(const PortDef& from, const PortDef& to);
bool is_vector_type(std::string_view type);
// "numbers" or "points": a port that carries a list (#24).
bool is_list_type(std::string_view type);
// A vector port's length, or a points port's coordinates per point, when declared.
std::optional<std::size_t> vector_dimension(const PortDef& port);

// A typed vector port. With no dimension it accepts any length; component metadata also
// fixes the length. A single `unit` applies to every component not given its own unit.
PortDef vector_port(std::string id);
PortDef vector_port(std::string id, std::size_t dimension);
PortDef vector_port(std::string id, std::vector<VectorComponent> components);

// A list-of-numbers port ("numbers", any length) and a list-of-points port ("points"). The
// points' `coordinates`, if given, fix how many each point has and label them ([x, z]).
PortDef numbers_port(std::string id, std::string unit = {});
PortDef points_port(std::string id, std::vector<VectorComponent> coordinates = {});
// A signal port carrying a matrix: a rectangular Table (rows of columns).
PortDef matrix_port(std::string id);

// A setting on a block or a station object, edited in the UI. Number types reach a block
// as numbers (default_value): "number", and "boolean" (1 or 0, a checkbox). Text types
// reach it as text (default_text, through Config): "text", "matrix" (MATLAB-style matrix
// rows such as "1 2; 3 4"), "key" (a KeyboardEvent.code, which key a Key block reads),
// "file" (a path, relative to the descriptor's folder), "enum" (one of `options`, a
// dropdown; a block also gets its index in `options` as a number, so an expression can use
// it), and "variable" (the name of a project variable, a picker in the UI; reaches a block
// as text, for Context::set_variable).
struct ParamDef {
  std::string id = {};
  double default_value = 0.0;
  std::string type = "number";
  std::string default_text = {};
  std::vector<std::string> options = {};  // an enum's choices
  std::string unit = {};                  // a number's unit ("N", "m", "rad"…), shown in the UI; "" none
  // The id of a boolean param (a switch): the UI shows this one only while it is on. Off, it keeps its value.
  std::string if_param = {};
  // A text setting that names a pin of a board: which of a target's lists holds it ("analog", "digital", "pwm" or
  // "interrupt"). The page offers that list's pins, and a program gets the text only if the list has it (Code::pin).
  // "": no pin.
  std::string pins = {};
  // A boolean setting that puts on the pull-up of the pin its block reads: on, the pin is held high and the block gives
  // 1 while it is low. A station behind the pins is told, and its reading is turned round (core::join_pins).
  bool pull_up = false;

  bool is_number() const { return type == "number" || type == "boolean"; }
  // An enum's choice by name, or -1.
  int option(std::string_view name) const {
    for (std::size_t i = 0; i < options.size(); ++i)
      if (options[i] == name) return static_cast<int>(i);
    return -1;
  }
};

// How a block is drawn: a hint, so a UI without it draws the normal card. Each key is
// optional (unset = not said): a definition inherits its parent's view and overrides single
// keys, as it does params and config.
struct View {
  // Draw the block as a small plate: a glyph, bare port dots (names on hover), the name and
  // main value in a caption. Unset: the normal card.
  std::optional<bool> compact = {};
  // The plate's glyph: a curve name ("gain", "plus", "step", "clamp", "const") or a few
  // characters drawn as text ("&", "≥1", "¬", ">").
  std::string glyph = {};
  // The caption's value, an expression of the params: "{k}", "{min}…{max}".
  std::string value = {};
  // Additive custom icon definition (§3, opaque JSON object: {w?, h?, g, ports?}); null when absent.
  nlohmann::json icon = nullptr;
  // The id of a param whose value the plate draws itself ("value"), in place of the glyph or the
  // icon, which then stand for the block where a value can't be read: a search row.
  std::string shows = {};

  bool empty() const { return !compact && glyph.empty() && value.empty() && icon.is_null() && shows.empty(); }
  // This view with `over`'s keys on top. A glyph or an icon that comes without `shows` is drawn
  // in place of the value.
  View overridden_by(const View& over) const {
    View out = *this;
    if (over.compact) out.compact = over.compact;
    if (!over.glyph.empty()) out.glyph = over.glyph;
    if (!over.value.empty()) out.value = over.value;
    if (!over.icon.is_null()) out.icon = over.icon;
    if (!over.shows.empty()) out.shows = over.shows;
    else if (!over.glyph.empty() || !over.icon.is_null()) out.shows.clear();
    return out;
  }
};

// One form of a magic block: the ports it has in that form, such as "signal" (values in
// and out) and "step" (a step on a Step flow's path). A block's `form` param picks one.
struct Form {
  std::string name = {};
  std::vector<PortDef> inputs = {};
  std::vector<PortDef> outputs = {};
  std::vector<ParamDef> params = {};  // settings of this form alone, after the block's own
  View view = {};                     // its look: its keys over the block's
};

// A block that became a form of another one: what is saved with it (a flow, a subsystem, a
// descriptor's starter or `use`) is read as that one, see with_replaced.
struct Replaced {
  std::string name = {};  // the template it was, "math/matrix_constant"
  std::string form = {};
  std::map<std::string, std::string> params = {};  // its settings that have another id now, by the old one

  // Its type in a flow: the part after the package.
  std::string type() const { return name.substr(name.find('/') + 1); }
};

// Matches the protocol's BlockDef.kind.
enum class Kind { Source, Probe, Function, Monitor };

std::string_view to_string(Kind kind);

struct BlockDef {
  std::string type = {};  // unique within a catalog, e.g. "pid" or "pid-theta"
  std::string label = {};
  Kind kind = Kind::Function;
  std::vector<PortDef> inputs = {};
  std::vector<PortDef> outputs = {};
  std::vector<ParamDef> params = {};
  // A monitor's instrument on the Board: "graph", "display", "image"… Its kind is the name of a
  // component a toolkit's web/index.tsx registers (the engine knows no instrument by name).
  std::string instrument = {};
  // How the run samples this monitor for its instrument. A vector input is sent as one sample (a
  // readout or a scope shows all its components) rather than, in a run-once, plotted by index.
  bool whole_vector = false;
  // One sample per wired input, each tagged with the input's id (the signal's `port`): a monitor
  // with several inputs (a scope's a, b…). Otherwise one sample: its step's `value` when it gives one (a number without
  // a unit: a monitor that declares `value` as an output says one), or its input `in`, or its first when none is `in`.
  bool sample_per_input = false;
  // A magic block's forms (its inputs and outputs are the first's); its `form` param picks one.
  std::vector<Form> forms = {};
  // The blocks that became a form of this one (Constant's: Boolean, Text and Matrix).
  std::vector<Replaced> replaces = {};
  // Settings it had once and has no more: what is saved with one is read without it, see with_replaced.
  std::vector<std::string> gone_params = {};
  // The id of a text param that decides the inputs: one per sign character in it ("+-+": a, b,
  // c), see parse_signs. Empty: the inputs are the definition's. Sum's `signs`.
  std::string ports_from = {};
  // The id of a text param whose expression's free names are the inputs, in order of first
  // appearance (see Expression::free_names). Empty: the inputs are the definition's. f(t)'s `f`.
  std::string inputs_from = {};
  // The id of a text param of names ("x v theta") that are the outputs, ids in that order (see
  // parse_names). Empty: the outputs are the definition's. Demux's `names`. (Mux takes its
  // inputs the same way: `ports_from = "names"`.)
  std::string outputs_from = {};
  // The id of a text param naming a series' elements (parse_series_columns) that shapes the outputs, in the unit of
  // the `unit` param: where the definition (its form) has no output, one per element; else its first output is a
  // number, a vector or a matrix as they are. From series' `columns`.
  std::string series_from = {};
  // The id of a matrix param with a row for each number of the first output: with one row that is the number it is
  // declared as, with several a list. State space's `C`.
  std::string rows_from = {};
  // The id of a text param whose text is the unit of the outputs. A Slider's `unit`.
  std::string unit_from = {};
  // The block works on numbers one at a time and the engine lifts it to vectors: its signal
  // ports also take a vector wire; scalars broadcast; with any vector in, it runs as N
  // instances ("lanes", one per element, each with its own state) and its outputs are vectors
  // of N. With only numbers in, nothing changes. Gain, Sum, Integrator, PID…
  bool elementwise = false;
  // False for a block whose outputs this step don't depend on its inputs this step (an
  // integrator, a delay): its Block gives outputs() during the pass and reads its inputs
  // after it, so a feedback loop through it is allowed (no algebraic loop).
  bool feedthrough = true;
  // One line in plain words: what the block does ("Drives an error to zero"). Shown on its
  // card in the browser. Optional.
  std::string description = {};
  // How the UI draws it (a hint; see View). A TOML definition may set `view` and keeps its
  // parent's other keys; package defaults live with the block definition.
  View view = {};
  // Whether a run that evaluates once may reuse this block's outputs from an earlier run
  // instead of calling it again, when nothing it depends on changed: its type, params,
  // text, the values on its wires and the variables it read (Context::variable). True: it
  // is a pure function of those (no clock, keys, domain state, randomness, files outside
  // its "file" params, or other side effects). False: it is always called (Random, Key).
  // Unset: as its instance says, Block::stateless(). Runs on a clock never reuse outputs.
  std::optional<bool> cacheable = {};
  // The flow types it works in (#9): "signal", "step", "state", "model" (flow_types()). Empty:
  // every one. A package sets its default in its toolkit.toml (`flows = ["signal"]`), a block
  // may set its own, and a descriptor entry overrides it (`flows = [...]`). The palette offers
  // a block only on a sheet of a type it works in, and the engine refuses it on another.
  std::vector<std::string> flows = {};
  // Someone works it during a run (a Key, a Switch: the UI's keys and clicks). A run as fast as it
  // can is over before anyone could, so a flow with one runs live, in real time (run.hpp).
  bool interactive = false;
  // Its sample time, as Simulink's (#126): "continuous" (f(t): a Sine, a Clock; evaluated at every
  // solver step, minor ones too), "constant" (a Constant: never changes during a run) or "" (from
  // what it is: continuous states make it continuous, state of its own or a clock discrete, at the
  // clock step; a pure block inherits from its inputs).
  std::string sample_time = {};
};

// The definition in form `form`, or in its first if it has none of that name: that form's
// ports, settings and look, and no forms any more. `def` itself if it has no forms.
BlockDef in_form(const BlockDef& def, std::string_view form);
// In the form that the text params `text` pick.
BlockDef in_form(const BlockDef& def, const Config& text);
// The form that a graph node's `params` (the protocol's JSON) pick; "" for a block without forms.
std::string form_of(const BlockDef& def, const nlohmann::json& params);

// The signs in `text`, one per input: '+' is +1, '-' (or '−') is −1; anything else (spaces)
// is skipped. At most 26 (inputs a–z); none at all reads as "++".
std::vector<int> parse_signs(std::string_view text);

// The names in `text`, split on spaces and commas ("x v theta", "x, v"): what a `names` param
// makes ports of. Throws std::invalid_argument on an empty list, a name used twice, one that
// isn't an identifier, one in `reserved` (the block's fixed port ids), or more than 64.
std::vector<std::string> parse_names(std::string_view text, const std::vector<std::string>& reserved = {});

// A series' elements as From series names them: "" for a number, "x v a" for a vector, "a b; c d" for a matrix (its
// rows split by ";"). `names` are row by row. Throws std::invalid_argument on a bad or repeated name, and on rows of
// different lengths.
struct SeriesColumns {
  std::vector<std::string> names = {};
  std::size_t rows = 1;
  std::size_t width() const { return names.empty() ? 1 : names.size(); }
};
SeriesColumns parse_series_columns(std::string_view text);

// Scans `text` for {placeholder} tokens, skipping escaped {{ and }}, returning unique names.
std::vector<std::string> parse_placeholders(std::string_view text);

// The definition with the inputs its `inputs_from` expression param (`text`) gives: one per
// free name in `text`, in order of first appearance, of the first input's type. `def` itself
// if it has no `inputs_from`.
BlockDef with_inputs(const BlockDef& def, std::string_view text);

// True for a block on a Step flow's path: one with a step port.
bool has_step_ports(const BlockDef& def);

// Flow types (#9): what a sheet is, and which ones a block works in (BlockDef::flows).
// The known flow types, in order: signal, step, state, model.
const std::vector<std::string>& flow_types();
bool is_flow_type(std::string_view flow);
// "Signal flow", "Step flow"…
std::string flow_label(std::string_view flow);
// `flows` in words: "Signal flow", "Signal flow or Step flow"; empty: "every flow type".
std::string flows_label(const std::vector<std::string>& flows);
// Throws std::invalid_argument naming `at` for an unknown flow type, one listed twice, or an
// empty list (leave the list out for every flow type).
void check_flows(const std::vector<std::string>& flows, const std::string& at);
// True if the block works on a sheet of type `flow` (a block with no flows works in every one).
bool works_in(const BlockDef& def, std::string_view flow);

// A station object type: a thing on the Station page (a body, a joint) whose properties
// are edited only there. A toolkit package can offer these as well as blocks. An object
// may spawn a **linked block**: a block on the Flow page tied to it (same id), through
// which a flow pushes on or reads the object. ISA-88 split: the station is the physical
// model (equipment and its parameters); the flow is the procedure that acts through the
// equipment's linked blocks and never sets its parameters.
struct ObjectDef {
  std::string type = {};                // unique among a catalog's objects, e.g. "hinge"
  std::string label = {};
  std::string role = "body";            // "body" or "joint"
  std::vector<ParamDef> props = {};     // edited on the Station page only
  std::vector<std::string> links = {};  // slots that name other objects, e.g. {"parent", "child"}
  std::optional<BlockDef> block = {};   // the linked block it spawns (its type names it), if any
  std::string description = {};         // one line: what it is; shown on its card. Optional
};

// Data the core passes along without knowing what it is: an image, a mesh, a set of
// records. Packages agree on `kind` (the opencv package uses "image"), which matches the
// ports' type. Shared and immutable, so one output can feed many inputs.
struct Handle {
  std::string kind;
  std::shared_ptr<const void> data;
  friend bool operator==(const Handle&, const Handle&) = default;  // the same record, not an equal one
};

template <class T>
Handle make_handle(std::string kind, T value) {
  return {std::move(kind), std::make_shared<const T>(std::move(value))};
}

// What a wire carries. Most blocks pass numbers; others pass a list of numbers, a table
// (a list of rows, such as points as [x, z]), text, or a handle. The port's type says which.
using Vector = std::vector<double>;
using List = Vector;  // source-compatible name for existing numeric-list values
using Table = std::vector<std::vector<double>>;
struct Value : std::variant<double, Vector, Table, std::string, Handle> {
  using variant::variant;
  // Any number is a double, so {"k", 5} works as well as {"k", 5.0}.
  template <class T>
    requires std::is_arithmetic_v<T> && (!std::is_same_v<T, double>) && (!std::is_same_v<T, bool>)
  Value(T number) : variant(static_cast<double>(number)) {}
  Value(const char* text) : variant(std::string(text)) {}

  friend bool operator==(const Value& v, double number) {
    const double* own = std::get_if<double>(&v);
    return own && *own == number;
  }
};
using Values = std::map<std::string, Value, std::less<>>;        // port or param id → value
using KeySet = std::set<std::string, std::less<>>;               // KeyboardEvent.code values

// What a person set a Board control to (a Slider or a Knob: an `input` message with a `value`) is one entry among the
// keys held, "<node>=<value>", the way a Choice's button is "<node>:<index>": no KeyboardEvent.code has a "=" in it.

// The node whose control an entry sets; "" for a key that is held.
inline std::string_view control_node(std::string_view entry) {
  const auto at = entry.rfind('=');
  return at == std::string_view::npos ? std::string_view() : entry.substr(0, at);
}

// Sets `node`'s control among `keys`, in place of what it was set to.
inline void set_control(KeySet& keys, std::string_view node, double value) {
  std::erase_if(keys, [&](const std::string& entry) { return control_node(entry) == node; });
  keys.insert(std::string(node) + "=" + nlohmann::json(value).dump());
}

// What `node`'s control is set to among `keys`.
inline std::optional<double> control_value(const KeySet& keys, std::string_view node) {
  const std::string start = std::string(node) + "=";
  for (auto it = keys.lower_bound(start); it != keys.end() && it->starts_with(start); ++it) {
    const auto value = nlohmann::json::parse(std::string_view(*it).substr(start.size()), nullptr, false);
    if (value.is_number()) return value.get<double>();
  }
  return std::nullopt;
}

// The ports its params give a block (see ports_from, outputs_from): a count of inputs
// ("inputs" = N), a template's placeholders ("template"), names ("names": one port per name,
// the vector port on the other side gets one component per name; `units` gives their units
// by position), else signs ("+-+"). Without the ports whose switch is off (PortDef::if_param).
// Throws std::invalid_argument on bad names.
BlockDef with_dynamic_ports(const BlockDef& def, const Values& params, const Config& text);

// Why a value doesn't fit a declared vector or points port, if it doesn't. Used on block inputs
// and outputs so a dynamic vector is still checked against a fixed-size port at run time, and a
// points port gets a table (or an empty list) whose points have its number of coordinates.
std::optional<std::string> vector_value_mismatch(const PortDef& port, const Value& value);
// Why a value doesn't fit a number's input, if it doesn't; `vectors`: a vector does.
std::optional<std::string> number_value_mismatch(const Value& value, bool vectors);

// Parses MATLAB-style matrix rows ("1 2; 3 4", commas, newlines, outer brackets) into a
// rectangular Table, or throws std::invalid_argument naming `what`.
Table parse_matrix_rows(std::string_view text, std::string_view what = "matrix");

class DomainState;
struct Entity;

// Where Context::log writes: the run sends it to the Console as a `log` event.
using LogFn = std::function<void(std::string_view node, std::string_view level, std::string_view text)>;
// Where Context::set_variable writes (#166): the run checks the write and applies it at the
// end of the pass. False when it refuses (unknown, not tunable, a formula, out of range).
using SetVariableFn = std::function<bool(std::string_view name, const Value& value)>;
// Told of every read through Context::variable (the value, or null for no such variable):
// how a run-once knows which variables a block's result depends on.
using VariableReadFn = std::function<void(std::string_view name, const Value* value)>;

// What a monitor says about what it watches (a Lamp: below its threshold, near it, past it):
// the protocol's `monitor.state` (#17).
enum class MonitorState { Ok, Warn, Trip };
std::string_view monitor_state_name(MonitorState state);  // "ok", "warn", "trip"

// Where Context::metric writes: the run sends a `metric` event. `x` absent: the series' next index.
using MetricFn = std::function<void(std::string_view node, std::string_view series, std::optional<double> x, double y,
                                    std::string_view unit)>;
// Where Context::monitor_state writes: the run sends `monitor.state` when it changes.
using MonitorStateFn =
    std::function<void(std::string_view node, MonitorState state, double value, std::string_view port)>;

// The keys held down, as a pointer to them; null when none. The run learns from it whether any of its blocks looked: a
// key that none did had no part in its results.
class KeysDown {
 public:
  KeysDown(const KeySet* keys = nullptr, bool* looked = nullptr) : keys_(keys), looked_(looked) {}
  operator const KeySet*() const {
    if (looked_) *looked_ = true;
    return keys_;
  }
  const KeySet* operator->() const { return *this; }

 private:
  const KeySet* keys_;
  bool* looked_;
};

// What a block sees on each step.
struct Context {
  double t = 0.0;  // run clock, s (0 in a run that evaluates once)
  double dt = 0.0;  // step size, s
  KeysDown keys_down = {};  // from the UI's `input` messages; null when none
  DomainState* state = nullptr;  // the domain's shared state for this run, if it has one
  std::string_view node = {};  // the id of the block being stepped ("" outside a block)
  const LogFn* log_fn = nullptr;  // set by the run; null in tests that don't collect logs
  // The run's variables (#36) by name, as the Variable block reads them: a number, a
  // boolean as 1 / 0, a matrix as a Table, text for the rest. Set by the run; null in tests. A tunable variable
  // (#75) may change between steps.
  const Values* variables = nullptr;
  const SetVariableFn* set_variable_fn = nullptr;  // set by the run; null in tests
  const VariableReadFn* variable_read_fn = nullptr;  // set by the run; null in tests
  const MetricFn* metric_fn = nullptr;  // set by the run; null in tests
  const MonitorStateFn* monitor_state_fn = nullptr;  // set by the run; null in tests

  // The variable called `name` now, or null.
  const Value* variable(std::string_view name) const {
    const Value* value = nullptr;
    if (variables)
      if (const auto it = variables->find(name); it != variables->end()) value = &it->second;
    if (variable_read_fn) (*variable_read_fn)(name, value);
    return value;
  }

  // Set the tunable variable `name` (#166), as an autotuner or a calibration does. A number
  // for a number or boolean variable, text for the rest. It takes effect at the end of this
  // pass: Variable blocks and bound params see it from the next one, the UI keeps it in the
  // project. Returns false (and warns in the Console) if refused: unknown, not tunable, a
  // formula, the wrong type, or outside its min / max.
  bool set_variable(std::string_view name, const Value& value) const {
    return set_variable_fn && (*set_variable_fn)(name, value);
  }

  // Write a line to the Console, tagged with the block's id: level "info", "warn" or "error".
  void log(std::string_view text, std::string_view level = "info") const {
    if (log_fn) (*log_fn)(node, level, text);
  }
  // The run's cancellation token. A long block checks it between iterations/evaluations and
  // returns early; the run then finishes as "cancelled".
  std::stop_token stop = {};
  bool stop_requested() const { return stop.stop_requested(); }
  // A point of a series that isn't on the run clock (a solver's residual against its iteration,
  // a sweep's cost against its case): the UI plots `y` against `x`. Without `x`, the point is
  // the series' next index (0, 1, 2…). `unit` is y's. A NaN or infinite point is dropped.
  void metric(std::string_view series, double y, std::string_view unit = {}) const {
    if (metric_fn) (*metric_fn)(node, series, std::nullopt, y, unit);
  }
  void metric(std::string_view series, double x, double y, std::string_view unit = {}) const {
    if (metric_fn) (*metric_fn)(node, series, x, y, unit);
  }
  // What this monitor says about its input now (a Lamp: ok, warn or trip) and the value that
  // put it there. Call it every step: the run sends `monitor.state` only when it changes (per
  // `port`, for a monitor of several inputs; "" is `in`). Every monitor starts a run at ok.
  void monitor_state(MonitorState now, double value, std::string_view port = {}) const {
    if (monitor_state_fn) (*monitor_state_fn)(node, now, value, port);
  }
  // (Last, so code that lists the fields in order still builds.) The solver is trying a point inside a step (a minor step, a zero crossing being located, a logged point):
  // a block with modes (a Relay's on or off) keeps them, changing them only at a major step (#126).
  bool minor = false;
};

// A block's linear model at an operating point (pb#370), for analyses outside the flows:
// x' = A x + B u, y = C x + D u (x[k+1] = A x + B u when `discrete`). `inputs` and `outputs`
// are its scalar signal ports, in the order of B's columns and C's rows; matrices row-major.
struct LinearModel {
  std::vector<std::string> inputs = {};
  std::vector<std::string> outputs = {};
  std::size_t states = 0;
  std::vector<double> A = {}, B = {}, C = {}, D = {};  // n×n, n×m, p×n, p×m
  bool discrete = false;
  double sample_time = 0.0;  // discrete: its period, s
};

// One instance of a block in a running graph. It owns its state (an integral, the
// previous error), so two PIDs in one graph never share anything.
class Block {
 public:
  virtual ~Block() = default;
  // Compute outputs from inputs. An unconnected input is absent from `in`. For a block
  // without feedthrough (BlockDef::feedthrough false), called after the pass to take this
  // step's inputs; what it returns is ignored, outputs() is what others read.
  virtual Values step(const Context& ctx, const Values& in) = 0;
  // A block without feedthrough: what it outputs now, from its state alone (read during
  // the pass, before its inputs are known). Unused for other blocks.
  virtual Values outputs() const { return {}; }
  // What it draws on the Station after a step (a result to show); most blocks draw nothing.
  virtual std::vector<Entity> entities() const;
  // The number param `id` changed during the run (a tunable variable it is bound to, #75):
  // take it and return true. The default returns false: the block reads its params only
  // when made, and the change waits for the next run (unless the block is stateless).
  virtual bool set_param(std::string_view /*id*/, double /*value*/) { return false; }
  // True for a block with no state of its own: its outputs depend on its inputs and the
  // clock alone. The run then takes a param change by making it again with the new params,
  // and a run-once may reuse its outputs (unless its BlockDef::cacheable says otherwise).
  virtual bool stateless() const { return false; }
  // False for an instance whose outputs this step don't depend on its inputs this step, though
  // its BlockDef::feedthrough says they may (a strictly proper transfer function): the run
  // then treats it as a block without feedthrough (outputs() during the pass, step() after),
  // so a feedback loop through it is not an algebraic loop. Asked once, when the graph is made.
  virtual bool feedthrough() const { return true; }
  // For an instance with feedthrough from some of its inputs only: their ids (a reset). The run then waits for those
  // alone, reads its outputs with outputs_for() during the pass, and steps it after: a loop through its other inputs is
  // not an algebraic loop. None (the default): feedthrough() is for all of them. Asked once, when the graph is made.
  virtual std::optional<std::vector<std::string>> feedthrough_from() const { return std::nullopt; }
  // What step() would return for `in` now, without changing its state (Simulink's output
  // function, apart from its update). The run calls it many times per pass to solve an
  // algebraic loop through a block with state, then step() once with the solution. None (the
  // default): it can't, and such a block in an algebraic loop fails the run. A stateless block
  // needn't: step() is called instead.
  virtual std::optional<Values> outputs_for(const Context& /*ctx*/, const Values& /*in*/) const { return std::nullopt; }
  // Its linear model at the operating inputs `in` (pb#370: a toolkit's linear analysis reads
  // it). The default is none: an analysis may linearize a stateless block by differences of
  // step(), and names any other block it can't.
  virtual std::optional<LinearModel> linearize(const Values& /*in*/) const { return std::nullopt; }

  // Continuous states (#108, Simulink's continuous sample time): a block in continuous form (an
  // integrator, a transfer function, a continuous PID) gives how many it has, its state now, takes
  // one, and gives its derivatives at its state for the inputs `in`. A run that integrates them with
  // the Models in one solver first calls integrated(); from then on it calls step() (or outputs(),
  // without feedthrough) at the solver's minor steps, and step() must give the outputs at its state
  // without integrating. Until then (a run-once: the run doesn't integrate it), step() integrates its
  // states itself over ctx.dt, as any discrete block.
  virtual std::size_t states() const { return 0; }
  virtual void integrated() {}
  virtual std::vector<double> state() const { return {}; }
  virtual void set_state(const std::vector<double>& /*x*/) {}
  virtual std::vector<double> derivatives(const Context& /*ctx*/, const Values& /*in*/) const { return {}; }

  // Zero crossings (#114, #126, Simulink's zero-crossing detection): signals of its inputs `in`, its state
  // and the time ctx.t (a Pulse's edges) whose sign changes where its output has a corner or a jump (Saturation: u − max, u − min; Abs: u;
  // a limited Integrator: y − upper, y − lower). A run on a solver locates a change inside a step and ends
  // the step there, so the solver never steps over the corner. None (the default): it has none. They are functions
  // of those alone: a run takes a step end's values for the next step's start when the time, the inputs, the state
  // and the params are the same there, bit for bit (#258).
  virtual std::vector<double> zero_crossings(const Context& /*ctx*/, const Values& /*in*/) const { return {}; }

  // Breakpoints (#158 review, Simulink's): the next time after `t` where its output jumps on its own, known ahead
  // (a Pulse's next edge). A run on a solver ends a step there, as at a rate's hit, so no step holds a whole pulse
  // that a crossing would miss. Infinity (the default): none. A block whose output jumps there computes it at the time
  // toolkit/breaks.hpp's Breaks gives, or a step can use the value from the wrong side of the jump.
  virtual double next_breakpoint(double /*t*/) const { return std::numeric_limits<double>::infinity(); }

  // The seed a random block draws from: the one it was given or, given none, the one it drew. The run reports it
  // (run.seeds, simplicial#465), so a results file keeps it and the flow run again with it draws the same numbers.
  // nullopt (the default): it draws nothing at random.
  virtual std::optional<std::uint64_t> seed() const { return std::nullopt; }
};

// A block whose ports are all numbers, on arrays of doubles (#258, E1): the interface for such blocks; a block with
// vector, table, text or handle ports stays on Values. Its inputs and outputs are in its instance's port order (a
// Sum's inputs as its signs make them); an unconnected input reads 0 and is not wired. The run calls the *_into forms
// directly, with no map made per call; the Values forms are adapters to them (an analysis, a block run as lanes, a
// Step flow), by the port ids its factory gave (set_ports).
struct Ports {
  std::span<const double> in;
  std::span<double> out;
  std::uint64_t wired_mask = ~std::uint64_t{0};  // bit i: input i is wired (inputs past 64: taken as wired)
  bool wired(std::size_t i) const { return i >= 64 || ((wired_mask >> i) & 1u) != 0; }
};

class NumericBlock : public Block {
 public:
  // With feedthrough: its outputs from `in`, into `out`. Without (BlockDef::feedthrough false, or feedthrough()
  // false): it takes this step's inputs, after the pass; `out` is not read.
  virtual void step_into(const Context& ctx, Ports ports) = 0;
  // Without feedthrough: its outputs now, from its state alone (Block::outputs).
  virtual void outputs_into(std::span<double> /*out*/) const {}
  // What step_into would give for `in` now, without changing its state (Block::outputs_for); false: it can't.
  virtual bool outputs_for_into(const Context& /*ctx*/, Ports /*ports*/) const { return false; }
  // Its continuous states' derivatives at its state for `in` (Block::derivatives), states() of them.
  virtual void derivatives_into(const Context& /*ctx*/, std::span<const double> /*in*/,
                                std::span<double> /*dx*/) const {}
  // Its continuous states (Block::state, set_state) on arrays, states() of them (#258, E1b): what the run's solver
  // reads and writes at every evaluation, with no vector made. The defaults adapt state() and set_state().
  virtual void state_into(std::span<double> x) const;
  virtual void set_state_from(std::span<const double> x);
  // Its zero crossings (Block::zero_crossings): zero_crossing_count() of them, the same on every call.
  virtual std::size_t zero_crossing_count() const { return 0; }
  virtual void zero_crossings_into(const Context& /*ctx*/, std::span<const double> /*in*/,
                                   std::span<double> /*g*/) const {}

  // The least inputs and outputs its code reads and writes by their place: an instance with fewer would go past them,
  // so set_ports refuses it (#328). 0, as by default: it takes what its instance has.
  virtual std::size_t inputs_read() const { return 0; }
  virtual std::size_t outputs_written() const { return 0; }

  // Its ports' ids, for the Values forms: set by whoever makes it (the engine, from the instance's BlockDef). Fewer
  // than it reads or writes: std::runtime_error.
  void set_ports(std::vector<std::string> inputs, std::vector<std::string> outputs) {
    check_ports(inputs.size(), outputs.size());
    inputs_ = std::move(inputs);
    outputs_ = std::move(outputs);
    ++ports_version_;
  }
  const std::vector<std::string>& input_ids() const { return inputs_; }
  // Counts set_ports calls: a block that maps its ports once (by name) maps them again when this changes.
  std::uint64_t ports_version() const { return ports_version_; }
  const std::vector<std::string>& output_ids() const { return outputs_; }

  // The Values forms, adapted (final: a numeric block has one implementation, the *_into one).
  Values step(const Context& ctx, const Values& in) final;
  Values outputs() const final;
  std::optional<Values> outputs_for(const Context& ctx, const Values& in) const final;
  std::vector<double> derivatives(const Context& ctx, const Values& in) const final;
  std::vector<double> zero_crossings(const Context& ctx, const Values& in) const final;

 private:
  std::vector<std::string> inputs_, outputs_;
  std::uint64_t ports_version_ = 0;
  // `in` as numbers in port order (absent or not a number: 0, as get_or reads it), and which are wired
  std::uint64_t numbers_of(const Values& in, std::vector<double>& x) const;
  Values values_of(const std::vector<double>& y) const;
  void check_ports(std::size_t inputs, std::size_t outputs) const;
};

// A NumericBlock's ports as an instance of `def` made with `params` and `text` has them (#258): its form's, a Sum's
// as its signs make them, f(t)'s as its expression names them. Any other block: nothing. Every factory calls it
// (Registry::add wraps a template's make; CatalogEntry::make; the engine with the node's own BlockDef).
void set_instance_ports(Block& block, const BlockDef& def, const Values& params, const Config& text);

// One instance of a block on a Step flow's path (a block with step ports). A path is at
// one block at a time: when it arrives, the engine calls enter(), then tick() once per
// clock step until tick() names the step output to leave by. Signal inputs (a condition)
// arrive in `in`, sampled once per clock step.
//
// A block with step outputs and no step input is a **hat**: it starts paths. The engine
// ticks an idle hat every clock step (no enter()), and when it names an output a new path
// starts there, alongside any others. Start fires once; When fires each time `cond` rises.
class Step {
 public:
  virtual ~Step() = default;
  // Its signal outputs (BlockDef outputs of a type other than "step"), such as how far it
  // is through its work. Read each time it is ticked: blocks further on the path see them
  // at once, signal blocks in the next pass, so a wire from a step's output back into it
  // is not a cycle.
  virtual Values outputs() const { return {}; }
  virtual void enter(const Context& /*ctx*/, const Values& /*in*/) {}
  // The step output to leave by, or "" to stay another clock step (a wait, a move).
  virtual std::string tick(const Context& ctx, const Values& in) = 0;
  // For a hat: whether it may still start a path. A run ends when no path is running
  // and no hat may start one.
  virtual bool may_start() const { return false; }
  // True for a block that ends the whole run when a path arrives (Stop).
  virtual bool ends_run() const { return false; }
  // For a hat: true to start its path over when it fires while that path still runs;
  // false lets the running path go on.
  virtual bool restarts() const { return false; }
  // True for a block several paths may be in at once (Join); a path reaching any other
  // block that a path is in waits.
  virtual bool shared() const { return false; }
};

// The block an elementwise def (BlockDef::elementwise) runs as on vectors: `lanes` instances
// made by `make`, each fed its element of every vector input and the whole of every scalar
// one, its outputs gathered into vectors. `lanes` 0: made on the first step, from the length
// of the vectors that arrive; a list that changes length later remakes stateless lanes and
// fails a stateful block (its states are per element). Vectors of different lengths fail,
// naming the port. A param change goes to every lane. (The engine makes these; a block never
// needs to.)
std::unique_ptr<Block> make_lanes(std::function<std::unique_ptr<Block>(const Values& params)> make, Values params,
                                  std::size_t lanes, std::vector<std::string> number_outputs = {});

// The element-wise def as it runs on vectors of `lanes` (0: a length known only at run time):
// its outputs become vector ports of that length, labelled with `components` (a vector
// input's) when they are as many.
BlockDef lifted(const BlockDef& def, std::size_t lanes, const std::vector<VectorComponent>& components = {});

// The def with `broadcast` set on its signal ports if it is elementwise (what the catalog
// sends, so a UI lets a vector wire into one), else `def`.
BlockDef with_broadcast(const BlockDef& def);

// The numbers at `id` as a vector: a vector as it is, a number as one element, else empty.
Vector as_vector(const Values& values, std::string_view id);

// The number at `id`, or `fallback` when absent or not a number (an unconnected input
// reads as 0).
inline double get_or(const Values& values, std::string_view id, double fallback = 0.0) {
  auto it = values.find(id);
  if (it == values.end()) return fallback;
  const double* number = std::get_if<double>(&it->second);
  return number ? *number : fallback;
}

// The list, table or text at `id`, or null when absent or of another kind.
template <class T>
const T* get_if(const Values& values, std::string_view id) {
  auto it = values.find(id);
  return it == values.end() ? nullptr : std::get_if<T>(&it->second);
}

inline const Vector* get_vector(const Values& values, std::string_view id) { return get_if<Vector>(values, id); }

// The object behind a handle of `kind` at `id`, or null.
template <class T>
const T* get_handle(const Values& values, std::string_view id, std::string_view kind) {
  const Handle* h = get_if<Handle>(values, id);
  return h && h->kind == kind ? static_cast<const T*>(h->data.get()) : nullptr;
}

// Text at `id` (a text param, such as a file name), or `fallback`.
inline std::string get_text(const Values& values, std::string_view id, std::string fallback = {}) {
  const std::string* text = get_if<std::string>(values, id);
  return text ? *text : fallback;
}

// Clean textual representation of any Value (used by to_text, string formatting, etc.).
std::string value_to_text(const Value& value);

}  // namespace paperboat::toolkit
