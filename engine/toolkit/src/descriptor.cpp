#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/variables.hpp"

#include <algorithm>
#include <iostream>
#include <fstream>
#include <initializer_list>
#include <map>
#include <set>
#include <sstream>

#include <nlohmann/json.hpp>
#include <toml++/toml.hpp>
#include "paperboat/toolkit/number.hpp"

namespace paperboat::toolkit {
namespace {

// Descriptors are TOML. They are converted to this JSON tree, which the checks below
// and catalog_message work on; ordered so params and ports keep the file's order.
using json = nlohmann::ordered_json;

std::string at_line(const toml::source_region& where) { return "line " + integer_text(where.begin.line); }

json to_json(const toml::node& node) {
  if (const auto* table = node.as_table()) {
    // toml++ keeps keys sorted; put them back in the order they were written.
    std::vector<std::pair<const toml::key*, const toml::node*>> items;
    for (const auto& [key, value] : *table) items.emplace_back(&key, &value);
    std::ranges::sort(items, {}, [](const auto& kv) {
      const auto& pos = kv.first->source().begin;
      return std::pair{pos.line, pos.column};
    });
    json out = json::object();
    for (const auto& [key, value] : items) out[std::string(key->str())] = to_json(*value);
    return out;
  }
  if (const auto* array = node.as_array()) {
    json out = json::array();
    for (const auto& value : *array) out.push_back(to_json(value));
    return out;
  }
  if (const auto* v = node.as_string()) return v->get();
  if (const auto* v = node.as_integer()) return v->get();
  if (const auto* v = node.as_floating_point()) return v->get();
  if (const auto* v = node.as_boolean()) return v->get();
  throw DescriptorError(at_line(node.source()) + ": dates and times are not used in descriptors");
}

// A number param's value: a number, or true / false for a boolean.
double number_of(const json& v) { return v.is_boolean() ? (v.get<bool>() ? 1.0 : 0.0) : v.get<double>(); }

std::string where(std::size_t index, const json& entry) {
  std::string name = entry.value("type", entry.value("use", std::string{}));
  return "blocks[" + integer_text(index) + "]" + (name.empty() ? "" : " (" + name + ")");
}

// Typos in a descriptor should fail loudly, not be ignored.
void only_fields(const json& obj, std::initializer_list<std::string_view> allowed, const std::string& at) {
  for (const auto& [key, _] : obj.items()) {
    if (std::ranges::find(allowed, key) == allowed.end()) throw DescriptorError(at + ": unknown field \"" + key + "\"");
  }
}

Config resolve_text(const BlockDef& def, const Config& config, const Config& text);

// New params a definition adds on an extendable parent: { k = 2, on = true, name = "x",
// key = { default = "Space", type = "key" } }: numbers, booleans, text, or a typed table.
std::vector<ParamDef> new_params(const json& obj, const std::string& at) {
  std::vector<ParamDef> out;
  for (const auto& [id, v] : obj.items()) {
    if (v.is_boolean()) out.push_back({.id = id, .default_value = v.get<bool>() ? 1.0 : 0.0, .type = "boolean"});
    else if (v.is_number()) out.push_back({.id = id, .default_value = v.get<double>()});
    else if (v.is_string()) out.push_back({.id = id, .type = "text", .default_text = v.get<std::string>()});
    else if (v.is_object()) {
      only_fields(v, {"default", "type", "options", "unit"}, at + ".params." + id);
      ParamDef p{.id = id, .type = v.value("type", std::string{"number"})};
      p.unit = v.value("unit", std::string{});
      if (p.is_number()) p.default_value = number_of(v.at("default"));
      else p.default_text = v.at("default").get<std::string>();
      if (p.type != "number" && p.type != "boolean" && p.type != "text" && p.type != "key" && p.type != "file" &&
          p.type != "enum" && p.type != "variable" && p.type != "matrix")
        throw DescriptorError(at + ": param " + id + " has type \"" + p.type +
                              "\" (number, boolean, text, key, file, enum, variable or matrix)");
      if (p.type == "matrix") {
        try {
          parse_matrix_rows(p.default_text, id);
        } catch (const std::invalid_argument& err) {
          throw DescriptorError(at + ": " + err.what());
        }
      }
      if (p.type == "enum") {
        p.options = v.value("options", std::vector<std::string>{});
        if (p.options.empty()) throw DescriptorError(at + ": enum param " + id + " needs options");
        if (p.option(p.default_text) < 0)
          throw DescriptorError(at + ": enum param " + id + "'s default \"" + p.default_text +
                                "\" isn't one of its options");
      }
      out.push_back(p);
    } else {
      throw DescriptorError(at + ": param " + id +
                            " needs a default: a number, true / false, text or { default, type }");
    }
  }
  return out;
}

// A `view` table: compact, glyph, value, icon, shows (all optional).
View view_from(const json& v, const std::string& at) {
  only_fields(v, {"compact", "glyph", "value", "icon", "shows"}, at);
  View out;
  if (v.contains("compact")) {
    if (!v["compact"].is_boolean()) throw DescriptorError(at + ".compact must be true or false");
    out.compact = v["compact"].get<bool>();
  }
  for (const auto& [key, to] : {std::pair{"glyph", &out.glyph}, {"value", &out.value}, {"shows", &out.shows}}) {
    if (!v.contains(key)) continue;
    if (!v[key].is_string()) throw DescriptorError(at + "." + key + " must be text");
    *to = v[key].get<std::string>();
  }
  if (v.contains("icon")) {
    if (!v["icon"].is_object()) throw DescriptorError(at + ".icon must be a table");
    out.icon = nlohmann::json::parse(v["icon"].dump());
  }
  return out;
}

// `flows = ["signal", "step"]`: flow types (#9), checked.
std::vector<std::string> flows_from(const json& v, const std::string& at) {
  if (!v.is_array() || !std::ranges::all_of(v, [](const json& f) { return f.is_string(); }))
    throw DescriptorError(at + ": flows is a list of flow types, such as [\"signal\", \"step\"]");
  std::vector<std::string> flows;
  for (const auto& f : v) flows.push_back(f.get<std::string>());
  try {
    check_flows(flows, at);
  } catch (const std::invalid_argument& err) {
    throw DescriptorError(err.what());
  }
  return flows;
}

// `units = { force = "N", kp = "N/rad" }`: the units of a block's ports and number params
// (or a station object's props), by id. A wire between two ports with units must keep them.
void apply_units(const json& e, std::vector<ParamDef>& params, BlockDef* block, const std::string& at,
                 const std::string& name) {
  if (!e.contains("units")) return;
  const json units = e.at("units");  // a copy: keep it alive while iterating
  if (!units.is_object()) throw DescriptorError(at + ": units is a table: { port or param = \"unit\" }");
  for (const auto& [id, value] : units.items()) {
    if (!value.is_string()) throw DescriptorError(at + ": units." + id + " is text, such as \"N\"");
    const auto unit = value.get<std::string>();
    bool found = false;
    // The forms too: a number of theirs, and the ports that carry some (Constant's value and y as a number, not as a
    // text). The first, its default form, says whether the param has a unit at all.
    if (block)
      for (auto& form : block->forms) {
        if (auto p = std::ranges::find(form.params, id, &ParamDef::id); p != form.params.end()) {
          if (p->type == "number") p->unit = unit;
          else if (&form == &block->forms.front())
            throw DescriptorError(at + ": " + id + " is a " + p->type + " param: only numbers have units");
          found = true;
        }
        for (auto* ports : {&form.inputs, &form.outputs})
          if (auto port = std::ranges::find(*ports, id, &PortDef::id);
              port != ports->end() && port->type != "step" && port->type != "text")
            port->unit = unit;
      }
    if (auto p = std::ranges::find(params, id, &ParamDef::id); p != params.end()) {
      if (p->type != "number")
        throw DescriptorError(at + ": " + id + " is a " + p->type + " param: only numbers have units");
      p->unit = unit;
      found = true;
    }
    if (block)
      for (auto* ports : {&block->inputs, &block->outputs})
        if (auto port = std::ranges::find(*ports, id, &PortDef::id); port != ports->end()) {
          if (port->type == "step")
            throw DescriptorError(at + ": " + id + " is a step port: it carries no value, so no unit");
          port->unit = unit;
          found = true;
        }
    if (!found) throw DescriptorError(at + ": " + name + " has no port or param \"" + id + "\" (units)");
  }
}

// The template called `name`; or the one that has it as a form now (BlockDef::replaces), and what it `was`.
struct Used {
  const Template* from = nullptr;
  const Replaced* was = nullptr;
};
Used used(const std::string& name, const Registry& registry) {
  if (const auto* t = registry.find(name)) return {t};
  for (const auto* t : registry.all())
    for (const auto& r : t->def.replaces)
      if (r.name == name) return {t, &r};
  return {};
}

CatalogEntry from_template(const json& e, const std::string& at, const Registry& registry) {
  only_fields(e, {"use", "type", "label", "description", "params", "defaults", "config", "view", "units", "flows"}, at);
  const auto name = e.at("use").get<std::string>();
  const auto [t, was] = used(name, registry);
  if (!t) {
    std::string known;
    for (const auto* k : registry.all()) known += (known.empty() ? "" : ", ") + k->name;
    throw DescriptorError(at + ": no template \"" + name + "\" (known: " + known + ")");
  }

  CatalogEntry entry{.def = t->def, .from = t, .config = t->config, .group = name.substr(0, name.find('/'))};
  entry.def.type = e.value("type", was ? was->type() : t->def.type);
  entry.def.label = e.value("label", t->def.label);
  entry.def.description = e.value("description", t->def.description);
  // What is saved with this type: written for the block it was, so read as its form; the template's own list is for
  // the template's own type.
  if (was) entry.def.replaces = {{.name = entry.def.type, .form = was->form, .params = was->params}};
  else if (entry.def.type != t->def.type) entry.def.replaces.clear();
  // The look is inherited from the template; a `view` overrides single keys of it, in a form's own look too.
  if (e.contains("view")) {
    const View own = view_from(e.at("view"), at + ".view");
    entry.def.view = entry.def.view.overridden_by(own);
    for (auto& form : entry.def.forms)
      if (!form.view.empty()) form.view = form.view.overridden_by(own);
  }
  // The flow types it works in (#9): the template's (its package's default), or these.
  if (e.contains("flows")) entry.def.flows = flows_from(e.at("flows"), at);
  // A definition on a parent (TOML inheriting C++): its own params come after the parent's.
  if (e.contains("params")) {
    if (!t->extendable)
      throw DescriptorError(at + ": " + name + " takes no new params (it isn't a parent for definitions)");
    for (auto& p : new_params(e.at("params"), at)) {
      if (std::ranges::find(entry.def.params, p.id, &ParamDef::id) != entry.def.params.end())
        throw DescriptorError(at + ": param " + p.id + " is already " + name + "'s");
      entry.def.params.push_back(std::move(p));
    }
  }
  // value() returns a copy: keep it alive while iterating its items.
  const json defaults = e.value("defaults", json::object());
  const json config = e.value("config", json::object());
  // Its default form comes first, so that a block that picks none has that one's ports and settings.
  auto& forms = entry.def.forms;
  if (!forms.empty()) {
    const auto wanted = defaults.value("form", was ? was->form : forms.front().name);
    const auto form = std::ranges::find(forms, wanted, &Form::name);
    if (form == forms.end()) throw DescriptorError(at + ": form must be one of its options, not \"" + wanted + "\"");
    std::rotate(forms.begin(), form, form + 1);
    entry.def.inputs = forms.front().inputs;
    entry.def.outputs = forms.front().outputs;
    if (auto p = std::ranges::find(entry.def.params, "form", &ParamDef::id); p != entry.def.params.end())
      p->default_text = wanted;
  }
  const auto named = [](std::vector<ParamDef>& params, const std::string& id) {
    const auto p = std::ranges::find(params, id, &ParamDef::id);
    return p == params.end() ? nullptr : &*p;
  };
  for (const auto& [given, value] : defaults.items()) {
    const std::string id = was && was->params.contains(given) ? was->params.at(given) : given;
    ParamDef* p = named(entry.def.params, id);
    if (!p && !forms.empty()) p = named(forms.front().params, id);
    if (!p) throw DescriptorError(at + ": " + name + " has no param \"" + given + "\"");
    if (p->is_number()) p->default_value = number_of(value);
    else p->default_text = value.get<std::string>();
    if (p->type == "enum" && p->option(p->default_text) < 0)
      throw DescriptorError(at + ": " + id + " must be one of its options, not \"" + p->default_text + "\"");
    if (p->type == "matrix") {
      try {
        parse_matrix_rows(p->default_text, id);
      } catch (const std::invalid_argument& err) {
        throw DescriptorError(at + ": " + err.what());
      }
    }
  }
  for (const auto& [key, value] : config.items()) {
    if (!t->config.contains(key) && !t->extendable)
      throw DescriptorError(at + ": " + name + " has no config \"" + key + "\"");
    entry.config[key] = value.get<std::string>();
  }
  if (t->name == "signal/generator") {
    if (auto f = std::ranges::find(entry.def.params, std::string("f"), &ParamDef::id);
        f != entry.def.params.end() && f->type == "text")
      entry.def.inputs_from = "f";
  }
  if (!entry.def.inputs_from.empty()) {
    if (auto p = std::ranges::find(entry.def.params, entry.def.inputs_from, &ParamDef::id); p != entry.def.params.end())
      entry.def = with_inputs(entry.def, p->default_text);
  }
  apply_units(e, entry.def.params, &entry.def, at, name);
  if (t->check) {
    try {
      t->check(entry.def, resolve_text(entry.def, entry.config, {}));
    } catch (const std::exception& err) {
      throw DescriptorError(at + ": " + err.what());
    }
  }
  return entry;
}

// A linked block's catalog entry: its station object acts for it; never in the palette.
CatalogEntry linked_entry(const ObjectDef& def, const std::string& group) {
  return {.def = *def.block, .from = nullptr, .config = {}, .group = group, .linked = true};
}

ObjectEntry object_from_template(const json& e, const std::string& at, const Registry& registry) {
  only_fields(e, {"use", "type", "label", "description", "defaults", "units", "view"}, at);
  const auto name = e.at("use").get<std::string>();
  const StationTemplate* t = registry.find_object(name);
  if (!t) throw DescriptorError(at + ": no station template \"" + name + "\"");
  ObjectEntry entry{.def = t->def, .from = t, .group = name.substr(0, name.find('/'))};
  entry.def.type = e.value("type", t->def.type);
  entry.def.label = e.value("label", t->def.label);
  if (e.contains("label") && entry.def.block) entry.def.block->label = entry.def.label;  // its block stands for it
  entry.def.description = e.value("description", t->def.description);
  if (e.contains("view")) {
    if (!entry.def.block) throw DescriptorError(at + ": " + name + " has no linked block for view");
    entry.def.block->view = entry.def.block->view.overridden_by(view_from(e.at("view"), at + ".view"));
  }
  const json defaults = e.value("defaults", json::object());
  for (const auto& [id, value] : defaults.items()) {
    auto p = std::ranges::find(entry.def.props, id, &ParamDef::id);
    if (p == entry.def.props.end()) throw DescriptorError(at + ": " + name + " has no property \"" + id + "\"");
    if (p->is_number()) p->default_value = number_of(value);
    else p->default_text = value.get<std::string>();
  }
  // Units of its props and of its linked block's ports.
  apply_units(e, entry.def.props, entry.def.block ? &*entry.def.block : nullptr, at, name);
  return entry;
}

// [board]: the default layout of the Board's grid, in the protocol's shape. Blocks
// are not checked against the catalog (a layout may name monitors the user has not added;
// the UI ignores unknown ones), only its own shape.
void load_board(const json& doc, Catalog& catalog) {
  if (!doc.contains("board")) return;
  const json& d = doc.at("board");
  only_fields(d, {"columns", "tabs", "instruments", "decorations"}, "board");
  json out = json::object();
  int columns = 6;  // the UI's default when none is given
  if (d.contains("columns")) {
    if (!d["columns"].is_number_integer() || d["columns"] < 1 || d["columns"] > 12)
      throw DescriptorError("board.columns must be a whole number from 1 to 12");
    out["columns"] = d["columns"];
    columns = d["columns"].get<int>();
  }
  // Tabs: pages of the Board. An instrument or decoration may name the tab it is on.
  std::set<std::string> tabs;
  if (d.contains("tabs")) {
    if (!d["tabs"].is_array()) throw DescriptorError("board.tabs must be a list of names");
    for (const auto& t : d["tabs"]) {
      if (!t.is_string() || t.get<std::string>().empty()) throw DescriptorError("board.tabs: each tab needs a name");
      if (!tabs.insert(t.get<std::string>()).second)
        throw DescriptorError("board.tabs: \"" + t.get<std::string>() + "\" is twice");
    }
    out["tabs"] = d["tabs"];
  }
  const auto check_tab = [&](const json& e, const std::string& at) {
    if (!e.contains("tab")) return;
    if (!e["tab"].is_string() || !tabs.contains(e["tab"].get<std::string>()))
      throw DescriptorError(at + ": tab must be one of board.tabs" + (tabs.empty() ? " (there are none)" : ""));
  };
  const auto check_at = [&](const json& a, const std::string& at) {
    if (!a.is_array() || a.size() != 2 || !a[0].is_number_integer() || !a[1].is_number_integer() || a[0] < 0 ||
        a[1] < 0)
      throw DescriptorError(at + ": at must be [column, row], whole numbers from 0");
  };
  json instruments = json::array();
  std::set<std::string> seen;
  const json list = d.value("instruments", json::array());
  for (std::size_t i = 0; i < list.size(); ++i) {
    const auto& e = list[i];
    const auto at = "board.instruments[" + integer_text(i) + "]";
    only_fields(e, {"block", "size", "at", "span", "tab", "settings"}, at);
    if (!e.contains("block") || !e["block"].is_string())
      throw DescriptorError(at + ": needs \"block\", a monitor block's id");
    if (!seen.insert(e["block"].get<std::string>()).second)
      throw DescriptorError(at + ": block \"" + e["block"].get<std::string>() + "\" is placed twice");
    json item = {{"block", e["block"]}};
    if (e.contains("size")) {
      const std::string size = e["size"].is_string() ? e["size"].get<std::string>() : "";
      if (size != "compact" && size != "normal" && size != "large" && size != "xlarge")
        throw DescriptorError(at + ": size must be compact, normal, large or xlarge");
      item["size"] = size;
    }
    if (e.contains("at")) {
      check_at(e["at"], at);
      item["at"] = e["at"];
    }
    if (e.contains("span")) {  // a custom size in cells, [columns, rows]
      const json& sp = e["span"];
      if (!sp.is_array() || sp.size() != 2 || !sp[0].is_number_integer() || !sp[1].is_number_integer() ||
          sp[0].get<int>() < 1 || sp[1].get<int>() < 1)
        throw DescriptorError(at + ": span must be [columns, rows], whole numbers from 1");
      item["span"] = sp;
    }
    check_tab(e, at);
    if (e.contains("tab")) item["tab"] = e["tab"];
    if (e.contains(
            "settings")) {  // an instrument's own settings: the toolkit's UI reads them; only the shape is checked here
      if (!e["settings"].is_object()) throw DescriptorError(at + ": settings must be a table");
      item["settings"] = e["settings"];
    }
    instruments.push_back(std::move(item));
  }
  out["instruments"] = std::move(instruments);

  // Decorations: a section (a titled frame), hline and vline (separators), a label (text), the console (#76).
  // They belong to the layout: the Flow still decides which instruments exist.
  if (d.contains("decorations")) {
    if (!d["decorations"].is_array()) throw DescriptorError("board.decorations must be a list");
    json decorations = json::array();
    const auto& dlist = d["decorations"];
    for (std::size_t i = 0; i < dlist.size(); ++i) {
      const auto& e = dlist[i];
      const auto at = "board.decorations[" + integer_text(i) + "]";
      only_fields(e, {"kind", "text", "at", "span", "style", "tab"}, at);
      const std::string kind = e.contains("kind") && e["kind"].is_string() ? e["kind"].get<std::string>() : "";
      // two tiles that only ever said they weren't on the Board yet: a layout that still names one is told what to do
      if (kind == "station" || kind == "controls")
        throw DescriptorError(at + ": nothing draws a \"" + kind + "\" tile on the Board, take it out");
      if (kind != "section" && kind != "hline" && kind != "vline" && kind != "label" && kind != "console")
        throw DescriptorError(at + ": kind must be section, hline, vline, label or console");
      if (!e.contains("at")) throw DescriptorError(at + ": needs \"at\": [column, row]");
      check_at(e["at"], at);
      if (e["at"][0].get<int>() >= columns)
        throw DescriptorError(at + ": at is in column " + integer_text(e["at"][0].get<int>()) + ", past the last of " +
                              integer_text(columns));
      json item = {{"kind", kind}, {"at", e["at"]}};
      const bool line = kind == "hline" || kind == "vline";
      if (e.contains("span")) {
        const auto& span = e["span"];
        if (line) {
          if (!span.is_number_integer() || span < 1)
            throw DescriptorError(at + ": a separator's span is a whole number of cells, from 1");
        } else if (!span.is_array() || span.size() != 2 || !span[0].is_number_integer() ||
                   !span[1].is_number_integer() || span[0] < 1 || span[1] < 1) {
          throw DescriptorError(at + ": a " + kind + "'s span is [columns, rows], whole numbers from 1");
        }
        const int c = e["at"][0].get<int>();
        const int w = line ? (kind == "hline" ? span.get<int>() : 1) : span[0].get<int>();
        if (c + w > columns)
          throw DescriptorError(at + ": spans past the last column (" + integer_text(columns) + "): at column " +
                                integer_text(c) + " it can take " + integer_text(columns - c));
        item["span"] = span;
      } else if (line) {
        throw DescriptorError(at + ": a separator needs a span: how many cells it runs");
      }
      if (e.contains("text")) {
        if (line || kind == "console" || !e["text"].is_string())
          throw DescriptorError(at + (line                ? ": a separator has no text"
                                      : kind == "console" ? ": the console has no text"
                                                          : ": text must be text"));
        item["text"] = e["text"];
      } else if (kind == "label") {
        throw DescriptorError(at + ": a label needs its text");
      }
      if (e.contains("style")) {
        const std::string style = e["style"].is_string() ? e["style"].get<std::string>() : "";
        if (kind != "label") throw DescriptorError(at + ": only a label has a style");
        if (style != "heading" && style != "note") throw DescriptorError(at + ": style must be heading or note");
        item["style"] = style;
      }
      check_tab(e, at);
      if (e.contains("tab")) item["tab"] = e["tab"];
      decorations.push_back(std::move(item));
    }
    out["decorations"] = std::move(decorations);
  }
  catalog.board = out.dump();
}

// [[variables]]: the station's default variables (#36), in the protocol's shape. A type may
// be left out when the value says it (a number, true / false, text; a formula is a number).
void load_variables(const json& doc, Catalog& catalog) {
  if (!doc.contains("variables")) return;
  const json& list = doc.at("variables");
  if (!list.is_array()) throw DescriptorError("variables: a list of [[variables]] tables");
  json out = json::array();
  for (std::size_t i = 0; i < list.size(); ++i) {
    json v = list[i];
    const auto at = "variables[" + integer_text(i) + "]";
    // where a control would show, which nothing ever drew: a file that still says so is told what to do
    for (const char* key : {"exposed", "dock"})
      if (v.is_object() && v.contains(key)) {
        const std::string name = v.contains("name") && v["name"].is_string() ? v["name"].get<std::string>() : "";
        throw DescriptorError(at + (name.empty() ? "" : " (" + name + ")") + ": nothing draws \"" + key +
                              "\", take the line out");
      }
    only_fields(
        v,
        {"name", "type", "value", "expr", "unit", "min", "max", "step", "whole", "options", "note", "group", "tunable"},
        at);
    if (!v.contains("type")) {
      const json& value = v.value("value", json());
      v["type"] = v.contains("expr") || value.is_number() ? "number" : value.is_boolean() ? "boolean" : "text";
    }
    out.push_back(std::move(v));
  }
  try {
    const Variables check(out);
  } catch (const VariableError& err) {
    throw DescriptorError(std::string("variables: ") + err.what());
  }
  catalog.variables = out.dump();
}

// A block's settings that it has no more (BlockDef::gone_params), left out of what was saved with it. `said` takes one
// line for a block, naming those that may have mattered: all but null, "", auto, 0, start = zero, realize = solver where
// the block computes as it did (it has a domain or a sample_time: a Derivative started from zero then), and the solver
// and realize of a block that works in samples and always did (flow/replaced.ts says the same on the page).
template <class Json>
void drop_gone(Json& node, const BlockDef& def, std::vector<std::string>* said) {
  if (def.gone_params.empty() || !node.contains("params") || !node["params"].is_object()) return;
  auto& params = node["params"];
  const Json saved = params;
  const auto is = [&](const char* id, const char* value) { return saved.contains(id) && saved[id] == value; };
  const auto has = [&](const char* id) { return std::ranges::find(def.params, id, &ParamDef::id) != def.params.end(); };
  // in samples, and always was: z, or a filter with a sample_time it didn't integrate
  const Json every = saved.value("sample_time", Json()), realize = saved.value("realize", Json());
  const bool samples = has("domain") ? is("domain", "z")
                                     : has("sample_time") && every.is_number() && every > 0 &&
                                           (realize.is_null() || (realize.is_string() && realize != "solver"));
  std::vector<std::string> drop = def.gone_params;
  // where realize goes, sample_time stays unless the block surely doesn't sample
  if (saved.contains("realize") && std::ranges::find(def.gone_params, "realize") != def.gone_params.end() &&
      (has("domain") ? !saved.contains("domain") || is("domain", "s") : is("realize", "solver")))
    drop.push_back("sample_time");
  const std::string id = node.contains("id") && node["id"].is_string() ? node["id"].template get<std::string>() : "";
  std::string named;
  int count = 0;
  for (const auto& key : drop) {
    if (!params.erase(key)) continue;
    const Json& value = saved[key];
    if (value.is_null() || value == "" || value == "auto" || value == 0 ||
        (key == "realize" && value == "solver" && (has("domain") || has("sample_time"))) ||
        (key == "start" && value == "zero") || (key == "sample_time" && is("realize", "solver")) ||
        (samples && (key == "solver" || key == "realize")))
      continue;
    std::string shown = value.is_string() ? value.template get<std::string>() : value.dump();
    for (const auto& [field, before] : {std::pair{"var", "the variable "}, std::pair{"expr", ""}})
      if (value.is_object() && value.contains(field) && value[field].is_string())
        shown = before + value[field].template get<std::string>();
    named += (named.empty() ? "" : ", ") + id + "." + key + " = " + shown;
    ++count;
  }
  if (said && count) said->push_back(named + ": the block has " + (count == 1 ? "it" : "them") + " no more");
}

// A block that replaces the type a saved node has, and what that type was to it.
struct Replacing {
  const CatalogEntry* entry = nullptr;
  const Replaced* was = nullptr;
};

// Which of them `node` is, where two blocks replace one type (two toolkits' "save"): the first with the ports its wires
// are on and its settings, else the first with those ports, else the first.
template <class Json>
Replacing meant(const Json& graph, const Json& node, const std::vector<Replacing>& all) {
  if (all.size() == 1) return all.front();
  const auto id = node.value("id", Json());
  std::set<std::string> inputs, outputs;
  if (graph.contains("edges") && graph["edges"].is_array())
    for (const auto& e : graph["edges"])
      for (const auto& [end, ports] : {std::pair{"to", &inputs}, std::pair{"from", &outputs}}) {
        if (!e.is_object() || !e.contains(end)) continue;
        const auto& at = e[end];
        if (at.is_array() && at.size() == 2 && at[0] == id && at[1].is_string())
          ports->insert(at[1].template get<std::string>());
      }
  const auto has = [](const auto& list, const std::string& name) {
    return std::ranges::any_of(list, [&](const auto& one) { return one.id == name; });
  };
  const auto wired = [&](const Replacing& r) {
    return std::ranges::all_of(inputs, [&](const std::string& port) { return has(r.entry->def.inputs, port); }) &&
           std::ranges::all_of(outputs, [&](const std::string& port) { return has(r.entry->def.outputs, port); });
  };
  const auto set = [&](const Replacing& r) {
    if (!node.contains("params") || !node["params"].is_object()) return true;
    for (const auto& [param, value] : node["params"].items())
      if (!has(r.entry->def.params, param)) return false;
    return true;
  };
  for (const auto& r : all)
    if (wired(r) && set(r)) return r;
  const auto first = std::ranges::find_if(all, wired);
  return first == all.end() ? all.front() : *first;
}

// with_replaced, on either kind of JSON.
template <class Json>
void read_replaced(Json& graph, const Catalog& catalog, std::vector<std::string>* said = nullptr) {
  if (!graph.is_object() || !graph.contains("nodes") || !graph["nodes"].is_array()) return;
  for (auto& n : graph["nodes"]) {
    if (!n.is_object() || !n.contains("type") || !n["type"].is_string()) continue;
    const auto type = n["type"].template get<std::string>();
    if (const auto* entry = catalog.find(type)) drop_gone(n, entry->def, said);
    // An entry of that type is the block meant; only its own list says what is saved with it.
    const auto* own = catalog.find(type);
    std::vector<Replacing> all;
    for (const auto& entry : catalog.entries)
      if (!own || own == &entry)
        for (const auto& r : entry.def.replaces)
          if (r.type() == type) all.push_back({&entry, &r});
    if (all.empty()) continue;
    const auto [now, was] = meant(graph, n, all);
    n["type"] = now->def.type;
    if (!n.contains("params") || !n["params"].is_object()) n["params"] = Json::object();
    auto& params = n["params"];
    for (const auto& [before, id] : was->params) {
      if (!params.contains(before)) continue;
      if (!params.contains(id)) params[id] = params[before];
      params.erase(before);
    }
    if (!was->form.empty() && !params.contains("form")) params["form"] = was->form;
  }
}

// [graph] and [station]: the starters, in the protocol's shapes, checked against the
// catalog so a typo fails at load, not when the UI opens.
void load_starters(const json& doc, Catalog& catalog) {
  json graph = doc.value("graph", json::object());
  only_fields(graph, {"flow", "nodes", "edges", "groups"}, "graph");
  const json groups = doc.value("graph", json::object()).value("groups", json::array());
  const json flow = graph.value("flow", json());
  graph = {{"nodes", graph.value("nodes", json::array())}, {"edges", graph.value("edges", json::array())}};
  // The sheet's flow type (#9), if the starter says.
  if (!flow.is_null()) {
    if (!flow.is_string() || !is_flow_type(flow.get<std::string>()))
      throw DescriptorError("graph.flow must be a flow type: signal, step, state or model");
    graph = {{"flow", flow}, {"nodes", graph["nodes"]}, {"edges", graph["edges"]}};
  }
  read_replaced(graph, catalog);
  std::set<std::string> ids;
  for (std::size_t i = 0; i < graph["nodes"].size(); ++i) {
    auto& n = graph["nodes"][i];
    const auto at = "graph.nodes[" + integer_text(i) + "]";
    only_fields(n, {"id", "type", "params", "pos", "ports"}, at);
    if (n.contains("ports")) only_fields(n["ports"], {"left", "right", "top", "bottom"}, at + ".ports");
    if (!n.contains("id") || !n.contains("type")) throw DescriptorError(at + ": needs an id and a type");
    const auto type = n["type"].get<std::string>();
    if (!catalog.find(type)) {
      if (catalog.missing_imports.empty()) {
        throw DescriptorError(at + ": no block type \"" + type + "\" in this catalog");
      }
    }
    if (!ids.insert(n["id"].get<std::string>()).second) throw DescriptorError(at + ": duplicate id");
    if (!n.contains("params")) n["params"] = json::object();
  }
  // Groups: a visual frame, or a story (one step of a Step flow). Its id is also a node id
  // for step wires (its ports: in, next).
  for (std::size_t i = 0; i < groups.size(); ++i) {
    const auto& g = groups[i];
    const auto at = "graph.groups[" + integer_text(i) + "]";
    only_fields(
        g, {"id", "kind", "label", "nodes", "parent", "collapsed", "pos", "params", "ports", "release", "expose"}, at);
    if (g.contains("ports")) only_fields(g["ports"], {"left", "right", "top", "bottom"}, at + ".ports");
    if (!g.contains("id") || !g.contains("nodes")) throw DescriptorError(at + ": needs an id and nodes");
    const auto kind = g.value("kind", std::string{"visual"});
    if (kind != "visual" && kind != "subsystem" && kind != "story")
      throw DescriptorError(at + ": kind must be subsystem, story or visual");
    if (!ids.insert(g["id"].get<std::string>()).second) throw DescriptorError(at + ": duplicate id");
    for (const auto& n : g["nodes"])
      if (!ids.contains(n.get<std::string>())) throw DescriptorError(at + ": no node \"" + n.get<std::string>() + "\"");
    // Ports the group shows as a block even with no wire: { side: "in" | "out", to: [node, port] }.
    for (const auto& x : g.value("expose", json::array())) {
      if (kind == "visual") throw DescriptorError(at + ": only a subsystem or story exposes ports");
      only_fields(x, {"side", "to"}, at + ".expose");
      const auto side = x.value("side", std::string{});
      if (side != "in" && side != "out") throw DescriptorError(at + ".expose: side must be in or out");
      if (!x.contains("to") || !x["to"].is_array() || x["to"].size() != 2 || !x["to"][0].is_string() ||
          !x["to"][1].is_string())
        throw DescriptorError(at + ".expose: to is [node, port]");
      if (!ids.contains(x["to"][0].get<std::string>()))
        throw DescriptorError(at + ".expose: no node \"" + x["to"][0].get<std::string>() + "\"");
    }
    // A story's outputs that drop when it ends: [node, port], each a block of the story.
    for (const auto& r : g.value("release", json::array())) {
      if (kind != "story") throw DescriptorError(at + ": only a story releases outputs");
      if (!r.is_array() || r.size() != 2 || !r[0].is_string() || !r[1].is_string())
        throw DescriptorError(at + ": release lists outputs as [node, port]");
      if (!std::ranges::any_of(g["nodes"], [&](const json& n) { return n == r[0]; }))
        throw DescriptorError(at + ": releases " + r[0].get<std::string>() + "." + r[1].get<std::string>() +
                              ", which isn't in the story");
    }
  }
  // Nesting: a group's parent is another group, and no group ends up inside itself.
  std::map<std::string, std::string> parent_of;
  for (const auto& g : groups)
    if (g.contains("parent")) parent_of[g["id"].get<std::string>()] = g["parent"].get<std::string>();
  for (std::size_t i = 0; i < groups.size(); ++i) {
    const auto at = "graph.groups[" + integer_text(i) + "]";
    auto id = groups[i]["id"].get<std::string>();
    for (std::size_t depth = 0; parent_of.contains(id); ++depth) {
      const auto& up = parent_of.at(id);
      if (!std::ranges::any_of(groups, [&](const json& g) { return g["id"] == up; }))
        throw DescriptorError(at + ": no group \"" + up + "\" for its parent");
      if (depth >= groups.size()) throw DescriptorError(at + ": is inside itself (its parents go round)");
      id = up;
    }
  }
  for (std::size_t i = 0; i < graph["edges"].size(); ++i) {
    const auto& e = graph["edges"][i];
    const auto at = "graph.edges[" + integer_text(i) + "]";
    only_fields(e, {"from", "to"}, at);
    for (const char* end : {"from", "to"}) {
      if (!e.contains(end) || e[end].size() != 2) throw DescriptorError(at + ": " + end + " must be [node, port]");
      if (!ids.contains(e[end][0].get<std::string>()))
        throw DescriptorError(at + ": no node \"" + e[end][0].get<std::string>() + "\"");
    }
  }
  if (!groups.empty()) graph["groups"] = groups;
  if (auto mismatch = flow_mismatch(graph, catalog)) throw DescriptorError("graph: " + mismatch->message);
  catalog.graph = graph.dump();

  if (!doc.contains("station")) return;
  json station = doc.at("station");
  only_fields(station, {"view", "page", "objects", "visible", "orientation"}, "station");
  catalog.station_view = station.value("view", std::string{"scene"});
  catalog.station_page = station.value("page", std::string{});
  catalog.station_visible = station.value("visible", true);
  if (catalog.station_view != "scene" && catalog.station_view != "graph" && catalog.station_view != "web")
    throw DescriptorError("station.view must be scene, graph or web, not \"" + catalog.station_view + "\"");
  if (station.contains("orientation")) {
    if (!station["orientation"].is_string()) throw DescriptorError("station.orientation must be cube or axes");
    catalog.station_orientation = station["orientation"].get<std::string>();
    if (catalog.station_orientation != "cube" && catalog.station_orientation != "axes")
      throw DescriptorError("station.orientation must be cube or axes, not \"" + catalog.station_orientation + "\"");
    if (catalog.station_view != "scene")
      throw DescriptorError("station.orientation is only supported when station.view is \"scene\"");
  }
  if ((catalog.station_view == "web") != !catalog.station_page.empty())
    throw DescriptorError("station: a web station needs a page (and only a web station has one)");
  if (catalog.station_page.find("..") != std::string::npos || catalog.station_page.starts_with('/'))
    throw DescriptorError("station.page must be a path inside the station's folder");
  station = {{"objects", station.value("objects", json::array())}};
  for (std::size_t i = 0; i < station["objects"].size(); ++i) {
    auto& o = station["objects"][i];
    const auto at = "station.objects[" + integer_text(i) + "]";
    only_fields(o, {"id", "type", "props", "links", "pos"}, at);
    if (!o.contains("id") || !o.contains("type")) throw DescriptorError(at + ": needs an id and a type");
    if (!catalog.find_object(o["type"].get<std::string>())) {
      if (catalog.missing_imports.empty()) {
        throw DescriptorError(at + ": no station object type \"" + o["type"].get<std::string>() + "\"");
      }
    }
    if (!o.contains("props")) o["props"] = json::object();
  }
  std::set<std::string> object_ids;
  for (const auto& o : station["objects"]) object_ids.insert(o["id"].get<std::string>());
  for (const auto& o : station["objects"]) {
    const ObjectEntry* entry = catalog.find_object(o["type"].get<std::string>());
    if (!entry) continue;
    const auto& slots = entry->def.links;
    const json links = o.value("links", json::object());  // a copy: keep it alive while iterating
    for (const auto& [slot, target] : links.items()) {
      const auto at = "station object " + o["id"].get<std::string>();
      if (std::ranges::find(slots, slot) == slots.end()) throw DescriptorError(at + ": no link slot \"" + slot + "\"");
      if (!object_ids.contains(target.get<std::string>()))
        throw DescriptorError(at + ": link " + slot + " names " + target.get<std::string>() +
                              ", which isn't on the station");
    }
  }
  catalog.station = station.dump();
}

Values resolve(const BlockDef& def, const Values& params) {
  Values resolved;
  for (const auto& p : def.params) {
    if (p.is_number()) resolved[p.id] = get_or(params, p.id, p.default_value);
  }
  return resolved;
}

// The entry's config plus its text params, given or default.
Config resolve_text(const BlockDef& def, const Config& config, const Config& text) {
  Config resolved = config;
  for (const auto& p : def.params) {
    if (p.is_number()) continue;
    auto it = text.find(p.id);
    resolved[p.id] = it == text.end() ? p.default_text : it->second;
  }
  return resolved;
}

}  // namespace

namespace {

// Numbers for every number param, and each enum's index in its options (an enum's name
// is in `text`). A name that isn't an option is an error.
Values with_enums(const BlockDef& def, Values values, const Config& text) {
  for (const auto& p : def.params) {
    if (p.type != "enum") continue;
    const auto name = text.at(p.id);
    const int i = p.option(name);
    if (i < 0) {
      std::string known;
      for (const auto& o : p.options) known += (known.empty() ? "" : ", ") + o;
      throw std::invalid_argument(p.id + " is \"" + name + "\", not one of: " + known);
    }
    values[p.id] = static_cast<double>(i);
  }
  return values;
}

}  // namespace

std::unique_ptr<Block> CatalogEntry::make(const Values& params, const Config& text) const {
  if (!from) throw std::logic_error("\"" + def.type + "\" is a linked block: its station object acts for it");
  if (!from->make) throw std::logic_error("\"" + def.type + "\" is a step block: use make()");
  const auto [resolved, t] = settings(params, text);
  auto block = from->make(resolved, t);
  if (block) set_instance_ports(*block, def, resolved, t);  // as this entry's instance has them (#258)
  return block;
}

std::pair<Values, Config> CatalogEntry::settings(const Values& params, const Config& text) const {
  const BlockDef shape = in_form(def, text);
  Config t = resolve_text(shape, config, text);
  Values resolved = with_enums(shape, resolve(shape, params), t);
  return {std::move(resolved), std::move(t)};
}

std::unique_ptr<Step> CatalogEntry::make_step(const Values& params, const Config& text) const {
  if (!from) throw std::logic_error("\"" + def.type + "\" is a linked block: its station object acts for it");
  if (!from->make_step) throw std::logic_error("\"" + def.type + "\" is a signal block: use make()");
  const BlockDef shape = in_form(def, text);
  const Config t = resolve_text(shape, config, text);
  return from->make_step(with_enums(shape, resolve(shape, params), t), t);
}

std::unique_ptr<StationObject> ObjectEntry::make(const Values& props) const {
  Values resolved;
  for (const auto& p : def.props) {
    if (p.is_number()) resolved[p.id] = get_or(props, p.id, p.default_value);
    else resolved[p.id] = get_text(props, p.id, p.default_text);
  }
  return from->make(resolved);
}

const ObjectEntry* Catalog::find_object(std::string_view type) const {
  auto it = std::ranges::find(objects, type, [](const ObjectEntry& e) -> const std::string& { return e.def.type; });
  return it == objects.end() ? nullptr : &*it;
}

const CatalogEntry* Catalog::find(std::string_view type) const {
  auto it = std::ranges::find(entries, type, [](const CatalogEntry& e) -> const std::string& { return e.def.type; });
  return it == entries.end() ? nullptr : &*it;
}

Catalog load_descriptor(std::string_view toml_text, const Registry& registry, const DescriptorOptions& options) {
  json doc;
  try {
    doc = to_json(toml::parse(toml_text));
  } catch (const toml::parse_error& err) {
    throw DescriptorError("not valid TOML: " + at_line(err.source()) + ": " + std::string(err.description()));
  }
  only_fields(doc,
              {"domain", "import", "toolkit", "toolkits", "blocks", "objects", "graph", "station", "board", "variables",
               "connectors", "flows"},
              "descriptor");

  Catalog catalog;
  catalog.domain = doc.value("domain", std::string{});
  const json blocks = doc.value("blocks", json::array());
  for (std::size_t i = 0; i < blocks.size(); ++i) {
    const auto& e = blocks[i];
    const auto at = where(i, e);
    try {
      if (!e.contains("use"))
        throw DescriptorError(at +
                              ": needs \"use\": a domain defines its own blocks in code and registers them "
                              "(GUIDELINES §6); a descriptor only picks and customises templates");
      auto entry = from_template(e, at, registry);
      if (e.contains("params")) entry.group = catalog.domain;  // a definition of the domain's own
      if (catalog.find(entry.def.type)) throw DescriptorError(at + ": duplicate type \"" + entry.def.type + "\"");
      catalog.entries.push_back(std::move(entry));
    } catch (const json::exception& err) {
      throw DescriptorError(at + ": " + err.what());
    }
  }

  // Station objects, and the linked block each one spawns.
  auto add_object = [&](ObjectEntry object, const std::string& at) {
    if (catalog.find_object(object.def.type))
      throw DescriptorError(at + ": duplicate object type \"" + object.def.type + "\"");
    if (object.def.block) {
      if (catalog.find(object.def.block->type))
        throw DescriptorError(at + ": linked block type \"" + object.def.block->type + "\" is already a block");
      catalog.entries.push_back(linked_entry(object.def, object.group));
    }
    catalog.objects.push_back(std::move(object));
  };
  const json objects = doc.value("objects", json::array());
  for (std::size_t i = 0; i < objects.size(); ++i) {
    const auto& e = objects[i];
    const auto at =
        "objects[" + integer_text(i) + "]" +
        (e.contains("use") || e.contains("type") ? " (" + e.value("type", e.value("use", std::string{})) + ")" : "");
    try {
      if (!e.contains("use"))
        throw DescriptorError(at + ": needs \"use\": a domain defines its own station objects in code (GUIDELINES §6)");
      add_object(object_from_template(e, at, registry), at);
    } catch (const json::exception& err) {
      throw DescriptorError(at + ": " + err.what());
    }
  }

  // Whole packages: every template under its default type, unless an entry above already
  // has that type (a customised `use` wins). Station templates come along too.
  // The domain's own package (templates registered in code under "<domain>/…") comes first,
  // without being listed.
  std::vector<std::string> group_order{catalog.domain};
  std::vector<std::string> imports;
  if (!catalog.domain.empty() &&
      (!registry.package(catalog.domain).empty() || !registry.objects(catalog.domain).empty() ||
       !registry.connectors(catalog.domain).empty() || !registry.analyses(catalog.domain).empty()))
    imports.push_back(catalog.domain);
  auto add_import_name = [&](const std::string& name) {
    if (name == "__all__") {
      // Add all packages from registry (all built-in packages) and optional toolkits
      for (const auto& pkg : registry.packages()) {
        if (pkg != catalog.domain && std::ranges::find(imports, pkg) == imports.end()) {
          imports.push_back(pkg);
        }
      }
      for (const auto& opt : options.optional_imports) {
        if (opt != "__all__" && opt != catalog.domain && std::ranges::find(imports, opt) == imports.end()) {
          imports.push_back(opt);
        }
      }
    } else if (name != catalog.domain && std::ranges::find(imports, name) == imports.end()) {
      imports.push_back(name);
    }
  };

  for (const char* key : {"import", "toolkit", "toolkits"}) {
    if (!doc.contains(key)) continue;
    if (doc[key].is_array()) {
      for (const auto& item : doc[key]) {
        if (item.is_string()) add_import_name(item.get<std::string>());
      }
    } else if (doc[key].is_string()) {
      add_import_name(doc[key].get<std::string>());
    }
  }
  // A subsystem's or story's In and Out blocks: any flow can group blocks, so every catalog that
  // has blocks has them, last.
  if (!imports.empty() && !registry.package("group").empty() && std::ranges::find(imports, "group") == imports.end())
    imports.push_back("group");
  // The built-in continuous and discrete blocks (#126: Integrator, PID, Zero-order hold, Relay…), first
  // whatever the import order: a toolkit's block of the same type (the control toolkit had these) is
  // skipped, and says so.
  for (const char* builtin : {"discrete", "continuous"})
    if (!imports.empty() && !registry.package(builtin).empty()) {
      std::erase(imports, builtin);
      imports.insert(imports.begin(), builtin);
    }
  // A toolkit is a package that doesn't come with the engine, and isn't the station's own. Two of them may each have a
  // block of one type (opencv's and meshop's "save"): both are kept, and named after their toolkit below.
  const auto shipped = builtins().packages();
  const auto toolkit = [&](const std::string& package) {
    return package != catalog.domain && std::ranges::find(shipped, package) == shipped.end();
  };
  std::vector<std::size_t> of_toolkits;  // the entries imported whole from one
  for (const auto& package : imports) {
    const auto templates = registry.package(package);
    const auto station = registry.objects(package);
    const auto conns = registry.connectors(package);
    const auto analyses = registry.analyses(package);
    if (templates.empty() && station.empty() && conns.empty() && analyses.empty()) {
      if (std::ranges::find(options.optional_imports, package) != options.optional_imports.end()) {
        catalog.missing_imports.push_back(package);
        continue;
      }
      std::string known;
      for (const auto& k : registry.packages()) known += (known.empty() ? "" : ", ") + k;
      throw DescriptorError("import: no package \"" + package + "\" (known: " + known + ")");
    }
    if (package != catalog.domain) group_order.push_back(package);
    for (const Template* t : templates) {
      if (t->abstract) continue;  // a parent only
      if (const auto* had = catalog.find(t->def.type)) {
        if ((had->group == "continuous" || had->group == "discrete") && package != had->group)
          // nan-ok: names only, no number
          std::cerr << package << "'s " << t->def.type << " is built in now: the engine's is used (" << t->name
                    << " is skipped)\n";
        const auto other = static_cast<std::size_t>(had - catalog.entries.data());
        if (!toolkit(package) || had->group == package || !std::ranges::binary_search(of_toolkits, other)) continue;
      }
      if (toolkit(package)) of_toolkits.push_back(catalog.entries.size());
      catalog.entries.push_back({.def = t->def, .from = t, .config = t->config, .group = package});
    }
    for (const StationTemplate* t : station) {
      if (catalog.find_object(t->def.type)) continue;
      add_object({.def = t->def, .from = t, .group = package}, "import " + package);
    }
    for (const ConnectorEntry* c : conns) {
      if (!catalog.connectors.is_object()) catalog.connectors = nlohmann::json::object();
      catalog.connectors[c->name] = c->def;
    }
    for (const AnalysisTemplate* a : analyses) catalog.analyses.push_back(a);
  }
  // "save" of two toolkits is "opencv_save" and "meshop_save", and what was saved as "save" is read as the one it was
  // (read_replaced). Each toolkit block also reads what was saved under its toolkit's name for it, so a flow made with
  // both opens where only one of them is.
  std::map<std::string, int> named;
  for (const auto& e : catalog.entries) ++named[e.def.type];
  for (const std::size_t i : of_toolkits) {
    auto& def = catalog.entries[i].def;
    const std::string package = catalog.entries[i].group, type = def.type;
    auto before = def.replaces;
    before.push_back({.name = package + "/" + type});
    if (named[type] > 1) {
      def.type = package + "_" + type;
      def.replaces.push_back(before.back());
    }
    for (auto& r : before) {
      r.name = package + "/" + package + "_" + r.type();
      if (r.type() != def.type) def.replaces.push_back(std::move(r));
    }
  }
  // A block that took over one of an imported package's comes along without its own package: a station with math and
  // not base still sets a matrix, with Constant.
  for (const Template* t : registry.all()) {
    const bool wanted = std::ranges::any_of(t->def.replaces, [&](const Replaced& r) {
      return std::ranges::find(imports, r.name.substr(0, r.name.find('/'))) != imports.end();
    });
    if (wanted && !t->abstract && !catalog.find(t->def.type))
      catalog.entries.push_back(
          {.def = t->def, .from = t, .config = t->config, .group = t->name.substr(0, t->name.find('/'))});
  }
  if (doc.contains("connectors")) {
    const json& ctable = doc.at("connectors");
    if (!ctable.is_object()) throw DescriptorError("connectors must be a table");
    if (!catalog.connectors.is_object()) catalog.connectors = nlohmann::json::object();
    for (const auto& [name, def] : ctable.items()) {
      if (!def.is_object()) throw DescriptorError("connectors." + name + " must be a table");
      catalog.connectors[name] = nlohmann::json::parse(def.dump());
    }
  }
  // Palette order: the domain's own blocks, then each imported package in import order
  // (customised entries join their package), then packages used but not imported, then group (In, Out).
  auto rank = [&](const CatalogEntry& e) {
    if (e.group == "group") return group_order.size() + 1;
    auto it = std::ranges::find(group_order, e.group);
    return it == group_order.end() ? group_order.size() : static_cast<std::size_t>(it - group_order.begin());
  };
  std::ranges::stable_sort(catalog.entries, {}, rank);
  std::ranges::stable_sort(catalog.objects, {}, [&](const ObjectEntry& o) {
    auto it = std::ranges::find(group_order, o.group);
    return it == group_order.end() ? group_order.size() : static_cast<std::size_t>(it - group_order.begin());
  });
  if (catalog.entries.empty() && catalog.objects.empty())
    throw DescriptorError(
        "descriptor: the catalog is empty: import packages, use templates, or register the domain's "
        "own under the package \"" +
        catalog.domain + "\"");
  // The flow types a sheet may be (#9): the descriptor's, else a Signal flow and every one
  // a block names.
  if (doc.contains("flows")) {
    catalog.flows = flows_from(doc.at("flows"), "descriptor");
  } else {
    // A story in the starter graph runs as a step, so the starter may be a Step flow too.
    const bool starter_story =
        std::ranges::any_of(doc.value("graph", json::object()).value("groups", json::array()),
                            [](const json& g) { return g.value("kind", std::string{}) == "story"; });
    for (const auto& flow : flow_types())
      if (flow == "signal" || (flow == "step" && starter_story) ||
          std::ranges::any_of(catalog.entries, [&](const CatalogEntry& e) {
            return std::ranges::find(e.def.flows, flow) != e.def.flows.end();
          }))
        catalog.flows.push_back(flow);
  }
  load_board(doc, catalog);
  load_variables(doc, catalog);
  load_starters(doc, catalog);
  // The starters' references (#36) resolve against the defaults, or the descriptor is wrong.
  try {
    const Variables vars(catalog.variables.empty() ? json() : json::parse(catalog.variables));
    resolve_graph(json::parse(catalog.graph), catalog, vars);
    if (!catalog.station.empty()) resolve_station(json::parse(catalog.station), catalog, vars);
  } catch (const VariableError& err) {
    throw DescriptorError(std::string("starter: ") + err.what());
  }
  return catalog;
}

void define_blocks(Registry& registry, const std::string& package, std::string_view toml_text) {
  json doc;
  try {
    doc = to_json(toml::parse(toml_text));
  } catch (const toml::parse_error& err) {
    throw DescriptorError(package + " definitions: not valid TOML: " + at_line(err.source()) + ": " +
                          std::string(err.description()));
  }
  only_fields(doc, {"blocks"}, package + " definitions");
  const json blocks = doc.value("blocks", json::array());
  for (std::size_t i = 0; i < blocks.size(); ++i) {
    const auto at = package + " " + where(i, blocks[i]);
    if (!blocks[i].contains("use") || !blocks[i].contains("type"))
      throw DescriptorError(at + ": needs \"use\" (its parent) and \"type\"");
    const auto entry = from_template(blocks[i], at, registry);
    Template child = *entry.from;  // the parent's behaviour…
    child.name = package + "/" + entry.def.type;
    child.def = entry.def;  // …with this definition
    child.config = entry.config;
    child.abstract = false;
    registry.add(std::move(child));
  }
}

std::string descriptor_domain(std::string_view toml_text) {
  try {
    const auto doc = toml::parse(toml_text);
    return doc["domain"].value_or(std::string{});
  } catch (const toml::parse_error& err) {
    throw DescriptorError("not valid TOML: " + at_line(err.source()) + ": " + std::string(err.description()));
  }
}

namespace {
std::optional<std::string>& handed_in() {
  static std::optional<std::string> text;
  return text;
}
}  // namespace

void set_descriptor_text(std::optional<std::string> text) { handed_in() = std::move(text); }

Catalog load_descriptor_file(const std::filesystem::path& path, const Registry& registry,
                             const DescriptorOptions& options) {
  if (const auto& text = handed_in()) {  // a station module's (#256): no file, no page
    Catalog catalog = load_descriptor(*text, registry, options);
    catalog.dir = path.parent_path();
    return catalog;
  }
  std::ifstream in(path);
  if (!in) throw DescriptorError("cannot open " + path.string());
  std::stringstream text;  // nan-ok: a file's text read whole, no number written
  text << in.rdbuf();
  Catalog catalog = load_descriptor(text.str(), registry, options);
  catalog.dir = std::filesystem::absolute(path).parent_path();
  if (!catalog.station_page.empty() && !std::filesystem::is_regular_file(catalog.dir / catalog.station_page))
    throw DescriptorError("station.page: no file " + (catalog.dir / catalog.station_page).string());
  return catalog;
}

nlohmann::json with_replaced(nlohmann::json graph, const Catalog& catalog, std::vector<std::string>* said) {
  read_replaced(graph, catalog, said);
  return graph;
}

void read_matrix_variables(const nlohmann::json& graph, const nlohmann::json& station, const Catalog& catalog,
                           nlohmann::json& variables) {
  std::set<std::string> matrices, others;  // the variables a matrix setting reads, and those anything else reads
  const auto read = [&](const nlohmann::json& values, const std::vector<ParamDef>& defs) {
    if (!values.is_object()) return;
    for (const auto& [id, value] : values.items()) {
      const auto def = std::ranges::find(defs, id, &ParamDef::id);
      const std::string type = def == defs.end() ? std::string{} : def->type;
      if (value.is_object() && value.contains("var") && value["var"].is_string())
        (type == "matrix" ? matrices : others).insert(value["var"].get<std::string>());
      else if (type == "variable" && value.is_string())  // a block that takes a variable by its name
        others.insert(value.get<std::string>());
    }
  };
  for (const auto& n : graph.value("nodes", nlohmann::json::array())) {
    if (!n.contains("params") || !n["params"].is_object()) continue;
    const auto* entry = catalog.find(n.value("type", std::string{}));
    const auto form = n["params"].find("form");
    const bool named = form != n["params"].end() && form->is_string();
    read(n["params"], entry ? in_form(entry->def, named ? form->get<std::string>() : std::string{}).params
                            : std::vector<ParamDef>{});
  }
  const auto objects =
      station.is_object() ? station.value("objects", nlohmann::json::array()) : nlohmann::json::array();
  for (const auto& o : objects) {
    if (!o.contains("props")) continue;
    const auto* entry = catalog.find_object(o.value("type", std::string{}));
    read(o["props"], entry ? entry->def.props : std::vector<ParamDef>{});
  }
  for (auto& v : variables) {
    const auto name = v.value("name", std::string{});
    if (!matrices.contains(name) || others.contains(name) || !v.contains("value") || !v["value"].is_string() ||
        v.value("type", std::string{"text"}) != "text")
      continue;
    try {
      parse_matrix_rows(v["value"].get<std::string>(), name);
      v["type"] = "matrix";
    } catch (const std::invalid_argument&) {  // no matrix: the setting says so
    }
  }
}

std::optional<FlowMismatch> flow_mismatch(const nlohmann::json& graph, const Catalog& catalog) {
  if (!graph.is_object() || !graph.contains("flow")) return std::nullopt;
  const auto& f = graph.at("flow");
  if (!f.is_string() || !is_flow_type(f.get<std::string>()))
    return FlowMismatch{"", "the sheet's flow type must be signal, step, state or model"};
  const auto flow = f.get<std::string>();
  if (std::ranges::find(catalog.flows, flow) == catalog.flows.end())
    return FlowMismatch{"", "this sheet is a " + flow_label(flow) + ", which this station doesn't offer (it offers a " +
                                flows_label(catalog.flows) + ")"};
  // The story a block is in, if any, through the groups around it (a subsystem in a story too).
  std::map<std::string, std::string> group_of, parent_of, kind_of;
  for (const auto& g : graph.value("groups", nlohmann::json::array())) {
    if (!g.is_object() || !g.contains("id") || !g["id"].is_string()) continue;
    const auto id = g["id"].get<std::string>();
    kind_of[id] = g.value("kind", std::string{"visual"});
    if (g.contains("parent") && g["parent"].is_string()) parent_of[id] = g["parent"].get<std::string>();
    for (const auto& n : g.value("nodes", nlohmann::json::array()))
      if (n.is_string()) group_of[n.get<std::string>()] = id;
  }
  const auto story_around = [&](const std::string& node) -> std::string {
    auto it = group_of.find(node);
    if (it == group_of.end()) return {};
    std::string g = it->second;
    for (std::size_t up = 0; up <= kind_of.size(); ++up) {  // bounded: parents may go round
      if (auto k = kind_of.find(g); k != kind_of.end() && k->second == "story") return g;
      auto p = parent_of.find(g);
      if (p == parent_of.end()) break;
      g = p->second;
    }
    return {};
  };
  for (const auto& n : graph.value("nodes", nlohmann::json::array())) {
    if (!n.is_object() || !n.contains("type") || !n["type"].is_string()) continue;
    if (n.value("commented", false) && n.value("comment_mode", std::string{"out"}) == "out") continue;  // not run
    const auto* entry = catalog.find(n["type"].get<std::string>());
    if (!entry) continue;  // an unknown type: the graph's own check reports it
    const auto id = n.value("id", std::string{});
    const auto story = story_around(id);
    const std::string sheet = story.empty() ? flow : "signal";
    // A signal/step sheet is mixed: it takes the other layer too (step paths on a Signal flow,
    // signal helpers on a Step flow). A story is its own Signal flow and does not.
    const bool mixed =
        story.empty() && ((flow == "signal" && std::ranges::find(entry->def.flows, "step") != entry->def.flows.end()) ||
                          (flow == "step" && std::ranges::find(entry->def.flows, "signal") != entry->def.flows.end()));
    if (works_in(entry->def, sheet) || mixed) continue;
    const auto& works = entry->def.flows;
    const std::string what = "block " + id + " (" + entry->def.label + ") works only in a " + flows_label(works);
    if (!story.empty())
      return FlowMismatch{id, what + ", not in story " + story + ": a story runs its blocks as a Signal flow"};
    return FlowMismatch{id, what + ", not on this " + flow_label(flow) + " sheet: remove it, or make the sheet a " +
                                flow_label(works.front())};
  }
  return std::nullopt;
}

std::string catalog_message(const Catalog& catalog, int indent) {
  auto ports = [](const std::vector<PortDef>& list) {
    json out = json::array();
    for (const auto& p : list) {
      json port = {{"id", p.id}, {"type", p.type}};
      if (!p.unit.empty()) port["unit"] = p.unit;
      if (p.dimension) port["dimension"] = *p.dimension;
      if (p.broadcast) port["broadcast"] = true;
      if (!p.if_param.empty()) port["if"] = p.if_param;
      if (p.matrix) port["matrix"] = true;
      if (p.stand_in) port["stand_in"] = true;
      if (!p.pin.empty()) port["pin"] = p.pin;
      if (!p.components.empty()) {
        json components = json::array();
        for (const auto& component : p.components) {
          json item = {{"id", component.id}};
          if (!component.unit.empty()) item["unit"] = component.unit;
          components.push_back(std::move(item));
        }
        port["components"] = std::move(components);
      }
      out.push_back(std::move(port));
    }
    return out;
  };
  auto param_list = [](const std::vector<ParamDef>& list) {
    json out = json::array();
    for (const auto& p : list) {
      if (p.type == "number") out.push_back({{"id", p.id}, {"type", "number"}, {"default", p.default_value}});
      else if (p.type == "boolean")
        out.push_back({{"id", p.id}, {"type", "boolean"}, {"default", p.default_value != 0}});
      else if (p.type == "enum")
        out.push_back({{"id", p.id}, {"type", "enum"}, {"default", p.default_text}, {"options", p.options}});
      else out.push_back({{"id", p.id}, {"type", p.type}, {"default", p.default_text}});
      if (!p.unit.empty()) out.back()["unit"] = p.unit;
      if (!p.if_param.empty()) out.back()["if"] = p.if_param;
      if (!p.pins.empty()) out.back()["pins"] = p.pins;
    }
    return out;
  };
  auto view_json = [](const View& v) {
    json view = json::object();
    if (v.compact) view["compact"] = *v.compact;
    if (!v.glyph.empty()) view["glyph"] = v.glyph;
    if (!v.value.empty()) view["value"] = v.value;
    if (!v.icon.is_null()) view["icon"] = json::parse(v.icon.dump());
    if (!v.shows.empty()) view["shows"] = v.shows;
    return view;
  };
  json blocks = json::array();
  for (const auto& e : catalog.entries) {
    json params = param_list(e.def.params);
    const BlockDef shown = with_broadcast(e.def);  // an elementwise block's signal ports take vectors
    json block = {{"type", e.def.type},
                  {"label", e.def.label},
                  {"kind", to_string(e.def.kind)},
                  {"inputs", ports(shown.inputs)},
                  {"outputs", ports(shown.outputs)},
                  {"params", params}};
    if (!e.group.empty()) block["group"] = e.group;
    if (e.linked) block["linked"] = true;
    if (!e.def.instrument.empty()) block["instrument"] = e.def.instrument;
    if (!e.def.description.empty()) block["description"] = e.def.description;
    if (!e.def.feedthrough) block["feedthrough"] = false;
    if (!e.def.ports_from.empty()) block["ports_from"] = e.def.ports_from;
    if (!e.def.inputs_from.empty()) block["inputs_from"] = e.def.inputs_from;
    if (!e.def.outputs_from.empty()) block["outputs_from"] = e.def.outputs_from;
    if (!e.def.series_from.empty()) block["series_from"] = e.def.series_from;
    if (!e.def.rows_from.empty()) block["rows_from"] = e.def.rows_from;
    if (!e.def.unit_from.empty()) block["unit_from"] = e.def.unit_from;
    if (e.def.elementwise) block["elementwise"] = true;
    if (!e.def.flows.empty()) block["flows"] = e.def.flows;  // absent: every flow type
    if (!e.def.view.empty()) block["view"] = view_json(e.def.view);
    if (!e.def.forms.empty()) {
      json forms = json::array();
      for (const auto& f : e.def.forms) {
        json form = {{"name", f.name}, {"inputs", ports(f.inputs)}, {"outputs", ports(f.outputs)}};
        if (!f.params.empty()) form["params"] = param_list(f.params);
        if (!f.view.empty()) form["view"] = view_json(f.view);
        forms.push_back(std::move(form));
      }
      block["forms"] = std::move(forms);
    }
    if (!e.def.replaces.empty()) {
      json replaces = json::array();
      for (const auto& r : e.def.replaces) {
        json was = {{"type", r.type()}, {"form", r.form}};
        if (!r.params.empty()) was["params"] = r.params;
        replaces.push_back(std::move(was));
      }
      block["replaces"] = std::move(replaces);
    }
    if (!e.def.gone_params.empty()) block["gone_params"] = e.def.gone_params;
    blocks.push_back(std::move(block));
  }
  json msg = {{"type", "catalog"}, {"blocks", blocks}};
  if (!catalog.missing_imports.empty()) msg["missing_imports"] = catalog.missing_imports;
  if (catalog.connectors.is_object() && !catalog.connectors.empty())
    msg["connectors"] = json::parse(catalog.connectors.dump());
  if (!catalog.board.empty()) msg["board"] = json::parse(catalog.board);
  if (!catalog.analyses.empty()) {
    json analyses = json::array();
    for (const AnalysisTemplate* a : catalog.analyses) {
      json item = {{"name", a->name}, {"label", a->def.label}, {"group", a->name.substr(0, a->name.find('/'))}};
      if (!a->def.description.empty()) item["description"] = a->def.description;
      analyses.push_back(std::move(item));
    }
    msg["analyses"] = std::move(analyses);
  }
  if (!catalog.objects.empty()) {
    json objects = json::array();
    for (const auto& o : catalog.objects) {
      json object = {{"type", o.def.type},
                     {"label", o.def.label},
                     {"role", o.def.role},
                     {"props", param_list(o.def.props)},
                     {"links", o.def.links}};
      if (!o.group.empty()) object["group"] = o.group;
      if (o.def.block) object["block"] = o.def.block->type;
      if (!o.def.description.empty()) object["description"] = o.def.description;
      objects.push_back(std::move(object));
    }
    msg["objects"] = std::move(objects);
  }
  return msg.dump(indent);
}

namespace {

// What stands where a program hasn't the code of a block or a station object: it does nothing.
struct NoBlock final : Block {
  Values step(const Context&, const Values&) override { return {}; }
};
struct NoStep final : Step {
  std::string tick(const Context&, const Values&) override { return {}; }
};
struct NoObject final : StationObject {
  Values read() const override { return {}; }
  void step(const Context&, const Values&) override {}
  std::vector<Entity> entities(const std::string&, double) const override { return {}; }
};

std::vector<PortDef> described_ports(const json& list) {
  std::vector<PortDef> out;
  for (const auto& p : list) {
    PortDef port{.id = p.at("id").get<std::string>(),
                 .type = p.at("type").get<std::string>(),
                 .unit = p.value("unit", std::string{}),
                 .broadcast = p.value("broadcast", false),
                 .matrix = p.value("matrix", false),
                 .stand_in = p.value("stand_in", false),
                 .pin = p.value("pin", std::string{})};
    if (p.contains("dimension")) port.dimension = p.at("dimension").get<std::size_t>();
    for (const auto& c : p.value("components", json::array()))
      port.components.push_back({.id = c.at("id").get<std::string>(), .unit = c.value("unit", std::string{})});
    out.push_back(std::move(port));
  }
  return out;
}

void set_default(ParamDef& p, const json& value) {
  if (value.is_null()) return;
  if (!p.is_number()) p.default_text = value.get<std::string>();
  else p.default_value = value.is_boolean() ? (value.get<bool>() ? 1.0 : 0.0) : value.get<double>();
}

std::vector<ParamDef> described_params(const json& list) {
  std::vector<ParamDef> out;
  for (const auto& p : list) {
    ParamDef param{.id = p.at("id").get<std::string>(),
                   .type = p.at("type").get<std::string>(),
                   .options = p.value("options", std::vector<std::string>{}),
                   .unit = p.value("unit", std::string{}),
                   .pins = p.value("pins", std::string{})};
    set_default(param, p.at("default"));
    out.push_back(std::move(param));
  }
  return out;
}

BlockDef described_block(const json& b) {
  BlockDef def;
  def.type = b.at("type").get<std::string>();
  def.label = b.at("label").get<std::string>();
  const auto kind = b.at("kind").get<std::string>();
  for (const Kind k : {Kind::Source, Kind::Probe, Kind::Function, Kind::Monitor})
    if (to_string(k) == kind) def.kind = k;
  def.inputs = described_ports(b.at("inputs"));
  def.outputs = described_ports(b.at("outputs"));
  def.params = described_params(b.at("params"));
  def.flows = b.value("flows", std::vector<std::string>{});
  def.feedthrough = b.value("feedthrough", true);
  return def;
}

// The registry's template for a catalog's block of this package and type, or the one added for it that does nothing.
const Template* template_of(const Registry& registry, const std::string& package, const std::string& type) {
  for (const auto& from : {package, std::string("elsewhere")})
    for (const Template* t : registry.package(from))
      if (t->def.type == type) return t;
  return nullptr;
}

}  // namespace

Catalog described_catalog(std::string_view message, Registry& registry) {
  Catalog out;
  out.behind_pins = BehindPins::none;
  try {
    const json said = json::parse(message);
    // what the registry lacks first: adding one moves the templates it has
    for (const auto& b : said.at("blocks")) {
      if (b.value("linked", false) ||
          template_of(registry, b.value("group", std::string{}), b.at("type").get<std::string>()))
        continue;
      Template stub;
      stub.def = described_block(b);
      stub.name = "elsewhere/" + stub.def.type;
      stub.make = [](const Values&, const Config&) -> std::unique_ptr<Block> { return std::make_unique<NoBlock>(); };
      stub.make_step = [](const Values&, const Config&) -> std::unique_ptr<Step> { return std::make_unique<NoStep>(); };
      registry.add(std::move(stub));
    }
    if (!registry.find_object("elsewhere/object"))
      registry.add(StationTemplate{.name = "elsewhere/object", .def = {}, .make = [](const Values&) {
                                     return std::unique_ptr<StationObject>(std::make_unique<NoObject>());
                                   }});

    for (const auto& b : said.at("blocks")) {
      CatalogEntry entry{.def = {},
                         .from = nullptr,
                         .config = {},
                         .group = b.value("group", std::string{}),
                         .linked = b.value("linked", false)};
      if (entry.linked) {
        entry.def = described_block(b);
      } else {
        entry.from = template_of(registry, entry.group, b.at("type").get<std::string>());
        entry.def = entry.from->def;
        entry.config = entry.from->config;
        for (const auto& p : b.at("params")) {  // the station's own defaults
          auto it = std::ranges::find(entry.def.params, p.at("id").get<std::string>(), &ParamDef::id);
          if (it != entry.def.params.end()) set_default(*it, p.at("default"));
        }
      }
      out.entries.push_back(std::move(entry));
    }
    for (const auto& o : said.value("objects", json::array())) {
      ObjectEntry entry{
          .def = {}, .from = registry.find_object("elsewhere/object"), .group = o.value("group", std::string{})};
      entry.def.type = o.at("type").get<std::string>();
      entry.def.label = o.value("label", std::string{});
      entry.def.links = o.value("links", std::vector<std::string>{});
      entry.def.props = described_params(o.at("props"));
      for (auto& p : entry.def.props)
        if (p.type == "file") p.type = "text";  // its files are where the station is
      if (const auto* linked = out.find(o.value("block", std::string{}))) entry.def.block = linked->def;
      out.objects.push_back(std::move(entry));
    }
    out.flows = flow_types();
  } catch (const json::exception& err) {
    throw DescriptorError(std::string("catalog message: ") + err.what());
  }
  return out;
}

}  // namespace paperboat::toolkit
