#include "paperboat/codegen/codegen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <set>
#include <stop_token>

#include "paperboat/boards/board_protocol.h"
#include "paperboat/core/board_step.hpp"
#include "paperboat/core/executor.hpp"
#include "paperboat/core/graph.hpp"
#include "paperboat/toolkit/code.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/number.hpp"
#include "paperboat/toolkit/variables.hpp"

namespace paperboat::core {
namespace {

// Names the program gives no block: C++'s words, what the program itself is called, and what math.h, stdlib.h and
// string.h define, where a macro would be replaced and a second global would not build. A board's own names, its
// library's and what that includes, are its target's to say.
// A name without a small letter (PI, TWO_PI) is put in small letters instead, as those are macros.
constexpr std::string_view kTaken =
    // C++
    "alignas alignof and and_eq asm auto bitand bitor bool break case catch char class co_await co_return co_yield "
    "compl concept const consteval constexpr constinit const_cast continue decltype default delete do double "
    "dynamic_cast else enum explicit export extern false float for friend goto if inline int long mutable namespace "
    "new noexcept not not_eq nullptr operator or or_eq private protected public register reinterpret_cast requires "
    "return short signed sizeof static static_assert static_cast struct switch template this thread_local throw true "
    "try typedef typeid typename typeof union unsigned using virtual void volatile while xor xor_eq "
    // the program
    "setup loop step blocks timer computer stopAll seconds into time sample state x dx again main simplicial "
    // math.h, stdlib.h, string.h
    "acos asin atan atan2 cbrt ceil copysign cos cosh drem erf erfc exp exp10 exp2 expm1 fabs fdim finite floor fma "
    "fmax fmin fmod frexp gamma hypot ilogb isfinite isinf isnan j0 j1 jn ldexp lgamma llrint llround log log10 log1p "
    "log2 logb lrint lround modf nan nearbyint nextafter nexttoward pow pow10 remainder remquo rint roundeven scalb "
    "scalbln scalbn signbit signgam significand sin sincos sinh sqrt tan tanh tgamma trunc y0 y1 yn "
    "acosf asinf atanf atan2f ceilf cosf coshf expf fabsf floorf fmodf hypotf log10f logf powf roundf sinf sinhf sqrtf "
    "tanf tanhf truncf "
    "atof atoi atol calloc exit free index labs malloc memcpy memset qsort rand realloc rindex srand strcat strcmp "
    "strcpy strlen strncpy strtod strtol time";

class Names {
 public:
  // `board`: the names of the target's, when the program is written for one.
  explicit Names(const std::vector<std::string>& board) {
    for (std::size_t from = 0; from < kTaken.size();) {
      const std::size_t to = std::min(kTaken.find(' ', from), kTaken.size());
      fixed_.emplace(kTaken.substr(from, to - from));
      from = to + 1;
    }
    fixed_.insert(board.begin(), board.end());
    taken_ = fixed_;
  }
  // `wanted`, or when something has it already, `wanted_2`, `wanted_3`…
  std::string take(const std::string& wanted) {
    std::string name = wanted;
    for (int i = 2; !taken_.insert(name).second; ++i) name = wanted + "_" + toolkit::integer_text(i);
    return name;
  }
  // A C++ name for a block or a port of the flow's: letters, digits and _ of its name, else "block".
  std::string of(std::string_view id) const {
    std::string out;
    bool small = false;
    for (const char c : id) {
      const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
      small = small || (c >= 'a' && c <= 'z');
      if (letter || (c >= '0' && c <= '9')) out += c;
      else if (!out.empty() && out.back() != '_') out += '_';  // never two: "__" is the compiler's
    }
    while (!out.empty() && out.back() == '_') out.pop_back();
    if (out.empty()) return "block";
    if (out.front() >= '0' && out.front() <= '9') out = "b_" + out;
    if (!small)
      for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    // stdint.h's names end in _t; DT, PROGRAM and the rest of the program's capitals can't come out of the above
    if (fixed_.contains(out) || out.ends_with("_t")) out += "_block";
    return out;
  }

 private:
  std::set<std::string, std::less<>> fixed_;  // never a block's
  std::set<std::string, std::less<>> taken_;  // and what blocks have by now
};

// Text of the flow's for a // comment: nothing that ends the line, joins the next one to it (\, or ??/ in C++11), or
// turns the direction the line is shown in.
std::string comment_text(std::string_view text) {
  std::string out;
  for (std::size_t i = 0; i < text.size();) {
    const auto c = static_cast<unsigned char>(text[i]);
    const std::size_t bytes = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    const std::string_view one = text.substr(i, bytes);
    i += bytes;
    if (bytes == 1) out += c < 0x20 || c == 0x7F || c == '\\' || c == '?' ? ' ' : static_cast<char>(c);
    else if (!one.starts_with("\xC2") && !one.starts_with("\xE2\x80") && !one.starts_with("\xE2\x81") &&
             one != "\xEF\xBB\xBF")  // C1 controls, U+2000…U+207F (separators, direction marks), the byte order mark
      out += one;
  }
  return out;
}

// What the blocks write, in the program's parts.
struct Parts {
  std::vector<std::string> values, objects, lines, after, setup;
  std::vector<std::string> counters;  // of the blocks' own sample times: a line each at a step's start
  std::vector<std::pair<std::string, std::string>> settings;  // VALUES[i]: (node, setting)
  std::vector<std::string> value_names;
  std::vector<float> value_starts;           // VALUES[i] when the program starts
  std::vector<ProgramInput> inputs;          // those of VALUES a person changes
  std::vector<ProgramPin> reads, writes;     // what travels over the line when a model is behind the pins
  std::size_t states = 0;                    // how many numbers the program's solver integrates
  std::map<std::size_t, std::string> starts;  // what each of them is at the start, where that isn't zero
  bool reads_seconds = false, reads_time = false, reads_into = false, reads_sample = false, again = false;
};

// How a block stands in a program that integrates.
struct Place {
  bool held = false;     // the run works it out at each step and holds it while the solver asks inside one
  std::string solver;    // for a block whose states move by themselves (by_samples): the solver, else empty
  std::size_t parts = 1;  // of the step, for that solver
  std::string hit;        // for a block with a sample time of its own: true at the steps it is run at, else empty
};

// A run's graph, with each output's name and what feeds each input.
struct Flow {
  const Graph& g;
  std::map<PortRef, std::string> names;     // of the program's blocks' outputs
  const toolkit::Target* board = nullptr;  // the program is for, when it is for one

