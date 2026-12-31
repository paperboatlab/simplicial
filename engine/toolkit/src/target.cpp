#include "paperboat/toolkit/target.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include <toml++/toml.hpp>

#include "paperboat/toolkit/number.hpp"

namespace paperboat::toolkit {
namespace {

using Names = std::initializer_list<std::string_view>;

[[noreturn]] void refuse(const std::string& why) { throw TargetError(why); }

// A typo fails loudly, as in a descriptor.
void only(const toml::table& table, Names allowed, const std::string& at) {
  for (const auto& [key, value] : table)
    if (std::ranges::find(allowed, key.str()) == allowed.end())
      refuse(at + "unknown field \"" + std::string(key) + "\"");
}

const toml::table& table_of(const toml::table& in, std::string_view key) {
  const auto* table = in[key].as_table();
  if (!table) refuse("needs a [" + std::string(key) + "] table");
  return *table;
}

std::string text_of(const toml::table& in, std::string_view key, const std::string& at) {
  const auto value = in[key].value_exact<std::string>();
  if (!value || value->empty()) refuse(at + std::string(key) + " must be a text");
  return *value;
}

// The texts of the list `key`; none when it is absent.
std::vector<std::string> texts_of(const toml::table& in, std::string_view key, const std::string& at) {
  std::vector<std::string> out;
  if (!in.contains(key)) return out;
  const auto* list = in[key].as_array();
  if (!list) refuse(at + std::string(key) + " must be a list of texts");
  for (const auto& item : *list) {
    const auto value = item.value_exact<std::string>();
    if (!value || value->empty()) refuse(at + std::string(key) + " must be a list of texts");
    out.push_back(*value);
  }
  return out;
}

std::size_t count_of(const toml::table& in, std::string_view key) {
  const auto value = in[key].value_exact<int64_t>();
  if (!value || *value <= 0) refuse(std::string(key) + " must be a whole number above 0");
  return static_cast<std::size_t>(*value);
}

// The number above 0 at `key`, which `at` says where it is.
double above_0(const toml::table& in, std::string_view key, const std::string& at) {
  const auto value = in[key].value<double>();
  if (!value || !std::isfinite(*value) || *value <= 0) refuse(at + std::string(key) + " must be a number above 0");
  return *value;
}

bool plain(std::string_view name) {
  return !name.empty() && std::ranges::all_of(name, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
}

// A path that stays inside the folder it is taken from.
bool inside(const std::string& path) {
  const std::filesystem::path p(path);
  return !p.empty() && p.is_relative() && !p.has_root_path() &&
         std::ranges::none_of(p, [](const std::filesystem::path& part) { return part == ".."; });
}

// A pin's name: a number or a word of C++, as a program writes it.
bool pin_name(std::string_view name) {
  return !name.empty() && name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") ==
                              std::string_view::npos;
}

// A list of pins.
std::vector<std::string> pins_in(const toml::table& in, std::string_view key) {
  std::vector<std::string> out = texts_of(in, key, "pins.");
  for (const std::string& pin : out)
    if (!pin_name(pin))
      refuse("pins." + std::string(key) + " names a pin that is no number or word: letters, digits and _ only");
  return out;
}

Target::Pins pins_of(const toml::table& in) {
  only(in, {"analog", "digital", "pwm", "interrupt", "taken"}, "pins.");
  Target::Pins pins{.analog = pins_in(in, "analog"),
                    .digital = pins_in(in, "digital"),
                    .pwm = pins_in(in, "pwm"),
                    .interrupt = pins_in(in, "interrupt")};
  if (!in.contains("taken")) return pins;
  const auto* list = in["taken"].as_array();
  if (!list) refuse("pins.taken must be [[pins.taken]] tables");
  for (const auto& item : *list) {
    const auto* table = item.as_table();
    if (!table) refuse("pins.taken must be [[pins.taken]] tables");
    only(*table, {"pins", "why", "of", "by"}, "pins.taken.");
    Target::Taken taken{.pins = texts_of(*table, "pins", "pins.taken."), .why = text_of(*table, "why", "pins.taken.")};
    if (taken.pins.empty()) refuse("pins.taken.pins must name pins");
    if (table->contains("of")) {
      taken.of = text_of(*table, "of", "pins.taken.");
      if (taken.of != "analog" && taken.of != "digital" && taken.of != "pwm" && taken.of != "interrupt")
        refuse("pins.taken.of is analog, digital, pwm or interrupt");
    }
    if (table->contains("by")) taken.by = text_of(*table, "by", "pins.taken.");
    pins.taken.push_back(std::move(taken));
  }
  return pins;
}

// The `N` numbers at `key` of a picture, each within what a drawing can mean.
template <std::size_t N>
std::array<double, N> numbers_of(const toml::table& in, std::string_view key, const std::string& at) {
  std::array<double, N> out = {};
  const auto* list = in[key].as_array();
  bool good = list && list->size() == N;
  for (std::size_t i = 0; good && i < N; ++i) {
    const auto value = (*list)[i].value<double>();
    good = value && std::isfinite(*value) && std::abs(*value) <= 1e5;
    if (good) out[i] = *value;
  }
  if (!good) refuse(at + std::string(key) + " must be " + integer_text(N) + " numbers");
  return out;
}

// The tables of the list `key` of a picture; at least one.
std::vector<const toml::table*> tables_of(const toml::table& in, std::string_view key) {
  const auto* list = in[key].as_array();
  std::vector<const toml::table*> out;
  if (list)
    for (const auto& item : *list)
      if (const auto* table = item.as_table()) out.push_back(table);
  if (!list || out.empty() || out.size() != list->size())
    refuse("picture." + std::string(key) + " must be a list of tables");
  return out;
}

Target::Picture::Shape shape_of(const toml::table& in) {
  const std::string at = "picture.shapes.";
  Target::Picture::Shape shape;
  if (static_cast<int>(in.contains("path")) + static_cast<int>(in.contains("rect")) +
          static_cast<int>(in.contains("text")) !=
      1)
    refuse("each of picture.shapes is a path, a rect or a text");
  if (in.contains("text")) {
    only(in, {"text", "at", "look", "align"}, at);
    shape.text = text_of(in, "text", at);
    shape.at = numbers_of<2>(in, "at", at);
    shape.look = text_of(in, "look", at);
    if (shape.look != "name" && shape.look != "part" && shape.look != "small")
      refuse(at + "look of a text is name, part or small");
    if (in.contains("align")) {
      shape.align = text_of(in, "align", at);
      if (shape.align != "middle" && shape.align != "end") refuse(at + "align is middle or end");
    }
    return shape;
  }
  if (in.contains("path")) {
    only(in, {"path", "look"}, at);
    shape.path = text_of(in, "path", at);
    // a package's file: nothing but what draws
    if (shape.path.front() != 'M' ||
        shape.path.find_first_not_of("MmLlHhVvCcSsQqTtAaZz0123456789 .,-") != std::string::npos)
      refuse(at + "path is path commands and numbers, beginning with M");
  } else {
    only(in, {"rect", "round", "look"}, at);
    shape.rect = numbers_of<4>(in, "rect", at);
    if (shape.rect[2] <= 0 || shape.rect[3] <= 0) refuse(at + "rect is x, y, width and height");
    if (in.contains("round")) shape.round = above_0(in, "round", at);
  }
  shape.look = text_of(in, "look", at);
  if (shape.look != "board" && shape.look != "metal" && shape.look != "dark" && shape.look != "chip" &&
      shape.look != "header")
    refuse(at + "look of a shape is board, metal, dark, chip or header");
  return shape;
}

// [picture], with a place for every pin of `pins`' lists: a pin without one would be on no drawing.
Target::Picture picture_of(const toml::table& in, const Target::Pins& pins) {
  only(in, {"size", "light", "shapes", "pins"}, "picture.");
  Target::Picture picture;
  picture.size = numbers_of<2>(in, "size", "picture.");
  if (picture.size[0] <= 0 || picture.size[1] <= 0) refuse("picture.size is the board's width and height");
  if (in.contains("light")) picture.light = numbers_of<2>(in, "light", "picture.");
  for (const toml::table* table : tables_of(in, "shapes")) picture.shapes.push_back(shape_of(*table));
  for (const toml::table* table : tables_of(in, "pins")) {
    only(*table, {"pin", "text", "at"}, "picture.pins.");
    Target::Picture::Pin pin{.pin = text_of(*table, "pin", "picture.pins.")};
    if (!pin_name(pin.pin)) refuse("picture.pins.pin is a number or a word: letters, digits and _ only");
    pin.at = numbers_of<2>(*table, "at", "picture.pins.");
    if (table->contains("text")) pin.text = text_of(*table, "text", "picture.pins.");
    picture.pins.push_back(std::move(pin));
  }
  for (const std::string_view list : {"analog", "digital", "pwm", "interrupt"})
    for (const std::string& pin : *pins.of(list))
      if (std::ranges::find(picture.pins, pin, &Target::Picture::Pin::pin) == picture.pins.end())
        refuse("picture.pins has no place for " + pin + ", which pins." + std::string(list) + " names");
  return picture;
}

nlohmann::json picture_json(const Target::Picture& picture) {
  nlohmann::json shapes = nlohmann::json::array(), pins = nlohmann::json::array();
  for (const auto& shape : picture.shapes) {
    nlohmann::json one = {{"look", shape.look}};
    if (!shape.path.empty()) {
      one["path"] = shape.path;
    } else if (!shape.text.empty()) {
      one["text"] = shape.text;
      one["at"] = shape.at;
      if (!shape.align.empty()) one["align"] = shape.align;
    } else {
      one["rect"] = shape.rect;
      if (shape.round > 0) one["round"] = shape.round;
    }
    shapes.push_back(std::move(one));
  }
  for (const auto& pin : picture.pins) {
    nlohmann::json one = {{"pin", pin.pin}, {"at", pin.at}};
    if (!pin.text.empty()) one["text"] = pin.text;
    pins.push_back(std::move(one));
  }
  nlohmann::json out = {{"size", picture.size}, {"shapes", std::move(shapes)}, {"pins", std::move(pins)}};
  if (picture.light) out["light"] = *picture.light;
  return out;
}

// One command: a program of one of the tools and its arguments, with no placeholder but `places` and the tools.
std::vector<std::string> command_of(const toml::table& in, std::string_view key,
                                    const std::vector<std::string_view>& places,
                                    const std::vector<std::string>& tools) {
  const std::string at = "commands." + std::string(key);
  std::vector<std::string> words = texts_of(in, key, "commands.");
  if (words.empty()) refuse(at + " must be a program and its arguments");
  const bool a_tools = std::ranges::any_of(tools, [&](const std::string& t) {
    return words.front().starts_with("{" + t + "}/") && inside(words.front().substr(t.size() + 3));
  });
  if (!a_tools)
    refuse(at + " must start with a program of one of its tools, as \"{" +
           (tools.empty() ? std::string("tool") : tools.front()) + "}/bin/…\"");
  for (const auto& word : words)
    for (std::size_t from = word.find('{'); from != std::string::npos; from = word.find('{', from + 1)) {
      const std::size_t to = word.find('}', from);
      const std::string name = to == std::string::npos ? "" : word.substr(from + 1, to - from - 1);
      if (std::ranges::find(places, name) == places.end() && std::ranges::find(tools, name) == tools.end())
        refuse(at + ": \"" + word + "\" has a placeholder it can't fill");
      if ((name == "objects" || name == "optimize") && word != "{" + name + "}")
        refuse(at + ": {" + name + "} stands alone");
    }
  return words;
}

}  // namespace

bool is_target_id(std::string_view id) {
  const auto slash = id.find('/');
  return slash != std::string_view::npos && plain(id.substr(0, slash)) && plain(id.substr(slash + 1));
}

Target read_target(std::string_view toml_text, const std::string& package, const std::string& name,
                   const std::filesystem::path& dir) {
  Target t;
  t.id = package + "/" + name;
  t.dir = dir;
  if (!is_target_id(t.id)) refuse("a target's name is letters, digits, _ and -");
  toml::table doc;
  try {
    doc = toml::parse(toml_text);
  } catch (const toml::parse_error& err) {
    refuse("not valid TOML: line " + integer_text(err.source().begin.line) + ": " + std::string(err.description()));
  }
  only(doc, {"name",   "short",         "usb",     "flash", "ram",     "mhz",      "signals",
             "baud",   "tools",         "step",    "pins",  "library", "commands", "optimize",
             "notice", "send_progress", "picture", "volts", "bits",    "amps",     "pwm_hz"},
       "");
  t.name = text_of(doc, "name", "");
  t.short_name = text_of(doc, "short", "");
  for (std::string id : texts_of(doc, "usb", "")) {
    for (char& c : id)
      if (c >= 'A' && c <= 'F') c = static_cast<char>(c - 'A' + 'a');
    const auto hex = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); };
    if (id.size() != 9 || id[4] != ':' || !std::ranges::all_of(id.substr(0, 4), hex) ||
        !std::ranges::all_of(id.substr(5), hex))
      refuse("usb \"" + id + "\" must be a vendor and a product number, as \"1209:0001\"");
    t.usb.push_back(std::move(id));
  }
  t.flash = count_of(doc, "flash");
  t.ram = count_of(doc, "ram");
  t.signals = count_of(doc, "signals");
  if (t.signals > 255) refuse("signals is at most 255: the line counts them in a byte");
  if (doc.contains("baud")) {
    // the standard speeds of a serial port
    constexpr std::array<std::size_t, 14> kSpeeds = {9600,   19200,  38400,  57600,   115200,  230400,  460800,
                                                     500000, 576000, 921600, 1000000, 1152000, 1500000, 2000000};
    const std::size_t baud = count_of(doc, "baud");
    if (std::ranges::find(kSpeeds, baud) == kSpeeds.end()) refuse("baud must be a standard speed, such as 115200");
    t.baud = static_cast<std::uint32_t>(baud);
  }
  if (doc.contains("mhz")) t.mhz = above_0(doc, "mhz", "");
  // What a pin does. Articula makes the board's model from them; nothing here needs them.
  if (doc.contains("volts")) above_0(doc, "volts", "");
  if (doc.contains("bits")) count_of(doc, "bits");
  if (doc.contains("amps")) above_0(doc, "amps", "");
  if (doc.contains("notice")) t.notice = text_of(doc, "notice", "");
  if (doc.contains("send_progress")) {
    const auto& progress = table_of(doc, "send_progress");
    only(progress, {"bars", "mark", "full"}, "send_progress.");
    t.send_progress = {.bars = texts_of(progress, "bars", "send_progress."),
                       .mark = text_of(progress, "mark", "send_progress."),
                       .full = count_of(progress, "full")};
    if (t.send_progress.bars.empty()) refuse("send_progress.bars must name each bar's beginning");
  }
  t.tools = texts_of(doc, "tools", "");
  if (t.tools.empty() || !std::ranges::all_of(t.tools, plain)) refuse("tools must name the package's tool parts");

