// The pin blocks and the station's ports of the same names, joined (graph.hpp's join_pins).

#include <algorithm>
#include <set>

#include <paperboat/toolkit/registry.hpp>

#include "paperboat/core/board_step.hpp"
#include "paperboat/core/graph.hpp"

namespace paperboat::core {

namespace {

// A pin's name as a board prints it: D9, A0. A station's port of another name is one too when a block is on it.
bool is_pin_name(std::string_view name) {
  return name.size() > 1 && (name[0] == 'D' || name[0] == 'A') &&
         std::ranges::all_of(name.substr(1), [](char c) { return c >= '0' && c <= '9'; });
}

bool left_out(const json& node) { return node.value("commented", false) && node.value("comment_mode", "out") == "out"; }

// One end of a join: a station object's port that is called like a pin.
struct Port {
  std::string object, type, id;  // the object, its block's type and the port
  bool input = false;
};

std::string listed(const std::vector<std::string>& names) {
  std::string out;
  for (const auto& name : names) out += (out.empty() ? "" : ", ") + name;
  return out;
}

json wire(const PortRef& from, const PortRef& to) {
  return {{"from", {from.first, from.second}}, {"to", {to.first, to.second}}};
}

// Whether the flow's wire into `into` brings the station's own signal: it comes from a block of the station's, straight
// or through blocks of the flow's. The way back ends at a pin block: what that one gives is its pin's.
bool brings_station(const PortRef& into, const std::vector<std::pair<PortRef, PortRef>>& wires,
                    const std::set<std::string, std::less<>>& of_station,
                    const std::set<std::string, std::less<>>& pin_blocks) {
  std::vector<std::string> behind;  // the blocks to look at
  std::set<std::string, std::less<>> seen;
  for (const auto& [from, to] : wires)
    if (to == into) behind.push_back(from.first);
  while (!behind.empty()) {
    const std::string id = std::move(behind.back());
    behind.pop_back();
    if (of_station.contains(id)) return true;
    if (pin_blocks.contains(id) || !seen.insert(id).second) continue;
    for (const auto& [from, to] : wires)
      if (to.first == id) behind.push_back(from.first);
  }
  return false;
}

}  // namespace

std::optional<PinBlock> pin_block_of(const json& node, const toolkit::Catalog& catalog) {
  const auto* entry = catalog.find(node.value("type", ""));
  if (!entry) return std::nullopt;
  const auto stands_in = &toolkit::PortDef::stand_in;
  const auto out = std::ranges::find_if(entry->def.outputs, stands_in);
  const auto in = std::ranges::find_if(entry->def.inputs, stands_in);
  if (out == entry->def.outputs.end() && in == entry->def.inputs.end()) return std::nullopt;
  // the first of its settings that names a pin: an encoder's A, a distance sensor's trigger
  const auto setting = std::ranges::find_if(entry->def.params, [](const auto& p) { return !p.pins.empty(); });
  if (setting == entry->def.params.end()) return std::nullopt;
  const json params = node.value("params", json::object());
  const auto given = params.find(setting->id);
  PinBlock block{.id = node.value("id", ""), .pin = setting->default_text, .port = {}, .writes = false};
  if (given != params.end()) block.pin = given->is_string() ? given->get<std::string>() : "";
  if (block.pin.empty()) return std::nullopt;
  block.writes = out != entry->def.outputs.end();
  block.port = block.writes ? out->id : in->id;
  const auto pull_up = std::ranges::find_if(entry->def.params, &toolkit::ParamDef::pull_up);
  if (!block.writes && pull_up != entry->def.params.end()) {
    const json said = params.value(pull_up->id, json(pull_up->default_value));
    block.held_up = said.is_boolean() ? said.get<bool>() : said.is_number() && said.get<double>() != 0;
  }
  return block;
}

namespace {

// What the join reads of a flow and its station: the flow's nodes by id, its pin blocks that run, and the station's
// ports that are pins.
struct Pins {
  std::map<std::string, const json*, std::less<>> nodes;
  std::vector<PinBlock> blocks;
  std::vector<Port> ports;
};

Pins pins_of(const json& graph, const toolkit::Catalog& catalog, const StationObjects& station) {
  Pins out;
  if (station.empty() || !graph.contains("nodes")) return out;

  std::set<std::string, std::less<>> used;  // the pins a block is on
  for (const auto& n : graph.at("nodes")) {
    out.nodes.emplace(n.value("id", ""), &n);
    if (left_out(n)) continue;
    if (auto block = pin_block_of(n, catalog)) {
      used.insert(block->pin);
      out.blocks.push_back(std::move(*block));
    }
  }
  // A flow without a pin block has nothing to do with pins: a station's D1 is then its disturbance, not a pin.
  if (out.blocks.empty()) return out;

  for (const auto& item : station) {
    if (!item.entry->def.block) continue;
    const auto& type = item.entry->def.block->type;
    const auto* entry = catalog.find(type);
    const auto node = out.nodes.find(item.id);
    // a station object whose block is commented out is left alone by the flow, and by its pins
    if (!entry || (node != out.nodes.end() && left_out(*node->second))) continue;
    const json params = node == out.nodes.end() ? json::object() : node->second->value("params", json::object());
    const toolkit::BlockDef def = toolkit::in_form(entry->def, toolkit::form_of(entry->def, params));
    for (const bool input : {true, false})
      for (const auto& p : input ? def.inputs : def.outputs) {
        if (p.type == "step" || (!is_pin_name(p.id) && !used.contains(p.id))) continue;
        out.ports.push_back({.object = item.id, .type = type, .id = p.id, .input = input});
      }
  }
  return out;
}

}  // namespace

bool has_pin_ports(const json& graph, const toolkit::Catalog& catalog, const StationObjects& station) {
  return !pins_of(graph, catalog, station).ports.empty();
}

std::optional<Joined> join_pins(const json& graph, const toolkit::Catalog& catalog, const StationObjects& station) {
  const auto [nodes, blocks, ports] = pins_of(graph, catalog, station);
  if (ports.empty()) return std::nullopt;
  std::vector<std::string> names;  // the station's pins, each once, for what a line says
  for (const auto& p : ports)
    if (std::ranges::find(names, p.id) == names.end()) names.push_back(p.id);

  std::vector<std::pair<PortRef, PortRef>> wires;  // the flow's own, from blocks that run
  std::set<PortRef> wired;                         // the inputs they end at
  static const json kNoEdges = json::array();
  const auto its = graph.find("edges");
  const json& edges = its == graph.end() ? kNoEdges : *its;
  for (const auto& e : edges) {
    const auto from = nodes.find(e.at("from")[0].get<std::string>());
    if (from != nodes.end() && left_out(*from->second)) continue;
    const PortRef to{e.at("to")[0].get<std::string>(), e.at("to")[1].get<std::string>()};
    wires.push_back({{e.at("from")[0].get<std::string>(), e.at("from")[1].get<std::string>()}, to});
    wired.insert(to);
  }
  std::set<std::string, std::less<>> of_station, pin_blocks;  // ids
  for (const auto& item : station)
    if (item.entry->def.block) of_station.insert(item.id);
  for (const auto& block : blocks) pin_blocks.insert(block.id);

  Joined out;
  std::vector<std::pair<PortRef, PortRef>> added;  // from, to
  std::set<std::string, std::less<>> objects;  // the station objects a wire was added to or from
  std::map<std::string, std::string, std::less<>> claimed;  // pin → the block joined to it
  std::vector<std::string> turned;  // the blocks that turn a held pin's reading round
  const auto join = [&](const PortRef& from, const PortRef& to, const std::string& object) {
    added.emplace_back(from, to);
    objects.insert(object);
  };
  std::vector<std::string> over, of;  // the pins where the station took the place of a wire, and their blocks
  for (const auto& block : blocks) {
    std::vector<const Port*> found;
    for (const auto& p : ports)
      if (p.id == block.pin && p.input == block.writes) found.push_back(&p);
    // What the flow wired to a stand-in is behind the pin while nothing else is: a station that has the pin takes its
    // place, unless the wire brings the station's own signal.
    const bool own = !block.writes && wired.contains({block.id, block.port});
    if (own && (found.empty() || brings_station({block.id, block.port}, wires, of_station, pin_blocks))) continue;
    if (found.empty()) {
      out.notes.emplace_back(block.id, block.id + ": the station has no " + (block.writes ? "input " : "output ") +
                                           block.pin + " (it has " + listed(names) + ")");
      continue;
    }
    if (block.writes)
      std::erase_if(found, [&](const Port* p) { return wired.contains({p->object, p->id}); });  // its wire wins
    if (found.empty()) continue;
    if (const auto [at, first] = claimed.emplace(block.pin, block.id); !first)
      throw GraphError(block.id, at->second + " and " + block.id + " are both on " + block.pin + ": the station's " +
                                     block.pin + " joins one pin block");
    if (!block.writes && found.size() > 1)
      throw GraphError(block.id, found[0]->object + " and " + found[1]->object + " both have an output " + block.pin +
                                     ": wire " + block.id + " to one of them");
    if (own) {
      over.push_back(block.pin);
      of.push_back(block.id);
    }
    for (const Port* p : found) {
      if (block.writes) {
        join({block.id, block.port}, {p->object, p->id}, p->object);
      } else if (!block.held_up) {
        join({p->object, p->id}, {block.id, block.port}, p->object);
      } else {  // the station gives the pin's level, and the block's stand-in is what it reads of that: the other way
        const std::string round = std::string(kTurned) + " " + block.id;
        join({p->object, p->id}, {round, "u"}, p->object);
        added.push_back({{round, "y"}, {block.id, block.port}});
        turned.push_back(round);
      }
    }
  }
  if (!over.empty())  // said, since the wire is still on the canvas
    out.notes.emplace_back(
        of.front(), listed(over) + (over.size() == 1 ? " comes from the station, not from " + of[0] + "'s input"
                                                     : " come from the station, not from the inputs of " + listed(of)));
  // An input of the station that is a pin and that nothing drives is open: -1, or -2 with the pin's pull-up on.
  std::set<PortRef> driven = wired;
  for (const auto& [from, to] : added) driven.insert(to);
  std::map<std::string_view, int> told;  // the Constants that takes: each one's type and value
  for (const auto& p : ports)
    if (p.input && driven.insert({p.object, p.id}).second) {
      const bool up = std::ranges::any_of(blocks, [&](const PinBlock& b) { return b.held_up && b.pin == p.id; });
      const std::string_view type = up ? kHeldPins : kOpenPins;
      told.emplace(type, up ? -2 : -1);
      join({std::string(type), "y"}, {p.object, p.id}, p.object);
    }
  if (added.empty() && out.notes.empty()) return std::nullopt;

  out.graph = graph;
  std::set<PortRef> to;
  for (const auto& [from, into] : added) to.insert(into);
  json& list = out.graph["edges"] = json::array();
  // a wire from a block that is commented out gives nothing: it makes way
  for (const auto& e : edges)
    if (!to.contains({e.at("to")[0].get<std::string>(), e.at("to")[1].get<std::string>()})) list.push_back(e);
  for (const auto& [from, into] : added) list.push_back(wire(from, into));
  json& all = out.graph["nodes"];
  for (const auto& object : objects) {
    const auto& type = std::ranges::find(ports, object, &Port::object)->type;
    const auto node = nodes.find(object);
    if (node == nodes.end()) all.push_back({{"id", object}, {"type", type}});
    else if (node->second->value("type", "") != type)
      throw GraphError(object, "block " + object + " is called like a station object that the pins join: rename it");
  }
  for (const auto& [type, value] : told) all.push_back({{"id", type}, {"type", type}, {"params", {{"value", value}}}});
  for (const auto& id : turned)  // 1 − u: what is on above a half is off, and what is off is on
    all.push_back({{"id", id}, {"type", kTurned}, {"params", {{"out_min", 1}, {"out_max", 0}}}});
  return out;
}

// The board's block (board_step.hpp): its ports are the ids its params list.
static const toolkit::CatalogEntry& board_entry() {
  static const toolkit::Template board = [] {
    toolkit::Template t;
    t.name = std::string(kBoardType);
    t.def.type = std::string(kBoardType);
    t.def.inputs = {{.id = "r0"}};
    t.def.outputs = {{.id = "w0"}};
    t.def.params = {{.id = "names", .type = "text", .default_text = "r0"},
                    {.id = "gives", .type = "text", .default_text = "w0"}};
    t.def.ports_from = "names";
    t.def.outputs_from = "gives";
    t.make = [](const toolkit::Values&, const toolkit::Config&) -> std::unique_ptr<toolkit::Block> {
      return std::make_unique<BoardStep>();
    };
    return t;
  }();
  static const toolkit::CatalogEntry entry{.def = board.def, .from = &board, .config = board.config, .group = "base"};
  return entry;
}

const toolkit::CatalogEntry* joined_entry(std::string_view type) {
  if (type == kBoardType) return &board_entry();
  static const auto entry = [](std::string_view name) {
    const auto* builtin = toolkit::builtins().find(name);
    toolkit::CatalogEntry out{.def = builtin->def, .from = builtin, .config = builtin->config, .group = "base"};
    out.def.label.clear();  // none of the flow's blocks: a run's line of sample times names no block without a name
    return out;
  };
  static const toolkit::CatalogEntry constant = entry("base/constant"), turn = entry("math/map_range");
  if (type == kOpenPins || type == kHeldPins) return &constant;
  return type == kTurned ? &turn : nullptr;
}

}  // namespace paperboat::core
