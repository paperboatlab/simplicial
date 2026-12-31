#pragma once

// A small flow of built-in blocks, run whole: how it ended, what its monitors showed and what it said.

#include <string>
#include <utility>
#include <vector>

#include "paperboat/core/graph.hpp"
#include "paperboat/core/run.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/registry.hpp"

namespace flow_run {

using paperboat::core::json;

struct Result {
  std::string status;
  std::vector<json> messages;

  /** What the monitor `node` showed last; null: nothing. */
  json shown(const std::string& node) const {
    json v;
    for (const auto& m : messages)
      if (m["type"] == "signal" && m["node"] == node) v = m["v"];
    return v;
  }
  /** Everything it showed, in order. */
  std::vector<json> all(const std::string& node) const {
    std::vector<json> out;
    for (const auto& m : messages)
      if (m["type"] == "signal" && m["node"] == node) out.push_back(m["v"]);
    return out;
  }
  /** The Console's lines of `level`, one after another. */
  std::string said(const std::string& level) const {
    std::string all;
    for (const auto& m : messages)
      if (m["type"] == "log" && m["level"] == level) all += m["text"].get<std::string>() + "\n";
    return all;
  }
};

inline json node(const std::string& id, const std::string& type, json params = json::object()) {
  return {{"id", id}, {"type", type}, {"params", std::move(params)}};
}
/** A wire from "a.y" to "b.u". */
inline json wire(const std::string& from, const std::string& to) {
  const auto end = [](const std::string& s) { return json{s.substr(0, s.find('.')), s.substr(s.find('.') + 1)}; };
  return {{"from", end(from)}, {"to", end(to)}};
}

/** `nodes` and `edges` on a sheet of this flow type, for 0.05 s of 0.01 s steps; `settings` over those. The monitors
 *  send every `emit_every`th step's samples. */
inline Result run(json nodes, json edges, const std::string& flow = "signal", const json& variables = nullptr,
                  const json& settings = nullptr, int emit_every = 4) {
  static const auto catalog = paperboat::toolkit::load_descriptor(
      "domain = \"f\"\nimport = [\"base\", \"math\", \"signal\", \"continuous\", \"discrete\", \"list\", \"board\", \"step\", \"string\"]\n",
      paperboat::toolkit::builtins());
  const paperboat::core::Station station{
      .engine = "test",
      .catalog = &catalog,
      .run = {.dt = 0.01, .duration = 0.05, .emit_every = emit_every, .real_time = false}};
  Result out;
  const json graph = {{"nodes", std::move(nodes)}, {"edges", std::move(edges)}, {"flow", flow}};
  out.status = paperboat::core::run(
      "r", graph, nullptr, station, [&](const json& m) { out.messages.push_back(m); }, nullptr, {}, settings,
      variables);
  return out;
}

}  // namespace flow_run
