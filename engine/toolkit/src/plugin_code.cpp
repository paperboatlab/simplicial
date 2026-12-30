// A block's code across the plugin line (plugin_wire.hpp): a module's Template::code writes against a Code that only
// notes it, and the host does the notes on the block's own Code.
//
// What only the host knows (an input's C++, a value's or an object's name, a state) stands in the module's text as a
// mark, 0x01, a letter, what it is about, 0x02, which the host fills as it does the notes. A note is a list: what Code
// was asked, then its arguments.

#include <algorithm>
#include <charconv>
#include <set>

#include "paperboat/toolkit/code.hpp"
#include "paperboat/toolkit/number.hpp"
#include "paperboat/toolkit/plugin_wire.hpp"

namespace paperboat::toolkit::plugin_wire {

using json = nlohmann::json;

namespace {

constexpr char kOpen = '\x01', kClose = '\x02';

std::string mark(char kind, std::string_view about = {}) {
  std::string out{kOpen, kind};
  out += about;
  out += kClose;
  return out;
}

// The block as the request describes it, noting what its type's code writes.
class Noting final : public Code {
 public:
  explicit Noting(Reader& in) : def_(def_from_json(json::parse(in.text()))) {
    params_ = in.values();
    config_ = in.config();
    states_ = in.u32();
    integrates_ = in.u8() != 0;
    for (auto& port : in.texts()) wired_.insert(std::move(port));
  }
  json notes() && { return std::move(notes_); }

  const Values& params() const override { return params_; }
  const Config& config() const override { return config_; }
  std::size_t states() const override { return states_; }
  const BlockDef& def() const override { return def_; }
  bool integrates() const override { return integrates_; }
  std::string in(std::string_view port) const override { return mark('i', port); }
  bool wired(std::string_view port) const override { return wired_.contains(port); }
  std::string value(std::string_view param) override { return mark('n', note({"value", param})); }
  void value_out(std::string_view port, std::string_view param) override { note({"value_out", port, param}); }
  void variable_out(std::string_view port, std::string_view param) override { note({"variable_out", port, param}); }
  std::string input_out(std::string_view port, bool confirmed) override {
    return mark('n', note({"input_out", port, confirmed ? "1" : "0"}));
  }
  std::size_t choice(std::string_view param) const override {
    const auto def = std::ranges::find(def_.params, param, &ParamDef::id);
    const double at = get_or(params_, std::string(param), -1);
    if (def == def_.params.end() || !(at >= 0 && at < static_cast<double>(def->options.size())))
      throw std::invalid_argument(std::string(param) + " is none of its choices");
    return static_cast<std::size_t>(at);
  }
  std::string pin(std::string_view param) const override { return mark('P', param); }
  std::string out(std::string_view port, const std::string& expression) override {
    return mark('n', note({"out", port, expression}));
  }
  std::string object(std::string_view type, const std::string& arguments) override {
    return mark('n', note({"object", type, arguments}));
  }
  std::string state(std::size_t i) const override { return mark('s', integer_text(i)); }
  std::string derivative(std::size_t i) const override { return mark('d', integer_text(i)); }
  void state_starts(std::size_t i, const std::string& expression) override {
    note({"state_starts", integer_text(i), expression});
  }
  std::string again() override { return mark('r'); }
  std::string by_samples(const std::string&) override { return {}; }  // the built-in PID's alone
  void after(const std::string& line) override { note({"after", line}); }
  void each_step(const std::string& line) override { note({"each_step", line}); }
  void setup(const std::string& line) override { note({"setup", line}); }
  std::string step_time() override { return mark('t'); }
  std::string time() override { return mark('T'); }
  std::string into() override { return mark('I'); }
  std::string sampling() override { return integrates_ ? mark('a') : std::string(); }
  void over_line(std::string_view param, std::string_view port) override { note({"over_line", param, port}); }

 private:
  // Its place among the notes, for a mark that means what the host got for it.
  std::string note(json entry) {
    notes_.push_back(std::move(entry));
    return integer_text(notes_.size() - 1);
  }