  static bool out_of_run(const Node& n) { return n.commented && n.comment_mode == "out"; }
  static bool passes(const Node& n) { return n.commented && n.comment_mode == "through"; }

  // The output whose value the input `to` reads: through bypassed blocks, none from a block commented out. `stands_in`
  // is set when it gets there through a stand-in input.
  std::optional<PortRef> source(const PortRef& to, bool* stands_in = nullptr) const {
    if (stands_in && stand_in_input(to)) *stands_in = true;
    const auto wire = g.wires.find(to);
    if (wire == g.wires.end()) return std::nullopt;
    const Node& from = g.nodes.at(wire->second.first);
    if (out_of_run(from)) return std::nullopt;
    if (!passes(from)) return wire->second;
    // as Run::give_outputs: the input of the same name, "in" for "out", or the only one for the only one
    const auto has = [&](std::string_view port) {
      return std::ranges::find(from.def.inputs, port, &toolkit::PortDef::id) != from.def.inputs.end();
    };
    const std::string& port = wire->second.second;
    if (has(port)) return source({from.id, port}, stands_in);
    if (port == "out" && has("in")) return source({from.id, "in"}, stands_in);
    if (from.def.inputs.size() == 1 && from.def.outputs.size() == 1)
      return source({from.id, from.def.inputs.front().id}, stands_in);
    return std::nullopt;
  }

  bool stand_in_input(const PortRef& port) const {
    const auto node = g.nodes.find(port.first);
    if (node == g.nodes.end()) return false;
    const auto def = std::ranges::find(node->second.def.inputs, port.second, &toolkit::PortDef::id);
    return def != node->second.def.inputs.end() && def->stand_in;
  }
};

// `graph`, which `g` was made from, as a board has it: without the wires into stand-in inputs, without the blocks
// that only feed those, and without what is behind the pins (codegen.hpp). None: there is nothing to take out.
std::optional<json> without_simulation(const Graph& g, const json& graph) {
  const Flow flow{.g = g, .names = {}};
  struct Wire {
    std::string from, to;
    bool stand_in;
    std::string port;  // the output it comes from
  };
  std::vector<Wire> wires;  // as the program would have them: through bypassed blocks, none into one commented out
  std::set<std::string> fed;  // blocks with a wire from their outputs
  bool stands_in = false;
  for (const auto& [id, n] : g.nodes) {
    if (Flow::out_of_run(n) || Flow::passes(n)) continue;
    for (const auto& port : n.def.inputs) {
      bool through = false;
      if (const auto from = flow.source({id, port.id}, &through)) {
        wires.push_back({from->first, id, through, from->second});
        fed.insert(from->first);
        stands_in = stands_in || through;
      }
    }
  }
  const auto for_hardware = [](const Node& n) {
    return std::ranges::any_of(n.def.inputs, &toolkit::PortDef::stand_in) ||
           std::ranges::any_of(n.def.outputs, &toolkit::PortDef::stand_in);
  };
  const auto runs = [](const Node& n) { return !Flow::out_of_run(n) && !Flow::passes(n); };
  // With a block for hardware in the flow, the station's objects are behind the pins: the board hasn't them.
  std::set<std::string> behind;
  if (std::ranges::any_of(g.nodes, [&](const auto& at) { return runs(at.second) && for_hardware(at.second); }))
    for (const auto& [id, n] : g.nodes)
      if (n.object && runs(n)) behind.insert(id);
  if (!stands_in && behind.empty()) return std::nullopt;

  // What only the model has: what the station's blocks give on outputs that are no pins (a pin's goes into its pin
  // block's stand-in) and all that is computed from it. A monitor that reads something else too just loses that wire;
  // one that reads nothing else has nothing to show on the board, and is left out too.
  std::map<std::string, std::string> model_only;  // a block: the station's output that its value comes from
  const auto shows = [&](const std::string& id) {
    const toolkit::BlockDef& def = g.nodes.at(id).def;
    return def.kind == toolkit::Kind::Monitor && def.outputs.empty();
  };
  for (bool more = !behind.empty(); more;) {
    more = false;
    for (const Wire& w : wires) {
      if (w.stand_in || behind.contains(w.to) || shows(w.to)) continue;
      const auto through = model_only.find(w.from);
      if (behind.contains(w.from)) more = model_only.emplace(w.to, w.port).second || more;
      else if (through != model_only.end()) more = model_only.emplace(w.to, through->second).second || more;
    }
  }
  for (const auto& [id, output] : model_only) {
    const Node& n = g.nodes.at(id);
    if (std::ranges::any_of(n.def.outputs, &toolkit::PortDef::stand_in))  // a pin would be written with it
      throw ProgramError(n.of.empty() ? id : n.of, output + " is not on a pin");
  }
  std::set<std::string> blind, sees;  // monitors with a wire from the model, and with one from anything else
  for (const Wire& w : wires)
    if (shows(w.to)) (behind.contains(w.from) || model_only.contains(w.from) ? blind : sees).insert(w.to);
  for (const auto& id : sees) blind.erase(id);
  const auto only_model = [&](const std::string& id) {
    return behind.contains(id) || model_only.contains(id) || blind.contains(id);
  };

  // back along the wires until nothing more is added
  const auto grow = [&](std::set<std::string>& set, const auto& takes) {
    for (bool more = true; more;) {
      more = false;
      for (const Wire& w : wires)
        if (takes(w) && set.insert(w.from).second) more = true;
    }
  };
  std::set<std::string> kept, left;
  for (const auto& [id, n] : g.nodes) {
    if (only_model(id)) left.insert(id);
    else if (for_hardware(n) || !fed.contains(id)) kept.insert(id);
  }
  grow(kept, [&](const Wire& w) { return !w.stand_in && kept.contains(w.to) && !only_model(w.from); });
  grow(left, [&](const Wire& w) { return !kept.contains(w.from) && (w.stand_in || left.contains(w.to)); });

  json out = graph, nodes = json::array(), edges = json::array();
  for (const auto& node : graph.at("nodes"))
    if (!left.contains(node.at("id").get<std::string>())) nodes.push_back(node);
  for (const auto& edge : graph.at("edges")) {
    const PortRef to{edge.at("to")[0].get<std::string>(), edge.at("to")[1].get<std::string>()};
    if (!left.contains(edge.at("from")[0].get<std::string>()) && !left.contains(to.first) && !flow.stand_in_input(to))
      edges.push_back(edge);
  }
  out["nodes"] = std::move(nodes);
  out["edges"] = std::move(edges);
  return out;
}

// The clock step is one the board has.
void check_step(const toolkit::Target& board, double dt, bool upload) {
  const auto& step = board.step;
  const double units = dt / step.unit;
  const auto seconds = [](double s) { return toolkit::number_text(s) + " s"; };
  if (dt < step.min * (1 - 1e-9) || dt > step.max * (1 + 1e-9) || std::abs(units - std::round(units)) > 1e-6)
    throw ProgramError("", "the " + board.short_name + " takes a clock step of " + toolkit::number_text(step.min) +
                               " to " + seconds(step.max) + " in whole " + seconds(step.unit) +
                               ", and this flow's is " + seconds(dt));
  if (!upload && step.run_max < step.max && dt >= step.run_max * (1 - 1e-9))
    throw ProgramError("", "in a run the " + board.short_name + " takes a clock step under " + seconds(step.run_max) +
                               ", and this flow's is " + seconds(dt));
}

// The pin a flow's block has for setting `p`: "" for none.
std::string pin_of(const toolkit::Config& config, const toolkit::ParamDef& p) {
  const auto it = config.find(p.id);
  return it == config.end() ? p.default_text : it->second;
}

// Why the board's list for setting `p` hasn't `pin`; "" when it has.
std::string unlisted(const toolkit::Target& board, const toolkit::ParamDef& p, const std::string& pin) {
  const auto* list = board.pins.of(p.pins);
  if (list && std::ranges::find(*list, pin) != list->end()) return {};
  const std::string kind = p.pins == "digital" ? "" : (p.pins == "pwm" ? "PWM" : p.pins) + " ";
  return "the " + board.short_name + " has no " + kind + "pin " + pin;
}

// Each pin a block is put on is one the board has and can give here, and no two settings have the same one.
void check_pins(const toolkit::Target& board, const std::vector<const Node*>& blocks) {
  std::set<std::string> types;
  for (const Node* n : blocks) types.insert(n->def.type);
  std::map<std::string, std::string> used;  // a pin: the block on it
  for (const Node* n : blocks) {
    const auto [params, config] = n->entry->settings(n->params, n->text);
    const std::string& id = n->of.empty() ? n->id : n->of;  // a station's pin is said of the station's block
    for (const auto& p : n->def.params) {
      if (p.pins.empty() || (!p.if_param.empty() && toolkit::get_or(params, p.if_param) == 0)) continue;
      const auto refuse = [&](const std::string& why) { throw ProgramError(id, id + ": " + why); };
      const std::string pin = pin_of(config, p);
      if (pin.empty()) refuse("pick a pin for it");
      if (const auto why = unlisted(board, p, pin); !why.empty()) refuse(why);
      for (const auto& taken : board.pins.taken)
        if (std::ranges::find(taken.pins, pin) != taken.pins.end() && (taken.of.empty() || taken.of == p.pins) &&
            (taken.by.empty() || types.contains(taken.by)))
          refuse("pin " + pin + " isn't free: " + taken.why);
      if (const auto [other, fresh] = used.emplace(pin, id); !fresh)
        refuse(other->second == id ? "two of its settings are pin " + pin
                                   : "pin " + pin + " is used by " + other->second);
    }
  }
}

class BlockCode final : public toolkit::Code {
 public:
  // `integrates`: the program has a solver, so a line may be asked in between two steps.
  // `variables`: the run's, by name.
  BlockCode(const Node& node, const Flow& flow, Names& names, Parts& parts, const json& variables, bool integrates,
            Place place, double dt, const ProgramBoard* board)
      : node_(node),
        flow_(flow),
        names_(names),
        parts_(parts),
        variables_(variables),
        integrates_(integrates),
        place_(std::move(place)),
        dt_(dt),
        board_(board),
        first_state_(parts.states) {
    std::tie(params_, config_) = node.entry->settings(node.params, node.text);
    states_ = node.block->states();
    if (place_.solver.empty()) parts_.states += states_;
  }
  // The outputs it gave, by the port's name.
  const std::set<std::string, std::less<>>& given() const { return given_; }
  bool said_over_line() const { return said_over_line_; }

