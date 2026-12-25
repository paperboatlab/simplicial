// A flow file's subsystems for a run without a window (flow_subsystems.hpp), by the page's rules: a linked .pss is read
// and put in its group (web/src/flow/pssLinks.ts), then the groups' parameters are filled in (web/src/flow/pss.ts).

#include "paperboat/core/flow_subsystems.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "paperboat/core/hubs.hpp"
#include "paperboat/toolkit/module_cache.hpp"  // sha256_hex

namespace paperboat::core {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

using Names = std::set<std::string>;

constexpr int kFormat = 1;  // the .pss format read here; a newer file is refused
constexpr std::size_t kDeep = 64;  // groups in groups, files in files

std::string text(const json& o, const char* key) {
  const auto it = o.find(key);
  return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
}

json list(const json& o, const char* key) { return o.contains(key) ? o.at(key) : json::array(); }

std::string id_of(const json& o) { return o.at("id").get<std::string>(); }

// ---- A linked file's inside, put in its group ----

std::string under(const std::string& gid, const std::string& id) { return gid + "/" + id; }

// [node, port] of a file, in group `gid`.
json end_under(const std::string& gid, const json& end) {
  return json::array({under(gid, end.at(0).get<std::string>()), end.at(1)});
}

json ends_under(const std::string& gid, const json& ends) {
  json out = json::array();
  for (const auto& end : ends) out.push_back(end_under(gid, end));
  return out;
}

json exposed_under(const std::string& gid, json ports) {
  for (auto& port : ports) port["to"] = end_under(gid, port.at("to"));
  return ports;
}

// Where a group's ports sit: `node::port`, or a story's own `in` and `next`.
json sides_under(const std::string& gid, json sides) {
  for (auto& side : sides)
    for (auto& port : side)
      if (port.get<std::string>().find("::") != std::string::npos) port = under(gid, port.get<std::string>());
  return sides;
}

void move_by(json& pos, const json& corner) {
  for (std::size_t i = 0; i < 2; ++i) pos.at(i) = pos.at(i).get<double>() + corner.at(i).get<double>();
}

// The blocks and the groups in group `gid`, at any depth.
std::pair<Names, Names> inside(const json& graph, const std::string& gid) {
  Names groups{gid}, blocks;
  for (bool grew = true; grew;) {
    grew = false;
    for (const auto& g : list(graph, "groups"))
      if (groups.contains(text(g, "parent")) && groups.insert(id_of(g)).second) grew = true;
  }
  for (const auto& g : list(graph, "groups"))
    if (groups.contains(id_of(g)))
      for (const auto& n : list(g, "nodes")) blocks.insert(n.get<std::string>());
  groups.erase(gid);
  return {std::move(blocks), std::move(groups)};
}

// `graph` with `file` as the inside of its group `gid` (what it held before goes): the group takes the file's kind,
// parameters and ports, and keeps its own label, values, place and port sides.
json expanded(const json& graph, const std::string& gid, const json& file) {
  const auto [old_blocks, old_groups] = inside(graph, gid);
  json out = graph, flow = file.at("flow");
  out["nodes"] = json::array(), out["edges"] = json::array(), out["groups"] = json::array();
  for (const auto& n : graph.at("nodes"))
    if (!old_blocks.contains(id_of(n))) out["nodes"].push_back(n);
  for (const auto& e : list(graph, "edges"))
    if (!old_blocks.contains(e.at("from").at(0).get<std::string>()) ||
        !old_blocks.contains(e.at("to").at(0).get<std::string>()))
      out["edges"].push_back(e);

  json corner = json::array({0, 0});
  Names in_groups;
  for (const auto& g : list(flow, "groups"))
    for (const auto& n : list(g, "nodes")) in_groups.insert(n.get<std::string>());
  for (const auto& g : graph.at("groups")) {
    if (old_groups.contains(id_of(g))) continue;
    if (id_of(g) != gid) {
      out["groups"].push_back(g);
      continue;
    }
    json linked = {{"id", gid}, {"kind", file.at("kind")}, {"nodes", json::array()}};
    const std::string label = text(g, "label").empty() ? text(file, "label") : text(g, "label");
    linked["label"] = label.empty() ? text(file, "name") : label;
    for (const char* key : {"parent", "pos", "ports", "values", "source"})
      if (g.contains(key)) linked[key] = g.at(key);
    if (g.contains("pos")) corner = g.at("pos");
    if (!g.contains("ports") && file.contains("ports")) linked["ports"] = sides_under(gid, file.at("ports"));
    if (file.contains("expose")) linked["expose"] = exposed_under(gid, file.at("expose"));
    if (file.contains("params")) linked["mask"] = file.at("params");
    if (file.at("kind") == "story") {
      const json own = g.value("params", json::object());
      linked["params"] = {{"seconds", file.value("seconds", own.value("seconds", json(1)))},
                          {"reset", file.value("reset", false)}};
      if (file.contains("release")) linked["release"] = ends_under(gid, file.at("release"));
    }
    for (const auto& n : flow.at("nodes"))
      if (!in_groups.contains(id_of(n))) linked["nodes"].push_back(under(gid, id_of(n)));
    out["groups"].push_back(std::move(linked));
  }

  for (auto& n : flow.at("nodes")) {
    n["id"] = under(gid, id_of(n));
    if (n.contains("pos")) move_by(n["pos"], corner);
    out["nodes"].push_back(std::move(n));
  }
  for (auto e : list(flow, "edges")) {
    e["from"] = end_under(gid, e.at("from"));
    e["to"] = end_under(gid, e.at("to"));
    if (e.contains("points"))
      for (auto& point : e["points"]) move_by(point, corner);
    out["edges"].push_back(std::move(e));
  }
  for (auto g : list(flow, "groups")) {
    g["id"] = under(gid, id_of(g));
    g["parent"] = g.contains("parent") ? under(gid, text(g, "parent")) : gid;
    json nodes = json::array();
    for (const auto& n : list(g, "nodes")) nodes.push_back(under(gid, n.get<std::string>()));
    g["nodes"] = std::move(nodes);
    if (g.contains("pos")) move_by(g["pos"], corner);
    if (g.contains("ports")) g["ports"] = sides_under(gid, g["ports"]);
    if (g.contains("expose")) g["expose"] = exposed_under(gid, g["expose"]);
    if (g.contains("release")) g["release"] = ends_under(gid, g["release"]);
    out["groups"].push_back(std::move(g));
  }
  return out;
}

// ---- Finding and reading the files ----

// `rel`, a path relative to the file `from` of the hub or folder, as a path in it; "" when it leaves it or is absolute.
std::string beside(const std::string& from, const std::string& rel) {
  if (rel.empty() || rel.front() == '/' || rel.front() == '\\' || (rel.size() > 1 && rel[1] == ':')) return {};
  const fs::path at = (fs::path(from).parent_path() / rel).lexically_normal();
  return at.empty() || *at.begin() == ".." ? std::string() : at.generic_string();
}

// A file of the hub or folder `root`, "" when it isn't there.
std::string read(const fs::path& root, const std::string& path) {
  const auto file = hubs::inside(root, path);
  std::error_code ec;
  if (!file || !fs::is_regular_file(*file, ec)) return {};
  std::ostringstream out;
  out << std::ifstream(*file, std::ios::binary).rdbuf();
  return out.str();
}

// The .pss with this sha256, for one that isn't at its path: it was moved. "" unless there is exactly one, never by
// the name alone.
std::string moved_to(const fs::path& root, const std::string& sha256) {
  std::string found;
  if (sha256.empty() || root.empty()) return found;
  // shortcut: reads every .pss there (100 at most), as the page does
  int read_so_far = 0;
  for (const auto& entry : hubs::files(root)) {
    const std::string path = text(entry, "path");
    if (text(entry, "kind") != "file" || !path.ends_with(".pss")) continue;
    if (++read_so_far > 100) break;
    if (toolkit::sha256_hex(read(root, path)) != sha256) continue;
    if (!found.empty()) return {};
    found = path;
  }
  return found;
}

// What is wrong with a subsystem file, or "".
std::string problem(const json& file) {
  if (!file.is_object() || !file.contains("paperboat")) return "it isn't a subsystem file";
  if (!file["paperboat"].is_number_integer() || file["paperboat"].get<long long>() < 1)
    return "its \"paperboat\" version must be a whole number from 1";
  if (const auto format = file["paperboat"].get<long long>(); format > kFormat)
    return "it was saved by a newer Simplicial (subsystem format " + std::to_string(format) + "; this one reads " +
           std::to_string(kFormat) + ")";
  if (const auto kind = text(file, "kind"); kind != "subsystem" && kind != "story")
    return "it is damaged: kind must be \"subsystem\" or \"story\"";
  if (!file.contains("flow") || !file["flow"].is_object() || !file["flow"].contains("nodes"))
    return "it is damaged: it has no flow";
  for (const auto& p : list(file, "params"))
    if (!p.is_object() || text(p, "name").empty() || (p.contains("value") && p["value"].is_structured()))
      return "it is damaged: a parameter needs a name, and a value that is a number, true or false, or text";
  return {};
}

// `graph`, of the file `at` in the hub or folder `root`, with the inside of every linked group. `within`: the files
// this one is read for, from the flow's own.
json linked(json graph, const fs::path& root, const std::string& at, std::vector<std::string> within,
            std::vector<std::string>& left_out) {
  within.push_back(at);
  std::map<std::string, json> groups;
  for (const auto& g : list(graph, "groups")) groups.emplace(id_of(g), g);
  for (const auto& [gid, group] : groups) {
    if (!group.contains("source")) continue;
    bool of_a_file = false;  // in another linked group: that one's file has it
    std::string up = text(group, "parent");
    for (std::size_t depth = 0; depth < kDeep && groups.contains(up); ++depth) {
      of_a_file = of_a_file || groups.at(up).contains("source");
      up = text(groups.at(up), "parent");
    }
    if (of_a_file) continue;

    const json& source = group.at("source");
    const std::string rel = text(source, "path");
    const auto refuse = [&](const std::string& why) {
      const std::string label = text(group, "label");
      throw std::invalid_argument("flow file: the subsystem " + (label.empty() ? gid : label + " (" + gid + ")") +
                                  ": " + rel + why);
    };
    std::string path = beside(at, rel);
    if (path.empty()) refuse(" is outside this hub or folder");
    std::string bytes = read(root, path);
    if (bytes.empty()) {
      path = moved_to(root, text(source, "sha256"));
      if (path.empty()) refuse(" isn't in this hub or folder");
      bytes = read(root, path);
    }
    json file = json::parse(bytes, nullptr, /*allow_exceptions=*/false);
    if (const std::string why = problem(file); !why.empty()) refuse(": " + why);
    if (std::ranges::find(within, path) != within.end() || within.size() >= kDeep) refuse(" holds itself");

    if (group.contains("values"))
      for (const auto& [name, value] : group.at("values").items())
        if (std::ranges::none_of(list(file, "params"), [&](const json& p) { return text(p, "name") == name; }))
          left_out.push_back("groups." + gid + "." + name + ": " + rel + " has no parameter " + name);
    file["flow"] = linked(file.at("flow"), root, path, within, left_out);
    graph = expanded(graph, gid, file);
  }
  return graph;
}

// ---- The groups' parameters ----

using Scope = std::map<std::string, json>;  // what each name stands for

bool in_name(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

// A value as a formula writes it.
std::string written(const json& value) {
  if (value.is_boolean()) return value.get<bool>() ? "1" : "0";
  if (value.is_string()) return value.get<std::string>();
  if (value.is_object()) return value.contains("var") ? text(value, "var") : text(value, "expr");
  return value.dump();
}

// `value` with each name of `scope` replaced by what it stands for, but `except`.
json substitute(const json& value, const Scope& scope, const std::string& except = {}) {
  if (!value.is_object()) return value;
  const auto of = [&](const std::string& name) -> const json* {
    const auto it = scope.find(name);
    return name == except || it == scope.end() ? nullptr : &it->second;
  };
  if (value.contains("var")) {
    const json* v = of(text(value, "var"));
    return v ? *v : value;
  }
  if (!value.contains("expr")) return value;
  const std::string expr = text(value, "expr");
  std::string out;
  for (std::size_t i = 0; i < expr.size();) {
    const bool starts = in_name(expr[i]) && !std::isdigit(static_cast<unsigned char>(expr[i])) &&
                        (i == 0 || (!in_name(expr[i - 1]) && expr[i - 1] != '.'));
    std::size_t end = i + 1;
    while (starts && end < expr.size() && in_name(expr[end])) ++end;
    const std::string word = expr.substr(i, end - i);
    const json* v = starts ? of(word) : nullptr;
    out += v ? "(" + written(*v) + ")" : word;
    i = end;
  }
  return {{"expr", out}};
}

void substitute_all(json& values, const Scope& scope) {
  for (auto& value : values) value = substitute(value, scope);
}

// `graph` with every group's parameters filled in, the innermost first: a block takes its group's values, else their
// defaults; a name that is left is an enclosing group's.
void fill_in(json& graph) {
  if (!graph.contains("groups")) return;
  std::map<std::string, std::vector<std::string>> chains;  // a group and those it is in, from the inside out
  std::map<std::string, std::string> parent, group_of;
  for (const auto& g : graph["groups"]) {
    parent[id_of(g)] = text(g, "parent");
    for (const auto& n : list(g, "nodes")) group_of[n.get<std::string>()] = id_of(g);
  }
  std::vector<std::pair<std::size_t, std::string>> order;
  for (const auto& [gid, up] : parent) {
    auto& chain = chains[gid];
    for (std::string at = gid; parent.contains(at) && chain.size() < kDeep; at = parent.at(at)) chain.push_back(at);
    order.emplace_back(kDeep - std::min(kDeep, chain.size()), gid);
  }
  std::ranges::sort(order);
  const auto in = [&](const std::string& from, const std::string& gid) {
    const auto it = chains.find(from);
    return it != chains.end() && std::ranges::find(it->second, gid) != it->second.end();
  };
  for (const auto& [depth, gid] : order) {
    const json group = *std::ranges::find_if(graph["groups"], [&](const json& g) { return id_of(g) == gid; });
    const json mask = list(group, "mask"), own = group.value("values", json::object());
    if (mask.empty()) continue;
    Scope scope;
    for (const auto& m : mask) {
      const std::string name = text(m, "name");
      if (own.contains(name)) scope[name] = own.at(name);
      else if (m.contains("expr")) scope[name] = {{"expr", m.at("expr")}};
      else if (m.contains("value")) scope[name] = m.at("value");
    }
    // a default may be a formula over the group's other parameters (in the mask's order, as the page does)
    for (std::size_t i = 0; i < mask.size(); ++i)
      for (const auto& m : mask)
        if (const auto it = scope.find(text(m, "name")); it != scope.end())
          it->second = substitute(it->second, scope, it->first);
    for (auto& n : graph["nodes"])
      if (n.contains("params") && in(group_of[id_of(n)], gid)) substitute_all(n["params"], scope);
    for (auto& g : graph["groups"])
      if (id_of(g) != gid && g.contains("values") && in(text(g, "parent"), gid)) substitute_all(g["values"], scope);
  }
}

}  // namespace

json with_subsystems(json psf, const fs::path& file, std::vector<std::string>& left_out) {
  if (!psf.is_object() || !psf.contains("flow") || !psf["flow"].is_object() || !psf["flow"].contains("groups"))
    return psf;
  try {
    fs::path root = hubs::hub_or_folder(file.parent_path());
    auto at = hubs::path_in(root, file);
    if (!at) root = file.parent_path(), at = file.filename().generic_string();
    psf["flow"] = linked(std::move(psf["flow"]), root, *at, {}, left_out);
    fill_in(psf["flow"]);
  } catch (const json::exception& err) {  // a shape not checked above: still a message, never an abort
    throw std::invalid_argument(std::string("flow file: ") + err.what());
  }
  return psf;
}

}  // namespace paperboat::core