  const auto& step = table_of(doc, "step");
  only(step, {"min", "max", "unit", "run_max"}, "step.");
  t.step = {.min = above_0(step, "min", "step."),
            .max = above_0(step, "max", "step."),
            .unit = above_0(step, "unit", "step.")};
  t.step.run_max = step.contains("run_max") ? above_0(step, "run_max", "step.") : t.step.max;
  if (t.step.max < t.step.min) refuse("step.max is below step.min");

  if (doc.contains("pins")) t.pins = pins_of(table_of(doc, "pins"));
  if (doc.contains("pwm_hz")) {  // as volts: for Articula's model
    const toml::table& hz = table_of(doc, "pwm_hz");
    for (const auto& [pin, value] : hz) {
      const std::string named(pin.str());
      if (std::ranges::find(t.pins.pwm, named) == t.pins.pwm.end())
        refuse("pwm_hz names " + named + ", which pins.pwm does not");
      above_0(hz, named, "pwm_hz.");
    }
  }
  if (doc.contains("picture")) t.picture = picture_of(table_of(doc, "picture"), t.pins);

  const auto& library = table_of(doc, "library");
  only(library, {"folder", "main", "reserved", "pins"}, "library.");
  t.library.reserved = texts_of(library, "reserved", "library.");
  t.library.folder = text_of(library, "folder", "library.");
  if (!inside(t.library.folder)) refuse("library.folder must be a folder inside the package");
  if (library.contains("main")) {
    t.library.main = text_of(library, "main", "library.");
    if (!inside(t.library.main) || std::filesystem::path(t.library.main).has_parent_path())
      refuse("library.main must be a file of library.folder");
  }
  t.library.pins = texts_of(library, "pins", "library.");
  for (const std::string& file : t.library.pins)
    if (!inside(file) || std::filesystem::path(file).has_parent_path())
      refuse("library.pins must be files of library.folder");