  const toolkit::Values& params() const override { return params_; }
  const toolkit::Config& config() const override { return config_; }
  std::size_t states() const override { return states_; }
  const toolkit::BlockDef& def() const override { return node_.def; }
  bool integrates() const override { return integrates_; }

  std::string in(std::string_view port) const override {
    const auto from = flow_.source({node_.id, std::string(port)});
    return from ? flow_.names.at(*from) : "0.0f";
  }
  bool wired(std::string_view port) const override { return flow_.source({node_.id, std::string(port)}).has_value(); }

  std::string value(std::string_view param) override {
    const std::string setting(param);
    auto& name = values_[setting];
    if (name.empty()) {
      name = names_.take(base() + "_" + names_.of(param));
      declare(name, setting, toolkit::get_or(params_, setting), "");
    }
    return name;
  }
  void value_out(std::string_view port, std::string_view param) override {
    const std::string setting(param);
    given_.emplace(port);
    declare(flow_.names.at({node_.id, std::string(port)}), setting, toolkit::get_or(params_, setting), comment());
  }
  void variable_out(std::string_view port, std::string_view param) override {
    const std::string setting(param);
    const auto text = config_.find(setting);
    const std::string name = text == config_.end() ? std::string() : text->second;
    if (name.empty()) throw std::invalid_argument("pick a variable: its name is empty");
    const auto found = variables_.find(name);
    if (found == variables_.end()) throw std::invalid_argument("no variable called \"" + name + "\"");
    if (!found->is_number() && !found->is_boolean())
      throw std::invalid_argument("the variable \"" + name + "\" is no number, which a program can't yet");
    const double number = found->is_boolean() ? (found->get<bool>() ? 1.0 : 0.0) : found->get<double>();
    given_.emplace(port);
    declare(flow_.names.at({node_.id, std::string(port)}), setting, number, comment());
  }
  std::string input_out(std::string_view port, bool confirmed) override {
    const std::string at(port);
    given_.emplace(at);
    const std::string& name = flow_.names.at({node_.id, at});
    const bool alone = board_ && board_->upload;
    toolkit::Values with = node_.params;
    if (alone && confirmed && board_->confirmed.contains(node_.id))
      with["initial"] = board_->confirmed.at(node_.id).get<double>();  // the block's own rule takes it, as a start
    std::shared_ptr<toolkit::Block> block = node_.entry->make(with, node_.text);
    const toolkit::KeySet nothing;
    toolkit::Context ctx;
    ctx.dt = dt_;
    ctx.node = node_.id;
    ctx.keys_down = &nothing;
    const double start = toolkit::get_or(block->step(ctx, {}), at, 0.0);
    if (alone) {
      parts_.objects.push_back("static const float " + name + " = " + toolkit::literal(start) + ";" + comment());
      return name;
    }
    declare(name, at, start, comment());
    parts_.inputs.push_back({.node = node_.id, .port = at, .value = parts_.settings.size() - 1, .block = block});
    return name;
  }
  std::size_t choice(std::string_view param) const override {
    const auto def = std::ranges::find(node_.def.params, param, &toolkit::ParamDef::id);
    const double at = toolkit::get_or(params_, param, -1);
    if (def == node_.def.params.end() || !(at >= 0 && at < static_cast<double>(def->options.size())))
      throw std::invalid_argument(std::string(param) + " is none of its choices");
    return static_cast<std::size_t>(at);
  }

