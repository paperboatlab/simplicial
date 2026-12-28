// What the toolkit's tests share: the toolkit compiled in, beside Simplicial's own blocks, and a flow's JSON.
#pragma once

#include <string>
#include <utility>
#include <vector>

#include "paperboat/toolkit/blocks-for-arduino.hpp"
#include "paperboat/toolkit/descriptor.hpp"

namespace rig {

namespace tk = paperboat::toolkit;
using json = nlohmann::json;

inline const tk::Registry& compiled_in() {
  static const tk::Registry registry = [] {
    tk::Registry r = tk::builtins();
    tk::blocks_for_arduino::register_blocks_for_arduino(r);
    return r;
  }();
  return registry;
}

// Every package of `registry` imported: a type two of them had would be refused here.
inline tk::Catalog catalog_of(const tk::Registry& registry) {
  std::string packages;
  for (const auto& name : registry.packages()) packages += (packages.empty() ? "\"" : ", \"") + name + "\"";
  return tk::load_descriptor("domain = \"rig\"\nimport = [" + packages + "]\n", registry);
}

inline json node(const std::string& id, const std::string& type, const json& params = json::object()) {
  return {{"id", id}, {"type", type}, {"params", params}};
}
inline json scope(const std::string& id) { return node(id, "scope", {{"inputs", 1}}); }

using Wires = std::vector<std::pair<std::string, std::string>>;  // {"knob.y", "see.a"}

inline json flow(const json& nodes, const Wires& wires) {
  const auto port = [](const std::string& s) { return json{s.substr(0, s.find('.')), s.substr(s.find('.') + 1)}; };
  json edges = json::array();
  for (const auto& [from, to] : wires) edges.push_back({{"from", port(from)}, {"to", port(to)}});
  return {{"flow", "signal"}, {"nodes", nodes}, {"edges", edges}};
}

}  // namespace rig
