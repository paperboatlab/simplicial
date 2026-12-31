// A station with a board in it: its ports that are pins, joined to the flow by pin blocks that the flow doesn't show
// (graph.hpp's with_pin_blocks).

#include <algorithm>

#include <paperboat/toolkit/registry.hpp>

#include "paperboat/core/board_step.hpp"
#include "paperboat/core/graph.hpp"

namespace paperboat::core {

namespace {

bool left_out(const json& node) { return node.value("commented", false) && node.value("comment_mode", "out") == "out"; }

std::map<std::string, const json*, std::less<>> nodes_of(const json& graph) {
  std::map<std::string, const json*, std::less<>> out;
  if (graph.contains("nodes"))
    for (const auto& n : graph.at("nodes")) out.emplace(n.value("id", ""), &n);
  return out;
}

bool says_a_pin(const toolkit::BlockDef& def) {
  const auto pin = [](const toolkit::PortDef& p) { return !p.pin.empty(); };
  return std::ranges::any_of(def.inputs, pin) || std::ranges::any_of(def.outputs, pin);
}

// A station's port that is a pin, of a block the flow has.
struct StationPin {
  std::string object, port, kind;
  bool input = false;
};

// The station's pins that count: those of the objects whose blocks are on the sheet.
std::vector<StationPin> station_pins(const std::map<std::string, const json*, std::less<>>& nodes,
                                     const toolkit::Catalog& catalog, const StationObjects& station) {
  std::vector<StationPin> out;
  for (const auto& item : station) {
    if (!item.entry->def.block) continue;
    const auto& type = item.entry->def.block->type;
    const auto* entry = catalog.find(type);
    const auto node = nodes.find(item.id);
    if (!entry || node == nodes.end() || node->second->value("type", "") != type || left_out(*node->second)) continue;
    const json params = node->second->value("params", json::object());
    const toolkit::BlockDef def = toolkit::in_form(entry->def, toolkit::form_of(entry->def, params));
    for (const bool input : {true, false})
      for (const auto& p : input ? def.inputs : def.outputs)
        if (!p.pin.empty()) out.push_back({.object = item.id, .port = p.id, .kind = p.pin, .input = input});
  }
  return out;
}

// A station exported before its block carried the pins says of none that it is one. A pin block on such a port would
// no longer reach it, and a board would be driven with no model behind it: refused instead.
void refuse_unsaid(const std::map<std::string, const json*, std::less<>>& nodes, const toolkit::Catalog& catalog,
                   const StationObjects& station) {
  if (std::ranges::any_of(
          station, [](const StationItem& item) { return item.entry->def.block && says_a_pin(*item.entry->def.block); }))
    return;
  for (const auto& [id, node] : nodes) {
    if (left_out(*node)) continue;
    const auto block = pin_block_of(*node, catalog);
    if (!block) continue;
    for (const auto& item : station) {
      if (!item.entry->def.block) continue;
      const auto own = nodes.find(item.id);
      if (own != nodes.end() && left_out(*own->second)) continue;
      const auto& ports = block->writes ? item.entry->def.block->inputs : item.entry->def.block->outputs;
      if (std::ranges::find(ports, block->pin, &toolkit::PortDef::id) != ports.end())
        throw GraphError(id, "this station does not say that " + block->pin +
                                 " is a pin: export it again, update its package, or give the port its \"pin\"");
    }
  }
}

json wire(const PortRef& from, const PortRef& to) {
  return {{"from", {from.first, from.second}}, {"to", {to.first, to.second}}};
}

bool ends_at(const json& edge, const char* end, const PortRef& port) {
  return edge.at(end)[0].get<std::string>() == port.first && edge.at(end)[1].get<std::string>() == port.second;
}

}  // namespace

std::optional<PinBlock> pin_block_of(const json& node, const toolkit::Catalog& catalog) {
  const auto* entry = catalog.find(node.value("type", ""));
  if (!entry) return std::nullopt;
  const auto stands_in = &toolkit::PortDef::stand_in;
  const bool writes = std::ranges::any_of(entry->def.outputs, stands_in);
  if (!writes && !std::ranges::any_of(entry->def.inputs, stands_in)) return std::nullopt;
  // the first of its settings that names a pin: an encoder's A, a distance sensor's trigger
  const auto setting = std::ranges::find_if(entry->def.params, [](const auto& p) { return !p.pins.empty(); });
  if (setting == entry->def.params.end()) return std::nullopt;
  const json params = node.value("params", json::object());
  const auto given = params.find(setting->id);
  PinBlock block{.id = node.value("id", ""), .pin = setting->default_text, .writes = writes};
  if (given != params.end()) block.pin = given->is_string() ? given->get<std::string>() : "";
  if (block.pin.empty()) return std::nullopt;
  return block;
}

bool has_station_pins(const json& graph, const toolkit::Catalog& catalog, const StationObjects& station) {
  if (std::ranges::none_of(
          station, [](const StationItem& item) { return item.entry->def.block && says_a_pin(*item.entry->def.block); }))
    return false;
  const auto nodes = nodes_of(graph);
  return !station_pins(nodes, catalog, station).empty() || std::ranges::any_of(nodes, [&](const auto& at) {
    return !left_out(*at.second) && pin_block_of(*at.second, catalog);
  });
}

std::optional<json> with_pin_blocks(const json& graph, const toolkit::Catalog& catalog, const StationObjects& station) {
  if (station.empty()) return std::nullopt;
  const auto nodes = nodes_of(graph);
  refuse_unsaid(nodes, catalog, station);
  const auto pins = station_pins(nodes, catalog, station);
  if (pins.empty()) return std::nullopt;

  json edges = graph.contains("edges") ? graph.at("edges") : json::array();
  json added = json::array();
  for (const StationPin& pin : pins) {
    const std::string id = "~" + pin.port + " " + pin.object;
    if (nodes.contains(id)) continue;  // it has its blocks: the model's side of a run's graph, or a part of one
    const PortRef port{pin.object, pin.port};
    json params = {{"pin", pin.port}};
    if (pin.input) {
      // what the flow wired to the pin goes to its block; with nothing wired the pin is low
      for (auto& e : edges)
        if (ends_at(e, "to", port)) e["to"] = {id, "u"};
      edges.push_back(wire({id, "sim"}, port));
    } else {
      bool read = false;
      for (auto& e : edges)
        if (ends_at(e, "from", port)) {
          e["from"] = {id, "y"};
          read = true;
        }
      if (!read) continue;
      if (pin.kind == "pullup_in") {  // the station gives the level, and the flow 1 where the pin is low
        const std::string round = std::string(kTurned) + " " + id;
        edges.push_back(wire(port, {round, "u"}));
        edges.push_back(wire({round, "y"}, {id, "sim"}));
        added.push_back({{"id", round}, {"type", kTurned}, {"params", {{"out_min", 1}, {"out_max", 0}}}});
      } else {
        edges.push_back(wire(port, {id, "sim"}));
      }
      if (pin.kind != "analog_in") params["pull_up"] = pin.kind == "pullup_in";
    }
    added.push_back({{"id", id},
                     {"type", "~" + (pin.kind == "pullup_in" ? std::string("digital_in") : pin.kind)},
                     {"params", std::move(params)},
                     {"of", pin.object}});
  }
  if (added.empty()) return std::nullopt;

  json out = graph;
  out["edges"] = std::move(edges);
  for (auto& n : added) out["nodes"].push_back(std::move(n));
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

const toolkit::CatalogEntry* added_entry(std::string_view type) {
  if (type == kBoardType) return &board_entry();
  static const auto entry = [](std::string_view name) {
    const auto* builtin = toolkit::builtins().find(name);
    toolkit::CatalogEntry out{.def = builtin->def, .from = builtin, .config = builtin->config, .group = "base"};
    out.def.label.clear();  // none of the flow's blocks: a run's line of sample times names no block without a name
    return out;
  };
  static const std::map<std::string, toolkit::CatalogEntry, std::less<>> blocks = {
      {"~pwm_out", entry("pins/pwm_out")},
      {"~digital_out", entry("pins/digital_out")},
      {"~analog_in", entry("pins/analog_in")},
      {"~digital_in", entry("pins/digital_in")},
      {std::string(kTurned), entry("math/map_range")}};
  const auto found = blocks.find(type);
  return found == blocks.end() ? nullptr : &found->second;
}

}  // namespace paperboat::core