  std::string pin(std::string_view param) const override {
    const auto def = std::ranges::find(node_.def.params, param, &toolkit::ParamDef::id);
    if (def == node_.def.params.end() || def->pins.empty())
      throw std::invalid_argument(std::string(param) + " is no pin");
    if (!flow_.board) throw std::invalid_argument("a pin is a board's: pick one under Runs on");
    const auto* list = flow_.board->pins.of(def->pins);
    const std::string wanted = pin_of(config_, *def);
    if (list)
      if (const auto found = std::ranges::find(*list, wanted); found != list->end()) return *found;  // the board's word
    throw std::invalid_argument(unlisted(*flow_.board, *def, wanted));
  }

  void over_line(std::string_view param, std::string_view port) override {
    const bool read = std::ranges::any_of(node_.def.outputs, [&](const toolkit::PortDef& p) { return p.id == port; });
    (read ? parts_.reads : parts_.writes).push_back({node_.id, std::string(port), pin(param)});
    said_over_line_ = true;
  }

  std::string out(std::string_view port, const std::string& expression) override {
    const std::string& name = flow_.names.at({node_.id, std::string(port)});
    std::string value = expression;
    given_.emplace(port);
    if (!place_.hit.empty() || (place_.held && integrates_)) {
      std::string when = place_.hit;
      if (integrates_) {
        when = when.empty() ? "sample" : "sample && " + when;
        parts_.reads_sample = true;
      }
      value = names_.take(name + "_held");
      parts_.objects.push_back("static float " + value + starts(port) + ";");
      parts_.lines.push_back("  if (" + when + ") " + value + " = " + expression + ";");
    }
    parts_.lines.push_back("  const float " + name + " = " + value + ";" + comment());
    return name;
  }
  std::string object(std::string_view type, const std::string& arguments) override {
    std::string name = names_.take(base() + "_state");
    parts_.objects.push_back("static " + std::string(type) + " " + name + "(" + arguments + ");");
    return name;
  }
  std::string state(std::size_t i) const override { return "x[" + toolkit::integer_text(first_state_ + i) + "]"; }
  std::string derivative(std::size_t i) const override { return "dx[" + toolkit::integer_text(first_state_ + i) + "]"; }
  void state_starts(std::size_t i, const std::string& expression) override {
    parts_.starts[first_state_ + i] = expression;
  }
  std::string again() override {
    parts_.again = true;
    return "again";
  }
  std::string by_samples(const std::string& arguments) override {
    if (place_.solver.empty()) return {};
    return "simplicial::" + place_.solver + "(" + arguments + ", DT" +
           (place_.parts > 1 ? ", " + toolkit::integer_text(place_.parts) : "") + ")";
  }
  void after(const std::string& line) override {
    if (place_.hit.empty()) return parts_.after.push_back("  " + line);
    std::string inner = line;  // its further lines, a level in with the first
    for (std::size_t at = 0; (at = inner.find('\n', at)) != std::string::npos; at += 3) inner.insert(at + 1, "  ");
    parts_.after.push_back("  if (" + place_.hit + ") {\n    " + inner + "\n  }");
  }
  void each_step(const std::string& line) override {
    parts_.counters.push_back(place_.hit.empty() ? "  " + line : "  if (" + place_.hit + ") " + line);
  }
  void setup(const std::string& line) override { parts_.setup.push_back("  " + line); }
  std::string step_time() override {
    parts_.reads_seconds = true;
    return "seconds";
  }
  std::string time() override {
    if (!integrates_) return step_time();  // nothing is asked between two steps
    parts_.reads_seconds = parts_.reads_time = true;
    return "time";
  }
  std::string into() override {
    if (!integrates_) return "0.0f";
    parts_.reads_into = true;
    return "into";
  }
  std::string sampling() override {
    if (!integrates_) return {};
    parts_.reads_sample = true;
    return "sample";
  }

 private:
  std::string base() const { return names_.of(node_.id); }
  // " = <number>" for a held output that shows something before the block's first hit, as Run::give_initial has it
  std::string starts(std::string_view port) const {
    const bool from_start =
        !node_.def.feedthrough ||
        std::ranges::find(node_.def.params, "initial", &toolkit::ParamDef::id) != node_.def.params.end();
    if (place_.hit.empty() || node_.rate_offset <= 0 || !from_start) return {};
    const double first = toolkit::get_or(node_.block->outputs(), port);
    return first == 0 ? std::string() : " = " + toolkit::literal(first);
  }
  // "  // <the block's name>" where the program's name for it isn't its own with _ for the punctuation
  std::string comment() const {
    const auto port = node_.def.outputs.empty() ? std::string() : node_.def.outputs.front().id;
    const auto name = flow_.names.find({node_.id, port});
    std::string plain = node_.id;
    std::ranges::replace(plain, '-', '_');
    return name == flow_.names.end() || name->second == plain ? std::string() : "  // " + comment_text(node_.id);
  }
  // A value of the program, `number` at the start, which a computer changes as this block's `setting`.
  void declare(const std::string& name, const std::string& setting, double number, const std::string& comment) {
    parts_.values.push_back("static float " + name + " = " + toolkit::literal(number) + ";" + comment);
    parts_.settings.emplace_back(node_.id, setting);
    parts_.value_names.push_back(name);
    parts_.value_starts.push_back(static_cast<float>(number));
  }