  BlockDef def_;
  Values params_;
  Config config_;
  std::size_t states_ = 0;
  bool integrates_ = false;
  std::set<std::string, std::less<>> wired_;
  json notes_ = json::array();
};

[[noreturn]] void unreadable() { throw std::runtime_error("the plugin's code doesn't read"); }

std::size_t number_in(std::string_view text) {
  std::size_t n = 0;
  const auto [end, err] = std::from_chars(text.data(), text.data() + text.size(), n);
  if (err != std::errc() || end != text.data() + text.size()) unreadable();
  return n;
}

// `text` with its marks filled from `block`; `got` is what each note gave.
std::string filled(const std::string& text, Code& block, const std::vector<std::string>& got) {
  std::string out;
  std::size_t from = 0;
  for (std::size_t open; (open = text.find(kOpen, from)) != std::string::npos;) {
    const std::size_t close = text.find(kClose, open);
    if (close == std::string::npos || close < open + 2) unreadable();
    out.append(text, from, open - from);
    const char kind = text[open + 1];
    const std::string_view about = std::string_view(text).substr(open + 2, close - open - 2);
    if (kind == 'i') out += block.in(about);
    else if (kind == 't') out += block.step_time();
    else if (kind == 'T') out += block.time();
    else if (kind == 'I') out += block.into();
    else if (kind == 'a') out += block.sampling();
    else if (kind == 'r') out += block.again();
    else if (kind == 'P') out += block.pin(about);
    else if (kind == 'n' && number_in(about) < got.size()) out += got[number_in(about)];
    else if (kind == 's' && number_in(about) < block.states()) out += block.state(number_in(about));
    else if (kind == 'd' && number_in(about) < block.states()) out += block.derivative(number_in(about));
    else unreadable();
    from = close + 1;
  }
  out.append(text, from);
  return out;
}

}  // namespace

std::string code_request(const std::string& name, const Code& block) {
  Writer w;
  w.text(name);
  w.text(def_json(block.def()).dump());
  w.values(block.params());
  w.config(block.config());
  w.u32(static_cast<std::uint32_t>(block.states()));
  w.u8(block.integrates() ? 1 : 0);
  std::vector<std::string> wired;
  for (const auto& port : block.def().inputs)
    if (block.wired(port.id)) wired.push_back(port.id);
  w.texts(wired);
  return w.take();
}

json note_code(const Template& t, Reader& request) {
  Noting block(request);
  if (!t.code) throw std::invalid_argument(t.name + " has no code");
  t.code(block);
  return std::move(block).notes();
}

void write_code(const json& notes, Code& block) {
  std::vector<std::string> got;  // what each note's call gave back
  const auto text = [&](const json& note, std::size_t i) { return filled(note.at(i).get<std::string>(), block, got); };
  const auto name = [](const json& note, std::size_t i) { return note.at(i).get<std::string>(); };
  for (const json& note : notes) {
    const std::string what = name(note, 0);
    std::string gave;
    if (what == "value") gave = block.value(name(note, 1));
    else if (what == "value_out") block.value_out(name(note, 1), name(note, 2));
    else if (what == "variable_out") block.variable_out(name(note, 1), name(note, 2));
    else if (what == "input_out") gave = block.input_out(name(note, 1), name(note, 2) == "1");
    else if (what == "out") gave = block.out(name(note, 1), text(note, 2));
    else if (what == "object") gave = block.object(name(note, 1), text(note, 2));
    else if (what == "after") block.after(text(note, 1));
    else if (what == "each_step") block.each_step(text(note, 1));
    else if (what == "state_starts") {
      const std::size_t i = number_in(name(note, 1));
      if (i >= block.states()) unreadable();
      block.state_starts(i, text(note, 2));
    } else if (what == "setup") block.setup(text(note, 1));
    else if (what == "over_line") block.over_line(name(note, 1), name(note, 2));
    else unreadable();
    got.push_back(std::move(gave));
  }
}

}  // namespace paperboat::toolkit::plugin_wire