  std::vector<std::string_view> compile = {"source", "object", "library"}, link = {"objects", "archive", "elf"};
  if (doc.contains("optimize")) {
    const auto& optimize = table_of(doc, "optimize");
    only(optimize, {"small", "fast"}, "optimize.");
    t.optimize = {.small = text_of(optimize, "small", "optimize."), .fast = text_of(optimize, "fast", "optimize.")};
    compile.push_back("optimize");
    link.push_back("optimize");
  }

  const auto& commands = table_of(doc, "commands");
  only(commands, {"compile", "archive", "link", "image", "size", "send", "emulate"}, "commands.");
  t.commands = {.compile = command_of(commands, "compile", compile, t.tools),
                .archive = command_of(commands, "archive", {"archive", "objects"}, t.tools),
                .link = command_of(commands, "link", link, t.tools),
                .image = command_of(commands, "image", {"elf", "image"}, t.tools),
                .size = command_of(commands, "size", {"elf"}, t.tools),
                .send = command_of(commands, "send", {"image", "port"}, t.tools)};
  if (commands.contains("emulate")) t.commands.emulate = command_of(commands, "emulate", {"image", "line"}, t.tools);
  return t;
}

nlohmann::json target_json(const Target& t) {
  nlohmann::json taken = nlohmann::json::array();
  for (const auto& entry : t.pins.taken) {
    nlohmann::json one = {{"pins", entry.pins}, {"why", entry.why}};
    if (!entry.of.empty()) one["of"] = entry.of;
    if (!entry.by.empty()) one["by"] = entry.by;
    taken.push_back(std::move(one));
  }
  nlohmann::json out = {
      {"id", t.id},
      {"name", t.name},
      {"short", t.short_name},
      {"usb", t.usb},
      {"flash", t.flash},
      {"ram", t.ram},
      {"signals", t.signals},
      {"step", {{"min", t.step.min}, {"max", t.step.max}, {"unit", t.step.unit}, {"run_max", t.step.run_max}}},
      {"pins",
       {{"analog", t.pins.analog},
        {"digital", t.pins.digital},
        {"pwm", t.pins.pwm},
        {"interrupt", t.pins.interrupt},
        {"taken", std::move(taken)}}}};
  if (t.mhz > 0) out["mhz"] = t.mhz;
  if (!t.commands.emulate.empty()) out["emulator"] = true;
  if (t.picture) out["picture"] = picture_json(*t.picture);
  return out;
}

}  // namespace paperboat::toolkit