  const Node& node_;
  const Flow& flow_;
  Names& names_;
  Parts& parts_;
  const json& variables_;
  bool integrates_;
  Place place_;
  double dt_;
  const ProgramBoard* board_;
  std::set<std::string, std::less<>> given_;
  bool said_over_line_ = false;
  toolkit::Values params_;
  toolkit::Config config_;
  std::size_t states_ = 0, first_state_ = 0;
  std::map<std::string, std::string> values_;
};

bool is_program_block(const Node& n) { return !Flow::out_of_run(n) && !Flow::passes(n); }

// How many steps of `dt` s `t` s is, when it is a whole number of them, within the times' rounding as the run's hits.
std::optional<std::uint32_t> steps_in(double t, double dt) {
  const double k = t / dt, n = std::round(k);
  if (std::abs(k - n) < 1e-9 * std::max(1.0, k) && n <= 4e9) return static_cast<std::uint32_t>(n);
  return std::nullopt;
}

// The clock step nearest `dt` that the sample times and offsets of the flow's blocks are all whole numbers of, among
// those a person can type and `board`, if there is one, takes: 0 when there is none.
double nearest_step(const Graph& g, double dt, const ProgramBoard* board) {
  std::vector<double> times;
  std::int64_t common = 0;  // ns, what all of them are whole numbers of
  for (const auto& [id, n] : g.nodes) {
    if (!is_program_block(n) || !n.block || n.rate_period <= 0) continue;
    for (const double t : {n.rate_period, n.rate_offset}) {
      if (t > 1e9) return 0;
      times.push_back(t);
      common = std::gcd(common, static_cast<std::int64_t>(std::llround(t * 1e9)));
    }
  }
  if (common <= 0) return 0;
  const auto would_do = [&](double step) {
    if (!std::ranges::all_of(times, [&](double t) { return steps_in(t, step).has_value(); })) return false;
    try {
      if (board) check_step(board->target, step, board->upload);
    } catch (const ProgramError&) {
      return false;
    }
    return true;
  };
  const double near = std::max(1.0, std::round(static_cast<double>(common) / 1e9 / dt));
  double best = 0;
  for (const double by : {1.0, -1.0})  // the parts of `common` near dt and shorter, then the longer ones
    for (int tried = 0; tried < 10000 && near + by * tried >= 1; ++tried) {
      // as the sentence says it: one whose six digits don't hold it is no step a person can type
      const double step =
          std::strtod(toolkit::number_text(static_cast<double>(common) / ((near + by * tried) * 1e9)).c_str(), nullptr);
      if (!would_do(step)) continue;
      if (best == 0 || std::abs(step - dt) < std::abs(best - dt)) best = step;
      break;
    }
  return best;
}

// The PIDs that only samples feed, with nothing integrated behind them: each can move its own two numbers over the
// step, its inputs held (Code::by_samples). `kinds`: the run's sample times (run.sample_times).
std::set<std::string> pids_fed_by_samples(const Graph& g, const Flow& flow, const json& kinds) {
  const auto continuous = [&](const std::string& id) {
    const auto kind = kinds.find(id);
    return kind == kinds.end() || kind->value("kind", "") == "continuous";
  };
  std::multimap<std::string, std::string> feeds;  // block → what reads it, through bypassed blocks
  for (const auto& [id, n] : g.nodes)
    if (is_program_block(n))
      for (const auto& port : n.def.inputs)
        if (const auto from = flow.source({id, port.id})) feeds.emplace(from->first, id);
  std::set<std::string> out;
  for (const auto& [id, n] : g.nodes) {
    if (!is_program_block(n) || !n.block || n.block->states() == 0) continue;
    if (!n.entry->from || n.entry->from->name != "continuous/pid") continue;
    bool sampled = std::ranges::none_of(n.def.inputs, [&](const toolkit::PortDef& p) {
      const auto from = flow.source({id, p.id});
      return from && continuous(from->first);
    });
    std::set<std::string> seen;
    std::vector<std::string> next = {id};
    while (sampled && !next.empty()) {
      const std::string from = next.back();
      next.pop_back();
      for (auto [at, end] = feeds.equal_range(from); at != end; ++at) {
        const Node& to = g.nodes.at(at->second);
        if (!to.block || !continuous(to.id)) continue;  // it samples what it reads
        if (to.block->states() > 0) sampled = false;
        else if (seen.insert(to.id).second) next.push_back(to.id);
      }
    }
    if (sampled) out.insert(id);
  }
  return out;
}

std::string joined(const std::vector<std::string>& lines) {
  std::string out;
  for (const auto& line : lines) out += line + "\n";
  return out;
}

// For a model behind the pins: which pins the program reads and writes, in the order their values travel.
std::string pins_table(const std::vector<ProgramPin>& reads, const std::vector<ProgramPin>& writes) {
  if (reads.size() > sbp::MAX_PINS || writes.size() > sbp::MAX_PINS)
    throw ProgramError("", "with a model behind the pins, a flow reads at most " +
                               toolkit::integer_text(sbp::MAX_PINS) + " values from them and writes at most as many");
  std::string list;
  for (const auto* side : {&reads, &writes}) {
    list += (list.empty() ? "" : ", ") + toolkit::integer_text(side->size());
    for (const ProgramPin& p : *side) list += ", " + p.pin;
  }
  const std::size_t values = std::max<std::size_t>(reads.size() + writes.size(), 1);
  return "// The pins whose values travel to the model behind them: how many are read and which, then how many are\n"
         "// written and which. Their values stand in that order.\n"
         "extern const uint8_t simplicial_pins[] = {" +
         list + "};\nfloat simplicial_values[" + toolkit::integer_text(values) + "];\n\n";
}

// FNV-1a, 32 bits.
std::uint32_t hash(std::string_view text) {
  std::uint32_t h = 2166136261U;
  for (const char c : text) h = (h ^ static_cast<unsigned char>(c)) * 16777619U;
  return h;
}

}  // namespace

Program write_program(const Station& spec, const json& graph, const RunSettings& settings, const json& station,
                      const json& variables, std::string_view name, const ProgramBoard* board) {
  if (settings.mode != RunSettings::Mode::Clock) throw ProgramError("", "a program runs on the clock");

  // the flow as a run has it: variables resolved, blocks made, in order, and what it refuses
  std::string said, about;
  json kinds = json::object();  // each block's sample time, as the run resolves it
  const Emit emit = [&](const json& m) {
    if (m.value("type", "") == "run.sample_times") kinds = m.value("nodes", json::object());
    if (said.empty() && m.value("type", "") == "log" && m.value("level", "") == "error") {
      said = m.value("text", "");
      about = m.value("node", "");
    }
  };
  const std::stop_source stop;
  RunSettings as_run = settings;
  if (board && board->model) as_run.behind = "real";  // the program's side is the same whatever is behind its pins
  const auto started = [&](const json& flow_graph) {
    auto run = std::make_unique<Run>("program", spec, as_run, emit, [] { return toolkit::KeySet{}; }, stop.get_token());
    run->on_real_pins();  // a program's pins are the board's
    if (!run->start(flow_graph, station, variables)) throw ProgramError(about, said);
    return run;
  };
  auto run = started(graph);
  if (run->graph().has_steps) throw ProgramError("", "a Step flow can't be a program yet");
  // an upload is confirmed with the flow's own controls, those a simulation alone reads among them
  if (board && !board->confirmed.is_null()) {
    if (!board->confirmed.is_object()) throw ProgramError("", "the confirmed values aren't {block: number}");
    for (const auto& [id, value] : board->confirmed.items()) {
      const auto node = run->graph().nodes.find(id);
      const bool control = node != run->graph().nodes.end() && node->second.def.interactive &&
                           std::ranges::find(node->second.def.params, "initial", &toolkit::ParamDef::id) !=
                               node->second.def.params.end();
      if (!control) throw ProgramError("", "the flow has no control called \"" + id + "\"");
      if (!value.is_number() || !std::isfinite(value.get<double>()))
        throw ProgramError(id, id + ": its confirmed value is no number");
    }
  }
  // what only a simulation has is taken out, and the rest is made again: in its own order, with its own loops. Out of
  // the flow with the pin blocks of the station's blocks (graph.hpp): those blocks go, and their pins stay.
  auto objects = make_station(station, *spec.catalog);
  const auto pinned = with_pin_blocks(graph, *spec.catalog, objects);
  const auto board_graph = without_simulation(run->graph(), pinned ? *pinned : graph);
  if (board_graph) run = started(*board_graph);
  const Graph& g = run->graph();
  if (board) check_step(board->target, settings.dt, board->upload);

  if (!g.loops.empty()) {
    const Loop& loop = g.loops.begin()->second;
    std::string through;
    for (const auto& id : loop.blocks) through += (through.empty() ? "" : ", ") + id;
    throw ProgramError(loop.blocks.front(), "an algebraic loop (" + through + ") can't be in a program");
  }

  const json by_name = toolkit::Variables(variables).values();  // the run took them, so they hold
  Flow flow{.g = g, .names = {}, .board = board ? &board->target : nullptr};
  // the board's own names, and its pins': a program writes a pin as the target names it
  std::vector<std::string> theirs;
  if (board) {
    theirs = board->target.library.reserved;
    for (const auto* list : {&board->target.pins.analog, &board->target.pins.digital, &board->target.pins.pwm,
                             &board->target.pins.interrupt})
      theirs.insert(theirs.end(), list->begin(), list->end());
  }
  Names names(theirs);
  std::vector<const Node*> blocks, monitors;
  const std::set<std::string> own = pids_fed_by_samples(g, flow, kinds);
  std::size_t states = 0, integrated = 0;
  for (const auto& id : g.order) {
    const Node& n = g.nodes.at(id);
    if (!is_program_block(n)) continue;
    const auto refuse = [&](const std::string& why) { throw ProgramError(id, id + ": " + why); };
    if (n.object) refuse("acts on a station object, which is on this computer");
    // no ports and no code: it only shows or explains (a Note), so nothing of it runs on a board
    if (n.def.inputs.empty() && n.def.outputs.empty() && !(n.entry->from && n.entry->from->code)) continue;
    if (n.lanes) refuse("takes a vector, which a program can't yet");
    if (!n.block) {
      if (n.rate_period > 0 && (n.rate_period != settings.dt || n.rate_offset != 0))
        refuse("has a sample time of its own: a program has one, the clock step");
      monitors.push_back(&n);  // what a Scope shows stays on the computer; its input goes out to it
      continue;
    }
    if (!n.entry->from || !n.entry->from->code) refuse(n.def.label + " can't run on a board");
    if (n.rate_period > 0) {  // the program counts its steps (simplicial::Every), so it is a whole number of them
      const auto every = steps_in(n.rate_period, settings.dt), first = steps_in(n.rate_offset, settings.dt);
      if (!every || *every == 0 || !first) {
        const bool period = !every || *every == 0;
        const double step = nearest_step(g, settings.dt, board);
        refuse(std::string("has a sample ") + (period ? "time" : "offset") + " of " +
               toolkit::number_text(period ? n.rate_period : n.rate_offset, 12) + " s, which is no whole number of " +
               toolkit::number_text(settings.dt, 12) + " s steps" +
               (step > 0 ? ": a step of " + toolkit::number_text(step) + " s would do" : std::string()));
      }
    }
    // "any" is what an If or a Variable gives: a number, as all a block with code gives, or the block refuses. A list
    // (State space's x) is not given: reading it is refused below.
    if (std::ranges::any_of(n.def.outputs, [](const toolkit::PortDef& p) {
          const bool number = p.type == "signal" || p.type == "any" || p.type == "numbers";
          return !number || p.matrix;
        }))
      refuse("gives what is no number, which a program can't yet");
    for (const auto& port : n.def.outputs) {
      const std::string base = names.of(id);
      flow.names[{id, port.id}] = names.take(n.def.outputs.size() == 1 ? base : base + "_" + names.of(port.id));
    }
    states += n.block->states();
    if (!own.contains(id)) integrated += n.block->states();
    blocks.push_back(&n);
  }
  if (board) check_pins(board->target, blocks);
  const std::string& solver = settings.solver;
  if (states > 0 && solver != "euler" && solver != "rk2" && solver != "rk4")
    throw ProgramError("", "a program needs a solver with fixed steps (Euler, RK2 or RK4): " + solver + " isn't one");

  Parts parts;
  std::set<PortRef> given;
  std::map<std::pair<std::uint32_t, std::uint32_t>, std::string> counters;  // (every, first) → its name
  for (const Node* n : blocks) {
    const bool moves_itself = own.contains(n->id);
    std::string hit;
    if (n->rate_period > 0) {
      const std::uint32_t every = *steps_in(n->rate_period, settings.dt);
      const std::uint32_t first = *steps_in(n->rate_offset, settings.dt);
      if (every > 1 || first > 0) {  // else it is run at every step, as one with no sample time of its own
        auto& counter = counters[{every, first}];
        if (counter.empty()) {
          counter = names.take("every_" + toolkit::integer_text(every) +
                               (first > 0 ? "_from_" + toolkit::integer_text(first) : std::string()));
          parts.objects.push_back("static simplicial::Every " + counter + "(" + toolkit::integer_text(every) + ", " +
                                  toolkit::integer_text(first) + ");");
          parts.counters.push_back("  " + counter + ".step();");
        }
        hit = counter + ".now";
      }
    }
    const Place place{.held = n->on_clock || n->rate_period > 0 || moves_itself,
                      .solver = moves_itself ? solver : std::string(),
                      .parts = static_cast<std::size_t>(std::max<int>(settings.solver_options.sub_steps, 1)),
                      .hit = hit};
    try {
      BlockCode code(*n, flow, names, parts, by_name, integrated > 0, place, settings.dt, board);
      n->entry->from->code(code);
      const auto stands_in = [](const toolkit::PortDef& p) { return p.stand_in; };
      if (board && board->model && !code.said_over_line() &&
          (std::ranges::any_of(n->def.inputs, stands_in) || std::ranges::any_of(n->def.outputs, stands_in)))
        throw std::invalid_argument(n->def.label + " can't run with a model behind the pins");
      for (const auto& port : code.given()) given.insert({n->id, port});
    } catch (const std::exception& err) {
      throw ProgramError(n->id, n->id + ": " + err.what());
    }
  }
  // what a block gives in the simulation and not in the program (State space's x) can't be read
  for (const auto& [id, n] : g.nodes) {
    if (!is_program_block(n)) continue;
    for (const auto& port : n.def.inputs)
      if (const auto from = flow.source({id, port.id}); from && !given.contains(*from))
        throw ProgramError(id, id + ": reads " + from->first + "'s " + from->second + ", which a program can't yet");
  }

  std::vector<std::pair<std::string, std::string>> signals;
  std::string shown;  // SIGNALS' comment
  const auto show = [&](const std::string& value, const std::string& node, const std::string& port) {
    const std::string index = toolkit::integer_text(signals.size());
    parts.after.push_back(std::string(integrated > 0 ? "  if (sample) " : "  ") + "SIGNALS[" + index + "] = " + value +
                          ";");
    shown += (shown.empty() ? "" : ", ") + index + ": " + value;
    signals.emplace_back(node, port);
    parts.reads_sample = parts.reads_sample || integrated > 0;
  };
  for (const Node* n : monitors)
    for (const auto& port : n->def.inputs)
      if (const auto from = flow.source({n->id, port.id})) show(flow.names.at(*from), n->id, port.id);
  // a block that shows what it gives on the Board (a Lamp), as a run samples it; what a person works is known here
  for (const Node* n : blocks)
    if (!n->def.instrument.empty() && !n->def.outputs.empty() && !n->def.interactive)
      show(flow.names.at({n->id, n->def.outputs.front().id}), n->id, "in");
  if (board && signals.size() > board->target.signals)
    throw ProgramError("", "the flow shows " + toolkit::integer_text(signals.size()) + " signals, and the " +
                               board->target.short_name + " sends at most " +
                               toolkit::integer_text(board->target.signals));
  if (parts.settings.size() > 255)  // the line names a value in one byte
    throw ProgramError("", "the flow has " + toolkit::integer_text(parts.settings.size()) +
                               " numbers a board can change while it runs, and the most is 255");

  const std::string dt = toolkit::literal(settings.dt);
  std::string head = "// Made by Simplicial from " + (name.empty() ? std::string("a flow") : comment_text(name)) +
                     ".\n" +
                     (board && !board->target.notice.empty() ? "// " + comment_text(board->target.notice) + "\n" : "") +
                     "#include \"simplicial.h\"       // the board's: timer and computer\n"
                     "#include \"simplicial_math.h\"  // what the blocks call\n\n"
                     "const float DT = " +
                     dt + ";  // s, one step\n\n";
  std::string values;
  if (!parts.values.empty()) values = "// values you can change while it runs\n" + joined(parts.values) + "\n";

  std::string body = joined(parts.objects);
  if (board && board->model) body = pins_table(parts.reads, parts.writes) + body;
  std::string now = "timer.seconds()";
  if (parts.reads_seconds) {  // the board's count of milliseconds starts again after 49.7 days: counted on from there
    const std::string run_time = names.take("run_time");
    body += "static simplicial::RunTime " + run_time + ";\n";
    now = run_time + "(" + now + ")";
  }
  if (integrated > 0) {
    std::string starts;
    if (!parts.starts.empty())
      for (std::size_t i = 0; i < integrated; ++i) {
        const auto at = parts.starts.find(i);
        starts += (i ? ", " : "") + (at == parts.starts.end() ? std::string("0.0f") : at->second);
      }
    body += "static float state[" + toolkit::integer_text(integrated) + "]" +
            (starts.empty() ? "" : " = {" + starts + "}") + ";  // what the solver integrates\n";
  }
  if (!body.empty()) body += "\n";
  if (!parts.settings.empty()) {
    body += "static float* const VALUES[] = {";
    for (std::size_t i = 0; i < parts.value_names.size(); ++i) body += (i ? ", &" : "&") + parts.value_names[i];
    body += "};\n";
  }
  if (!signals.empty())
    body += "static float SIGNALS[" + toolkit::integer_text(signals.size()) + "];  // " + shown + "\n";

  const std::string seconds = parts.reads_seconds || parts.again ? "float seconds" : "float";
  std::string steps;
  if (integrated > 0) {
    // the solver asks this at its points: x for what is integrated there, dx for how fast it moves
    const bool between = parts.reads_time || parts.reads_into;
    steps += "static void blocks(" + seconds + (between ? ", float into" : "") + ", float* x, float* dx, " +
             (parts.reads_sample ? "bool sample" : "bool") + ") {\n" +
             (parts.reads_time ? "  const float time = seconds + into;\n" : "") + joined(parts.lines);
    if (parts.again) steps += "  bool again = false;\n";
    steps += joined(parts.after);
    if (parts.again)
      steps += std::string("  if (again) blocks(seconds") + (between ? ", into" : "") + ", x, dx, false);\n";
    steps += "}\n\n";
    const auto parts_of_step = settings.solver_options.sub_steps;
    steps += "void step(float seconds) {\n" + joined(parts.counters) + "  simplicial::" + solver + "<" +
             toolkit::integer_text(integrated) + ">(blocks, seconds, DT, state" +
             (parts_of_step > 1 ? ", " + toolkit::integer_text(parts_of_step) : "") + ");\n}\n\n";
  } else {
    steps +=
        "void step(" + seconds + ") {\n" + joined(parts.counters) + joined(parts.lines) + joined(parts.after) + "}\n\n";
  }

  const auto list = [](const char* array, std::size_t n) {
    return (n ? std::string(array) : std::string("nullptr")) + ", " + toolkit::integer_text(n);
  };
  const std::string frame = "void setup() {\n" + joined(parts.setup) + "  computer.begin(PROGRAM, " +
                            list("VALUES", parts.settings.size()) + ", " + list("SIGNALS", signals.size()) +
                            (board && board->upload ? ", ALONE" : "") + ");\n  timer.every(DT" +
                            (settings.stop_when_late ? ", STOP_WHEN_LATE" : "") +
                            ");\n}\n\n"
                            "void loop() {\n  if (timer.due()) step(" +
                            now + ");\n}\n";

  // the program's own number, which the board tells the computer: the same whatever its values are
  std::string names_only;
  for (const auto& value : parts.value_names) names_only += value + " ";
  const std::uint32_t id = hash(head + names_only + body + steps + frame);
  char program[24];
  std::snprintf(program, sizeof program, "0x%08lxUL", static_cast<unsigned long>(id));
  body += std::string("const uint32_t PROGRAM = ") + program + ";\n\n";

  std::vector<std::string> on_board;
  if (board && board->model)
    for (const auto& [block, n] : g.nodes) on_board.push_back(block);
  return {.sketch = head + values + body + steps + frame,
          .signals = std::move(signals),
          .values = std::move(parts.settings),
          .starts = std::move(parts.value_starts),
          .inputs = std::move(parts.inputs),
          .reads = std::move(parts.reads),
          .writes = std::move(parts.writes),
          .blocks = std::move(on_board),
          .id = id};
}

json model_side(const json& graph, const Program& program) {
  const std::set<std::string, std::less<>> board(program.blocks.begin(), program.blocks.end());
  std::set<std::string, std::less<>> pins;  // the board's blocks that stand on the computer too
  std::set<PortRef> written;  // the inputs that the board gives
  json edges = json::array();
  const auto wire = [&](const std::string& from, const std::string& out, const std::string& to, const std::string& in) {
    edges.push_back({{"from", {from, out}}, {"to", {to, in}}});
  };
  const std::string one(kBoardType);  // the board's block, its id and its type
  std::string names, gives;
  for (std::size_t i = 0; i < program.reads.size(); ++i) {
    const ProgramPin& p = program.reads[i];
    const std::string port = "r" + toolkit::integer_text(i);
    pins.insert(p.node);
    names += port + " ";
    wire(p.node, p.port, one, port);
  }
  for (std::size_t i = 0; i < program.writes.size(); ++i) {
    const ProgramPin& p = program.writes[i];
    const std::string port = "w" + toolkit::integer_text(i);
    pins.insert(p.node);
    written.insert({p.node, p.port});
    gives += port + " ";
    wire(one, port, p.node, p.port);
  }
  // What the board hasn't is computed here: the station and what only the model has, and a monitor shows here what the
  // board doesn't send it. A block of the program whose value one of these takes is computed here too.
  const auto end = [](const json& edge, const char* at) {
    return PortRef{edge.at(at)[0].get<std::string>(), edge.at(at)[1].get<std::string>()};
  };
  std::set<std::string, std::less<>> model, also;  // beside the board's pins: only here; here too
  for (const auto& node : graph.at("nodes"))
    if (const auto id = node.at("id").get<std::string>(); !board.contains(id)) model.insert(id);
  for (bool more = true; more;) {
    more = false;
    for (const auto& edge : graph.at("edges")) {
      const std::string to = end(edge, "to").first;
      if (model.contains(end(edge, "from").first) && !pins.contains(to)) more = model.insert(to).second || more;
    }
  }
  const std::set<PortRef> sent(program.signals.begin(), program.signals.end());
  const auto shown = [&](const PortRef& to) { return board.contains(to.first) && sent.contains(to); };
  for (bool more = true; more;) {
    more = false;
    for (const auto& edge : graph.at("edges")) {
      const PortRef from = end(edge, "from"), to = end(edge, "to");
      if (model.contains(from.first) || pins.contains(from.first)) continue;
      if ((model.contains(to.first) && !shown(to)) || also.contains(to.first))
        more = also.insert(from.first).second || more;
    }
  }
  const auto stays = [&](const std::string& id) {
    return model.contains(id) || pins.contains(id) || also.contains(id);
  };
  json out = graph, nodes = json::array();
  for (const auto& node : graph.at("nodes"))
    if (stays(node.at("id").get<std::string>())) nodes.push_back(node);
  // a block has a port on each side: one that nothing wires, where the program reads or writes nothing
  nodes.push_back(
      {{"id", one},
       {"type", one},
       {"params", {{"names", names.empty() ? "no_read" : names}, {"gives", gives.empty() ? "no_write" : gives}}}});
  for (const auto& edge : graph.at("edges")) {
    const PortRef to = end(edge, "to");
    const bool both = stays(end(edge, "from").first) && stays(to.first);
    if (both && !written.contains(to) && !(model.contains(to.first) && shown(to))) edges.push_back(edge);
  }
  out["nodes"] = std::move(nodes);
  out["edges"] = std::move(edges);
  return out;
}

}  // namespace paperboat::core
