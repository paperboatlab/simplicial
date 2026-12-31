// The page server is the sole writer for a live flow. The canvas and its
// variable definitions share a revision. The remaining fields stay on the server.
#include "live_flow.hpp"
#include "live_share.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <functional>
#include <map>
#include <limits>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <vector>

#include "paperboat/core/examples.hpp"
#include "paperboat/core/hubs.hpp"
#include "paperboat/core/record.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/toolkit/variables.hpp"

namespace paperboat::core::web {

std::mutex file_writer;

namespace {
using Clock = std::chrono::steady_clock;

std::chrono::milliseconds env_ms(const char* name, std::int64_t fallback) {
  const char* raw = std::getenv(name);
  if (!raw || !*raw) return std::chrono::milliseconds(fallback);
  char* end = nullptr;
  const long long v = std::strtoll(raw, &end, 10);
  if (!end || *end != '\0' || v <= 0 || v > 3600000) return std::chrono::milliseconds(fallback);
  return std::chrono::milliseconds(v);
}

std::chrono::milliseconds presence_lost_ms() { return env_ms("SIMPLICIAL_PRESENCE_LOST_MS", 15000); }
std::chrono::milliseconds presence_gone_ms() { return env_ms("SIMPLICIAL_PRESENCE_GONE_MS", 120000); }

std::int64_t wall_now_ms() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
      .count();
}

struct ActorIdentity {
  std::string actor;
  std::string session_id;
  std::string name;
  int color = 1;
  bool is_guest = false;
};

struct PresenceWindow {
  std::string actor;
  std::string session_id;
  std::string name;
  int color = 1;
  std::string flow;
  bool online = true;
  Clock::time_point last_seen;
  Clock::time_point lost_at;
  std::int64_t lost_at_ms = 0;
  json canvas;
  Clock::time_point painted;
  // The file it has open, as it was last seen there and when (its stamp keeps in the trash), and where that went
  // (whereabouts): the trash entry that has it, and its new path when it came back from there under another name.
  std::string had, seen;
  json stamp;
  std::string trash, moved;
  int missed = 0;
  Clock::time_point sought;
};

struct FlowRoom {
  std::string session = fresh_server_id();
  std::string bytes;
  json document;
  int version = 0;
  std::deque<json> log;
  std::map<std::string, Clock::time_point> windows;
  bool away = false;  // its file left its place: only the same one, back there, is this flow again
};
std::map<fs::path, FlowRoom> rooms;
std::map<fs::path, std::map<std::string, PresenceWindow>> hub_windows;

std::string local_owner_name(const fs::path& root) {
  std::ifstream in(root / ".paperboat" / "hub.toml", std::ios::binary);
  if (in) {
    std::string line;
    while (std::getline(in, line)) {
      const auto eq = line.find('=');
      if (eq == std::string::npos) continue;
      std::string key = line.substr(0, eq);
      key.erase(std::remove_if(key.begin(), key.end(), [](unsigned char c) { return std::isspace(c); }), key.end());
      if (key != "author") continue;
      const auto q1 = line.find_first_of("\"'", eq + 1);
      if (q1 == std::string::npos) continue;
      const auto q2 = line.find(line[q1], q1 + 1);
      if (q2 != std::string::npos && q2 > q1 + 1) return line.substr(q1 + 1, q2 - q1 - 1);
    }
  }
  if (const char* u = std::getenv("USER"); u && *u) return u;
  if (const char* u = std::getenv("USERNAME"); u && *u) return u;
  return "Owner";
}

int local_owner_color(const fs::path& root, const std::string& name) {
  std::ifstream in(root / ".paperboat" / "people.json", std::ios::binary);
  if (in) {
    const json list = json::parse(in, nullptr, false);
    if (list.is_array()) {
      for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].is_string() && list[i].get<std::string>() == name) return static_cast<int>(i % 5) + 1;
      }
    }
  }
  return 1;
}

ActorIdentity actor_of(const Ask& a, const fs::path& root) {
  if (a.gateway.active) {
    return ActorIdentity{
        a.gateway.person_id,
        a.gateway.session_id,
        a.gateway.person_name.empty() ? "Guest" : a.gateway.person_name,
        a.gateway.person_color,
        true,
    };
  }
  const std::string name = local_owner_name(root);
  return ActorIdentity{"__local__", "", name, local_owner_color(root, name), false};
}

void expire() {
  const auto now = Clock::now();
  const auto lost_cutoff = now - presence_lost_ms();
  const auto gone_cutoff = now - presence_gone_ms();
  const auto wall_ms = wall_now_ms();
  for (auto& [file, room] : rooms)
    std::erase_if(room.windows, [&](const auto& entry) { return entry.second < lost_cutoff; });
  std::erase_if(rooms, [](const auto& entry) { return entry.second.windows.empty(); });
  for (auto& [root, windows] : hub_windows) {
    for (auto it = windows.begin(); it != windows.end();) {
      auto& w = it->second;
      if (w.online && w.last_seen < lost_cutoff) {
        w.online = false;
        w.lost_at = now;
        w.lost_at_ms = wall_ms;
      }
      if (!w.online && w.lost_at < gone_cutoff) it = windows.erase(it);
      else ++it;
    }
  }
  std::erase_if(hub_windows, [](const auto& entry) { return entry.second.empty(); });
}

// Whether `window` is another's than the one asking. A window stays with its sign-in, whoever the share calls that: the
// host's own is "Host" until they join by their link, and from then on the person the link made of them. No sign-in id
// (the host's page on their own server) is no sign-in: then only the person counts.
bool others(const fs::path& root, const std::string& window, const ActorIdentity& who) {
  const auto hub = hub_windows.find(root);
  if (hub == hub_windows.end()) return false;
  const auto it = hub->second.find(window);
  if (it == hub->second.end() || it->second.actor == who.actor) return false;
  return who.session_id.empty() || it->second.session_id != who.session_id;
}

bool touch_presence(const fs::path& root, const std::string& window, const ActorIdentity& who,
                    const std::string& flow) {
  if (others(root, window, who)) return false;
  auto& map = hub_windows[root];
  auto& w = map[window];
  w.actor = who.actor;
  w.session_id = who.session_id;
  w.name = who.name;
  w.color = who.color;
  if (flow != w.flow) w.canvas = nullptr;
  w.flow = flow;
  w.online = true;
  w.last_seen = Clock::now();
  w.lost_at_ms = 0;
  return true;
}

// `rel` is `path`, or in the folder `path`.
bool in_path(const std::string& rel, const std::string& path) { return rel == path || rel.starts_with(path + "/"); }

// Where the hub's log says the flow at `rel` went, when a rename or a move, of it or of a folder it was in, took it from
// there (Paperboat's apps log theirs). Nothing: something is at `rel`, or it went another way (the trash, another
// program).
std::optional<std::string> moved_to(const fs::path& root, const std::string& rel) {
  std::error_code ec;
  if (fs::symlink_status(root / rel, ec).type() != fs::file_type::not_found) return std::nullopt;
  // every computer that writes the hub has its own file for each month: the last two months of all of them
  std::vector<fs::path> files;
  std::set<std::string> months;
  for (fs::directory_iterator machine(root / ".paperboat" / "log", ec), end; !ec && machine != end;
       machine.increment(ec)) {
    std::error_code why;
    for (fs::directory_iterator month(machine->path(), why); !why && month != end; month.increment(why))
      if (month->path().extension() == ".jsonl") {
        files.push_back(month->path());
        months.insert(month->path().filename().string());
      }
  }
  if (months.empty()) return std::nullopt;
  const std::string since = months.size() > 1 ? *std::next(months.rbegin()) : *months.begin();
  const auto text = [](const json& from, const char* key) {
    const auto found = from.find(key);
    return found != from.end() && found->is_string() ? found->get<std::string>() : std::string();
  };
  std::vector<std::pair<std::string, json>> events;  // by time
  for (const auto& file : files) {
    if (file.filename().string() < since) continue;
    std::ifstream in(file, std::ios::binary);
    for (std::string line; std::getline(in, line);) {
      if (line.find("\"file.") == std::string::npos) continue;
      auto event = json::parse(line, nullptr, false);
      if (event.is_object()) events.emplace_back(text(event, "time"), std::move(event));
    }
  }
  std::ranges::stable_sort(events, {}, &std::pair<std::string, json>::first);
  std::string at = rel;  // empty: gone another way
  for (const auto& [time, event] : events) {
    const std::string action = text(event, "action"), target = text(event, "target");
    const auto details = event.find("details");
    const std::string from = details != event.end() && details->is_object() ? text(*details, "from") : std::string();
    if (!at.empty() && action == "file.moved" && !from.empty() && in_path(at, from))
      at = target + at.substr(from.size());
    else if (!at.empty() && action == "file.trashed" && in_path(at, target)) at.clear();
    // a file at `rel` again since: what came before it isn't this file's
    if (target == rel) at = action == "file.trashed" || action == "file.deleted" ? std::string() : rel;
  }
  if (at.empty() || at == rel || !at.ends_with(".psf") || !hubs::inside(root, at) ||
      !fs::is_regular_file(root / at, ec))
    return std::nullopt;
  return at;
}

// A flow renamed or moved goes on under its new name: its session, its steps and the windows that have it open.
void follow_moved(const fs::path& root) {
  std::vector<std::pair<fs::path, fs::path>> gone;
  for (const auto& [file, room] : rooms) {
    const std::string rel = file.lexically_relative(root).generic_string();
    if (rel.starts_with("..")) continue;  // another hub's
    if (const auto to = moved_to(root, rel)) gone.emplace_back(file, root / *to);
  }
  for (const auto& [from, to] : gone) {
    if (rooms.contains(to)) continue;
    auto room = rooms.extract(from);
    room.key() = to;
    rooms.insert(std::move(room));
  }
}

// Where the file a window has open went: {"trash": <the entry that has it>}, whichever app put it there, {"moved": <its
// path now>} or {"lost": true}; null while that isn't known. A `guest` hears of no place they can't read. Under
// workspace_lock.
json whereabouts(const fs::path& root, const std::string& window, PresenceWindow& w, bool guest) {
  if (!w.moved.empty()) return {{"moved", w.moved}};
  const auto bin = trash_of(current_workspace, "");
  std::error_code ec;
  if (!w.trash.empty() && fs::exists(bin.dir() / w.trash / "trashed.json", ec)) return {{"trash", w.trash}};
  // (after the trash: the log is read only for a file that went some other way)
  if (const auto to = moved_to(root, w.had); to && (!guest || guest_path_allowed(root, *to, false))) {
    // A live flow follows by itself. Told here too, its page would open the file anew, over what is being typed
    const bool live =
        std::ranges::any_of(rooms, [&](const auto& room) { return room.second.windows.contains(window); });
    return live ? json() : json{{"moved", *to}};
  }
  const auto now = Clock::now();
  // another program that saves by taking the file away and making it again leaves the place empty for a moment
  if (++w.missed > 2 && now - w.sought < std::chrono::seconds(5)) return {{"lost", true}};
  w.sought = now;
  w.trash.clear();
  for (const auto& entry : bin.list()) {  // the newest first
    const std::string path = entry["path"], id = entry["id"];
    if (!in_path(w.had, path)) continue;
    json stamp;
    try {
      const fs::path held = bin.held(id);  // the file, or the folder it was in
      stamp = paperboat::trash::stamp_of(w.had == path ? held : held / w.had.substr(path.size() + 1));
    } catch (const std::exception&) {  // it has just left the trash, or can't be read
    }
    if (stamp.is_null()) continue;
    // as it was seen; else the first that went after that: it was changed in between (a Save just before the Delete)
    if (stamp == w.stamp || entry["time"].get<std::string>() >= w.seen) w.trash = id;
    if (stamp == w.stamp) break;
  }
  if (!w.trash.empty()) return {{"trash", w.trash}};
  return w.missed > 2 ? json{{"lost", true}} : json();
}

// A flow was written here: its windows' stamps are of the file as it is now.
void written(const fs::path& root, const std::string& rel, const fs::path& file) {
  if (const auto windows = hub_windows.find(root); windows != hub_windows.end())
    for (auto& [id, w] : windows->second)
      if (w.had == rel) w.stamp = paperboat::trash::stamp_of(file);
}

bool visible_flow(const fs::path& root, const std::string& rel, bool viewer_is_guest) {
  if (!rel.ends_with(".psf")) return false;
  std::error_code ec;
  if (viewer_is_guest) {
    if (!guest_path_allowed(root, rel, false)) return false;
    const auto at = hubs::inside(root, rel);
    return at && fs::is_regular_file(*at, ec);
  }
  const auto at = hubs::inside(root, rel);
  return at && fs::is_regular_file(*at, ec) && !examples::inside(*at);
}

// `file` as hubs::inside gave it for `root`; "" when it can't be read
std::string read_flow(const fs::path& root, const fs::path& file) {
  try {
    return beneath(root, file).whole();
  } catch (const std::runtime_error&) {
    return {};
  }
}

bool exact_shared_station(const fs::path& root, const std::string& flow, const json& reference) {
  if (!reference.is_object() || !reference.contains("name") || !reference["name"].is_string()) return false;
  if (reference == json{{"name", "scratchpad"}}) return true;
  for (const auto& entry : reference.items())
    if (entry.key() != "name" && entry.key() != "version" && entry.key() != "sha256" && entry.key() != "path")
      return false;
  if (!reference.contains("path") || !reference["path"].is_string() || !reference.contains("sha256") ||
      !reference["sha256"].is_string())
    return false;
  const std::string rel = reference["path"].get<std::string>();
  if (rel.empty() || rel.find('\\') != std::string::npos) return false;
  const fs::path package_rel = (fs::path(flow).parent_path() / rel).lexically_normal();
  if (package_rel.empty() || package_rel.is_absolute() || package_rel.generic_string().starts_with("..")) return false;
  const std::string package_path = package_rel.generic_string();
  const auto package = hubs::inside(root, package_path);
  if (!package || package->extension() != ".pst" || !guest_path_allowed(root, package_path, false)) return false;
  const auto info = hubs::stations({*package});
  if (info.size() != 1 || info.front().name != reference["name"].get<std::string>() ||
      info.front().sha256.size() != 64 || reference["sha256"].get<std::string>().size() != 64)
    return false;
  const auto& sha = reference["sha256"].get_ref<const std::string&>();
  for (std::size_t i = 0; i < sha.size(); ++i)
    if (std::tolower(static_cast<unsigned char>(sha[i])) !=
        std::tolower(static_cast<unsigned char>(info.front().sha256[i])))
      return false;
  if (reference.contains("version") &&
      (!reference["version"].is_string() || reference["version"].get<std::string>() != info.front().version))
    return false;
  return true;
}

bool named(const json& id) { return id.is_string() && id != ""; }
bool point(const json& p) { return p.is_array() && p.size() == 2 && p[0].is_number() && p[1].is_number(); }

// Keep the graph nested: extensions on it must never collide with file fields.
json shared(const json& doc) {
  json state = {{"flow", doc.at("flow")}};
  if (doc.contains("board")) state["board"] = doc["board"];
  if (doc.contains("variables")) state["variables"] = doc["variables"];
  if (doc.contains("overrides") && doc["overrides"].contains("variables"))
    state["variableOverrides"] = doc["overrides"]["variables"];
  return state;
}

// The rest of it, which each window has as it opened it.
json header(json doc) {
  for (const char* key : {"flow", "board", "variables"}) doc.erase(key);
  if (doc.contains("overrides")) {
    doc["overrides"].erase("variables");
    if (doc["overrides"].empty()) doc.erase("overrides");
  }
  return doc;
}

void apply_shared(json& doc, const json& state) {
  doc["flow"] = state.at("flow");
  if (state.contains("board")) doc["board"] = state["board"];
  else doc.erase("board");
  if (state.contains("variables")) doc["variables"] = state["variables"];
  else doc.erase("variables");
  if (state.contains("variableOverrides")) {
    doc["overrides"]["variables"] = state["variableOverrides"];
  } else if (doc.contains("overrides") && doc["overrides"].erase("variables") && doc["overrides"].empty()) {
    doc.erase("overrides");
  }
}

using Names = std::set<std::string>;

// Match the identifier boundaries in the page's renameInFormula. Keep
// spacing, numeric exponents and identifiers containing the name intact.
bool visit_names(json& value, const auto& replace) {
  if (value.contains("var")) {
    if (!value["var"].is_string() || value.size() != 1) return false;
    return replace(value["var"].get_ref<std::string&>());
  }
  if (!value.contains("expr") || value["expr"].is_null()) return true;
  if (!value["expr"].is_string()) return false;
  auto& text = value["expr"].get_ref<std::string&>();
  const auto ident = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };
  for (std::size_t i = 0; i < text.size();) {
    if (!ident(text[i]) || std::isdigit(static_cast<unsigned char>(text[i])) ||
        (i && (ident(text[i - 1]) || text[i - 1] == '.'))) {
      ++i;
      continue;
    }
    const auto start = i;
    while (i < text.size() && ident(text[i])) ++i;
    auto word = text.substr(start, i - start);
    if (!replace(word)) return false;
    if (text.compare(start, i - start, word) != 0) {
      text.replace(start, i - start, word);
      i = start + word.size();
    }
  }
  return true;
}

bool rebind(json& value, const Names& local, const std::string& from, const std::string& to, bool fixed = false) {
  return visit_names(value, [&](std::string& word) {
    if (word != from || local.contains(word)) return true;
    if (fixed || to.empty() || local.contains(to)) return false;
    word = to;
    return true;
  });
}

// Track dependencies rather than expanding formula text. Match resolveMasks:
// a pass updates siblings in declaration order and never substitutes the
// parameter itself. Residual names go to the enclosing scope, once per level.
using Inputs = std::map<std::string, Names>;

Names substitute(const Names& names, const Inputs& scope, const std::string& except = {}) {
  Names out;
  for (const auto& name : names) {
    auto entry = scope.find(name);
    if (name == except || entry == scope.end()) out.insert(name);
    else out.insert(entry->second.begin(), entry->second.end());
  }
  return out;
}

bool collect_names(json& value, Names& names) {
  return visit_names(value, [&](const std::string& name) {
    names.insert(name);
    return true;
  });
}

// A linked file contributes only the dependencies of its blocks. Never
// rename inside that file. Its caller supplies the mask and instance values.
bool graph_inputs(json& flow, const fs::path& root, const fs::path& path, Names& globals, int depth,
                  const std::string& from = {}, const std::string& to = {}) {
  if (depth >= 64) return false;
  std::map<std::string, json> declarations;
  Inputs uses;
  std::map<std::string, const json*> groups;
  std::map<std::string, Names> masks;
  std::map<std::string, std::string> owner;
  if (flow.contains("groups")) {
    for (const auto& g : flow["groups"]) {
      const auto id = g.at("id").get<std::string>();
      groups.emplace(id, &g);
      for (const auto& node : g.at("nodes"))
        if (!owner.emplace(node.get<std::string>(), id).second) return false;
      if (g.contains("values") && !g["values"].is_object()) return false;
      auto mask = g.value("mask", json::array());
      // A linked group only stores its instance values. Resolve sibling
      // parameters from the same hub's .pss without modifying either mask.
      if (g.contains("source")) {
        const auto rel = (path.parent_path() / g.at("source").at("path").get<std::string>()).lexically_normal();
        const auto file = hubs::inside(root, rel.generic_string());
        if (!file || file->extension() != ".pss") return false;
        auto linked = json::parse(read_flow(root, *file), nullptr, false);
        if (!linked.is_object() || !graph_inputs(linked.at("flow"), root, rel, uses[id], depth + 1)) return false;
        mask = linked.value("params", json::array());
      }
      if (!mask.is_array()) return false;
      for (const auto& m : mask) {
        const auto key = m.at("name").get<std::string>();
        if (m.contains("value") || m.contains("expr") || (g.contains("values") && g["values"].contains(key)))
          masks[id].insert(key);
      }
      declarations[id] = std::move(mask);
    }
  }
  const auto scope = [&](std::string id, Names& local) {
    for (int level = 0; !id.empty(); ++level) {
      if (level >= 64 || !groups.contains(id)) return false;
      const auto& mask = masks[id];
      local.insert(mask.begin(), mask.end());
      id = groups.at(id)->value("parent", "");
    }
    return true;
  };
  for (auto& n : flow.at("nodes")) {
    if (!n.contains("params")) continue;
    Names local;
    const auto& id = owner[n.at("id").get<std::string>()];
    if (!scope(id, local)) return false;
    for (auto& p : n["params"]) {
      if (!from.empty() && !rebind(p, local, from, to)) return false;
      if (!collect_names(p, uses[id])) return false;
    }
  }
  std::map<std::string, Inputs> resolved;
  if (flow.contains("groups")) {
    for (auto& g : flow["groups"]) {
      Names outer;
      if (!scope(g.value("parent", ""), outer)) return false;
      // resolveMasks substitutes siblings, excluding the parameter itself.
      const auto local = [&](const std::string& key) {
        auto names = masks[g.at("id").get<std::string>()];
        names.erase(key);
        names.insert(outer.begin(), outer.end());
        return names;
      };
      if (g.contains("values"))
        for (auto& [key, v] : g["values"].items())
          if (!from.empty() && !rebind(v, local(key), from, to)) return false;
      if (g.contains("mask"))
        for (auto& m : g["mask"]) {
          const auto key = m.at("name").get<std::string>();
          if (g.contains("values") && g["values"].contains(key)) continue;
          if (!from.empty() && !rebind(m, local(key), from, to, true)) return false;
        }
      const auto id = g.at("id").get<std::string>();
      auto& inputs = resolved[id];
      auto& mask = declarations.at(id);
      for (auto& m : mask) {
        const auto key = m.at("name").get<std::string>();
        if (!masks[id].contains(key)) continue;
        auto& value = g.contains("values") && g["values"].contains(key) ? g["values"][key] : m;
        if (!collect_names(value, inputs[key])) return false;
      }
      for (std::size_t pass = 0; pass < mask.size(); ++pass)
        for (const auto& m : mask) {
          const auto key = m.at("name").get<std::string>();
          if (inputs.contains(key)) inputs[key] = substitute(inputs.at(key), inputs, key);
        }
    }
  }
  for (auto& [owner_id, names] : uses) {
    for (auto id = owner_id; !id.empty(); id = groups.at(id)->value("parent", ""))
      names = substitute(names, resolved.at(id));
    globals.insert(names.begin(), names.end());
  }
  return true;
}

// Whether the formula of `name` comes back to itself through the variables' formulas, the station's changed ones too.
bool circular(json doc, const std::string& name) {
  Inputs formulas;
  if (doc.contains("variables"))
    for (auto& v : doc["variables"])
      if (v.at("name").is_string()) collect_names(v, formulas[v["name"].get<std::string>()]);
  if (doc.contains("variableOverrides"))
    for (auto& [key, v] : doc["variableOverrides"].items())
      if (v.is_object()) collect_names(v, formulas[key]);
  Names seen{name};
  std::vector<std::string> next{name};
  while (!next.empty()) {
    const auto at = std::move(next.back());
    next.pop_back();
    for (const auto& used : formulas[at]) {
      if (used == name) return true;
      if (seen.insert(used).second) next.push_back(used);
    }
  }
  return false;
}

// Reconstruct the one permitted rename from the previous revision. An
// empty destination only checks for dangling uses after a deletion.
bool rename_variable(json& doc, const std::string& from, const std::string& to, const fs::path& root,
                     const fs::path& path) {
  const bool looped = circular(doc, from);
  if (doc.contains("variables"))
    for (auto& v : doc["variables"]) {
      if (v.at("name") == from) v["name"] = to;
      if (!rebind(v, {}, from, to)) return false;
    }
  if (doc.contains("variableOverrides"))
    for (auto& v : doc["variableOverrides"])
      if (!rebind(v, {}, from, to)) return false;

  Names inputs;
  return (to.empty() || looped || !circular(doc, to)) &&
         graph_inputs(doc.at("flow"), root, path, inputs, 0, from, to) && !inputs.contains(from);
}

// `undo`: the step takes one back. A variable that took a name the flow already used leaves it again, so what used that
// name is without a variable, as it was.
bool valid_variables(const json& before, const json& after, const fs::path& root, const fs::path& path, bool undo) {
  for (const auto& [key, _] : after.items())
    if (key != "flow" && key != "variables" && key != "board" && key != "variableOverrides") return false;
  if (after.contains("board") && (!before.contains("board") || before["board"] != after["board"])) {
    const auto& board = after["board"];
    if (!board.is_object() || board.dump().size() > 1024 * 1024) return false;
    for (const char* key : {"instruments", "decorations", "tabs"})
      if (board.contains(key) && !board[key].is_array()) return false;
    if (board.contains("instruments")) {
      Names ids;
      for (const auto& item : board["instruments"]) {
        if (!item.is_object() || !item.contains("block") || !named(item["block"]) ||
            !ids.insert(item["block"].get<std::string>()).second)
          return false;
      }
    }
  }
  if (after.contains("variableOverrides") && !after["variableOverrides"].is_object()) return false;
  const auto empty = json::array();
  const auto& old = before.contains("variables") ? before["variables"] : empty;
  const auto& vars = after.contains("variables") ? after["variables"] : empty;
  if (!old.is_array() || !vars.is_array()) return false;
  if (old == vars) return true;
  Names removed, names, added;
  for (const auto& v : old) {
    if (!v.contains("name") || !named(v["name"]) || !removed.insert(v["name"].get<std::string>()).second) return false;
  }
  for (const auto& v : vars) {
    if (!v.contains("name") || !named(v["name"]) || !named(v.value("type", json()))) return false;
    const auto name = v["name"].get<std::string>();
    if (!toolkit::valid_variable_name(name) || !names.insert(name).second) return false;
    if (!removed.erase(name)) added.insert(name);
  }
  if (!removed.empty() && !added.empty()) {
    if (removed.size() != 1 || added.size() != 1) return false;
    const auto renames = [&](json expected, const std::string& from, const std::string& to, const json& result) {
      return rename_variable(expected, from, to, root, path) && expected == result;
    };
    return renames(before, *removed.begin(), *added.begin(), after) ||
           (undo && renames(after, *added.begin(), *removed.begin(), before));
  }
  if (undo) return true;
  // A station can supply other names absent from the file.
  for (const auto& name : removed) {
    auto check = after;
    if (!rename_variable(check, name, "", root, path)) return false;
  }
  return true;
}

// No step rebinds the station's objects: each window has them as it opened the flow. Why a step can't take away a name
// that a property of one in the file uses, or "" when it takes none.
std::string kept_by_objects(const json& doc, const json& before, const json& after) {
  const auto old = before.value("variables", json::array()), now = after.value("variables", json::array());
  if (old == now) return {};
  Names was, is, used;
  for (const auto& v : old) was.insert(v.at("name").get<std::string>());
  for (const auto& v : now) is.insert(v.at("name").get<std::string>());
  const auto overrides = doc.value("overrides", json::object());
  for (auto objects : {overrides.value("objects", json::object()), overrides.value("added", json::array())})
    for (auto& object : objects)
      if (object.contains("props"))
        for (auto& value : object["props"]) collect_names(value, used);
  const bool renames = !std::ranges::all_of(is, [&](const auto& name) { return was.contains(name); });
  for (const auto& name : was)
    if (!is.contains(name) && used.contains(name))
      return "The station uses \"" + name + "\": " + (renames ? "rename" : "remove") +
             " it when this flow isn't edited live.";
  return {};
}

// The subsystems, stories and frames as an edit leaves them: each block in one of them at most, and each of them in one
// that is there, never in itself.
bool valid_groups(const json& groups) {
  std::map<std::string, std::string> parents;
  Names owned;
  for (const auto& group : groups) {
    const auto kind = group.value("kind", json());
    if (kind != "visual" && kind != "subsystem" && kind != "story") return false;
    parents.emplace(group["id"].get<std::string>(), group.value("parent", ""));
    if (group.contains("pos") && !point(group["pos"])) return false;
    if (group.contains("values") && !group["values"].is_object()) return false;
    if (group.contains("mask")) {
      if (!group["mask"].is_array()) return false;
      for (const auto& param : group["mask"])
        if (!param.is_object() || !named(param.value("name", json()))) return false;
    }
    if (group.contains("source") && (!group["source"].is_object() || !named(group["source"].value("path", json()))))
      return false;
    for (const auto& id : group["nodes"])
      if (!owned.insert(id.get<std::string>()).second) return false;
  }
  for (const auto& [id, parent] : parents) {
    int depth = 0;
    for (auto up = parent; !up.empty(); up = parents.at(up))
      if (!parents.contains(up) || ++depth > 64) return false;
  }
  return true;
}

// Port types and exclusivity depend on the station's catalog (checked on
// the page). Here guard the persistent identities, including linked ports
// whose blocks are deliberately absent from the collapsed file. `before`:
// the flow an edit was made on; groups it leaves alone are as the file has them.
bool valid(const json& g, const json& before) {
  if (!g.is_object() || !g.contains("nodes") || !g["nodes"].is_array() || !g.contains("edges") ||
      !g["edges"].is_array())
    return false;
  std::set<std::string> ids, links;
  for (const auto& n : g["nodes"]) {
    if (!named(n.at("id")) || !ids.insert(n.at("id").get<std::string>()).second || !named(n.at("type")) ||
        (n.contains("params") && !n["params"].is_object()))
      return false;
    if (n.contains("pos") && !point(n["pos"])) return false;
  }
  if (g.contains("groups")) {
    if (!g["groups"].is_array()) return false;
    for (const auto& group : g["groups"]) {
      if (!named(group.at("id")) || !ids.insert(group.at("id").get<std::string>()).second) return false;
      if (group.contains("source")) links.insert(group.at("id").get<std::string>());
      for (const auto& id : group.at("nodes"))
        if (!ids.contains(id.get<std::string>())) return false;
    }
    if (g["groups"] != before.value("groups", json()) && !valid_groups(g["groups"])) return false;
  }
  const auto endpoint = [&](const json& pair) {
    if (!pair.is_array() || pair.size() != 2 || !named(pair[0]) || !named(pair[1])) return false;
    const auto id = pair[0].get<std::string>();
    const auto slash = id.find('/');
    return ids.contains(id) ||
           (slash != std::string::npos && slash + 1 < id.size() && links.contains(id.substr(0, slash)));
  };
  std::set<std::string> wires;
  for (const auto& edge : g["edges"]) {
    const auto& from = edge.at("from");
    const auto& to = edge.at("to");
    if (!endpoint(from) || !endpoint(to) || !wires.insert(json::array({from, to}).dump()).second) return false;
    if (edge.contains("points")) {
      if (!edge["points"].is_array()) return false;
      for (const auto& p : edge["points"])
        if (!point(p)) return false;
    }
  }
  return true;
}

ix::HttpResponsePtr reply(int status, const json& body = json::object()) {
  return respond(status, "application/json", body.dump());
}

void log_step(FlowRoom& room, json entry) {
  entry["version"] = ++room.version;
  room.log.push_back(std::move(entry));
  if (room.log.size() > 64) room.log.pop_front();
}

// What another program wrote into the file, the host's own window or an editor, is one more step of the session, as a
// window's is. False when it can't be one: it is no flow, or changes what each window has as it opened it.
bool take_in(FlowRoom& room, const std::string& disk) try {
  json doc = json::parse(disk);
  if (room.version == std::numeric_limits<int>::max() || doc.value("paperboat", 0) != 1 ||
      !valid(doc.at("flow"), room.document.at("flow")) ||
      doc["flow"].value("flow", json()) != room.document["flow"].value("flow", json()) ||
      header(doc) != header(room.document))
    return false;
  json before = shared(room.document), after = shared(doc);
  if (before != after)
    log_step(room, {{"step", {{"before", std::move(before)}, {"after", std::move(after)}}}, {"by", ""}});
  room.document = std::move(doc);
  room.bytes = disk;
  return true;
} catch (const json::exception&) {
  return false;
}

ix::HttpResponsePtr in_room(const Ask& a, const json& request, const fs::path& root, const std::string& path,
                            const fs::path& file, const ActorIdentity& who, bool& overtaken);

// Whether this window has the hub `hub` open, at `root`. Under workspace_lock.
bool has_open(const std::string& hub, const fs::path& root) {
  return current_workspace.is_object() && current_workspace.value("hub", "") == hub &&
         canonical_or_normal(current_workspace.value("root", "")) == root;
}

}  // namespace

bool editing_live(const fs::path& file) {
  expire();
  std::error_code ec;
  return rooms.contains(file) && fs::exists(file, ec);  // one whose file went to the trash leaves its name free
}

void went_to_trash(const fs::path& root, const std::string& path, const std::string& id) {
  for (auto& [file, room] : rooms)
    if (in_path(file.lexically_relative(root).generic_string(), path)) room.away = true;
  if (const auto windows = hub_windows.find(root); windows != hub_windows.end())
    for (auto& [window, w] : windows->second)
      if (in_path(w.had, path)) w.trash = id;
}

void came_back(const fs::path& root, const std::string& id, const std::string& from, const std::string& to) {
  if (from == to) return;  // where it was: its windows find it there
  if (const auto windows = hub_windows.find(root); windows != hub_windows.end())
    for (auto& [window, w] : windows->second)
      if (w.trash == id && in_path(w.had, from)) w.moved = to + w.had.substr(from.size());
}

ix::HttpResponsePtr live_flow(const Ask& a) {
  if (a.request->method != "POST" || !from_page(a.request)) return reply(403);
  const auto& uri = a.request->uri;
  const auto hub = query(uri, "hub");
  const auto path = query(uri, "path");
  if (hub.empty() || !query(uri, "folder").empty()) return reply(403);
  const auto request = json::parse(a.request->body, nullptr, false);
  if (!request.is_object()) return reply(400);
  const auto route = request.value("route", "");
  const auto window = request.value("window", "");
  if (window.empty() || window.size() > 128) return reply(400);

  const auto root = canonical_or_normal(a.root);
  // While the hub is shared, the host's window works at the share, beside the guests: it has the live copy. The page says
  // where its session is (`shared`); one that is at the other end by now is told to go there.
  if (!a.gateway.active) {
    {
      std::lock_guard lock(workspace_lock);
      if (!has_open(hub, root)) return reply(403);
    }
    const auto share = share_of(root, route == "join");
    const bool there = share && guest_path_allowed(root, path, true);
    if (there != (request.value("shared", json()) == true)) return reply(503, {{"shared", there}});
    if (there) return pass_to_share(*share, a.request);
  }

  // The workspace can switch in another window. Keep it fixed through the
  // final file check and rename, including a retry or a poll.
  std::scoped_lock lock(file_writer, workspace_lock);
  if (!has_open(hub, root)) return reply(403);
  if (a.gateway.active && !guest_path_allowed(root, path, true)) return reply(403);
  const auto at = hubs::inside(root, path);
  if (!at || at->extension() != ".psf" || *at != root / path || examples::inside(*at)) return reply(403);
  const auto& file = *at;
  expire();
  follow_moved(root);
  // renamed or moved: the page goes on under the new name
  if (const auto to = moved_to(root, path); to && (!a.gateway.active || guest_path_allowed(root, *to, true)))
    return reply(409, {{"moved", *to}});
  const ActorIdentity who = actor_of(a, root);
  if (others(root, window, who)) return reply(403);
  // Canvas presence uses the same membership checks as edits but neither
  // reads the document nor advances its revision or writes a history entry.
  if (route == "canvas") {
    const auto found = rooms.find(file);
    const auto visitors = hub_windows.find(root);
    if (!who.is_guest || found == rooms.end() || visitors == hub_windows.end() ||
        !found->second.windows.contains(window) || request.value("session", "") != found->second.session)
      return reply(403);
    auto& roster = visitors->second;
    const auto own = roster.find(window);
    if (own == roster.end() || own->second.session_id != who.session_id || own->second.flow != path) return reply(403);
    if (!request.contains("canvas") || !request["canvas"].is_object() || a.request->body.size() > 65536)
      return reply(400);
    const auto& state = request["canvas"];
    const auto point = state.value("point", json(nullptr));
    if (!point.is_null() && (!point.is_array() || point.size() != 2 || !point[0].is_number() || !point[1].is_number()))
      return reply(400);
    if (!state.contains("level") || !state["level"].is_string() || !state.contains("selection") ||
        !state["selection"].is_array())
      return reply(400);
    for (const auto& id : state["selection"])
      if (!id.is_string()) return reply(400);
    const auto now = Clock::now();
    own->second.painted = now;
    own->second.canvas = {{"point", point}, {"level", state["level"]}, {"selection", state["selection"]}};
    json peers = json::array();
    for (const auto& [id, w] : roster) {
      if (!w.online || w.flow != path || w.actor == who.actor || !found->second.windows.contains(id) ||
          w.canvas.is_null() || now - w.painted > std::chrono::seconds(3) || w.canvas["level"] != state["level"])
        continue;
      peers.push_back({{"window", id}, {"name", w.name}, {"color", w.color}, {"canvas", w.canvas}});
    }
    return reply(200, {{"peers", peers}});
  }
  // Another program can write the file while this window's step is on its way there: that is taken in then, and the
  // window hears of it as of any other's
  for (int turn = 0; turn < 5; ++turn) {
    bool overtaken = false;
    if (auto answer = in_room(a, request, root, path, file, who, overtaken); !overtaken) return answer;
  }
  return reply(503);
}

namespace {

// What the windows of a flow do in its session. `overtaken`: another program wrote the file meanwhile, and nothing is
// done.
ix::HttpResponsePtr in_room(const Ask& a, const json& request, const fs::path& root, const std::string& path,
                            const fs::path& file, const ActorIdentity& who, bool& overtaken) {
  const auto route = request.value("route", "");
  const auto window = request.value("window", "");
  const auto put = [&](const std::string& bytes, const std::string& over) {
    auto failure = write_file(root, file, bytes,
                              [&] { return hubs::inside(root, path) == file && read_flow(root, file) == over; });
    overtaken = failure && failure->statusCode == 412;
    return failure;
  };
  const auto disk = read_flow(root, file);
  auto it = rooms.find(file);
  std::error_code ec;
  if (it != rooms.end() && fs::symlink_status(file, ec).type() == fs::file_type::not_found) {
    // Its file is gone from its place (Delete in Files, here or in another app): nothing is written, and what its windows
    // haven't sent waits in them. They keep the room, and go on in it when the file is back as it was.
    it->second.away = true;
    if (request.value("session", "") != it->second.session) return reply(404);
    if (route == "leave") it->second.windows.erase(window);
    else it->second.windows[window] = Clock::now();
    return route == "leave" ? reply(200, {{"saved", true}}) : reply(410);
  }
  if (disk.empty()) return reply(404);
  if (it != rooms.end() && it->second.bytes != disk && (it->second.away || !take_in(it->second, disk))) {
    rooms.erase(it);
    it = rooms.end();
  }
  if (it != rooms.end()) it->second.away = false;
  if (it == rooms.end()) {
    if (route != "join" || request.contains("session")) return reply(412);
    auto doc = json::parse(disk, nullptr, false);
    if (!doc.is_object() || doc.value("paperboat", 0) != 1 || !valid(doc.at("flow"), doc.at("flow"))) return reply(422);
    it = rooms.try_emplace(file).first;
    it->second.bytes = disk;
    it->second.document = std::move(doc);
  }
  auto& room = it->second;
  if ((route != "join" || request.contains("session")) && request.value("session", "") != room.session)
    return reply(412);
  if (route == "join") {
    if (!request.contains("session")) {
      if (request.contains("header") && request["header"] != header(room.document)) return reply(412);
      if (request.contains("expected") && request["expected"] != shared(room.document)) return reply(412);
    }
    if (!touch_presence(root, window, who, path)) return reply(403);
    room.windows[window] = Clock::now();
    return reply(200, {{"session", room.session},
                       {"epoch", 1},
                       {"version", room.version},
                       {"saved", true},
                       {"text", shared(room.document).dump()},
                       {"windows", room.windows.size()}});
  }
  if (!room.windows.contains(window)) return reply(409);
  if (route == "leave") {
    room.windows.erase(window);
    if (request.value("closing", false)) {
      if (const auto wit = hub_windows.find(root); wit != hub_windows.end()) {
        wit->second.erase(window);
        if (wit->second.empty()) hub_windows.erase(wit);
      }
    }
    return reply(200, {{"saved", true}});
  }
  if (!touch_presence(root, window, who, path)) return reply(403);
  room.windows[window] = Clock::now();
  if (route == "here") return reply(200, {{"version", room.version}, {"windows", room.windows.size()}});
  // A pre-fix shared scratchpad could save just an empty name. Repair
  // it on explicit save only, preserving every qualified station reference.
  const bool repair = a.gateway.active && request.value("scratchpad", false) && room.document.contains("station") &&
                      room.document["station"] == json{{"name", ""}};
  if (route == "save") {
    auto updated = room.document;
    if (repair) updated["station"] = json{{"name", "scratchpad"}};
    if (request.contains("station")) {
      if (!a.gateway.active || !exact_shared_station(root, path, request["station"])) return reply(403);
      updated["station"] = request["station"];
    }
    if (updated != room.document) {
      auto bytes = updated.dump(2);
      if (auto failure = put(bytes, disk)) return failure;
      room.document = std::move(updated);
      room.bytes = std::move(bytes);
      written(root, path, file);
    }
    // Every step is written as it comes. The answer names the words the window asked for, as the page calls only that
    // saved; past them (409) the newer words are in the file too, and the window reads them next.
    if (request.value("version", json()) != room.version) return reply(409, {{"version", room.version}});
    return reply(200, {{"session", room.session}, {"epoch", 1}, {"version", room.version}, {"saved", true}});
  }
  if (route != "steps" || request.at("epoch") != 1 || !request.at("version").is_number_unsigned()) return reply(400);
  if (request.at("version") > room.version) return reply(400);
  const auto base = request.at("version").get<int>();
  const auto& steps = request.at("steps");
  if (base < 0 || base > room.version || !steps.is_array() || steps.size() > 1000) return reply(400);
  if (base < room.version) {
    // Includes this window's batch when the reply was lost. DocumentSession
    // verifies its nonce and acknowledges that prefix exactly once.
    const auto missing = room.version - base;
    if (missing > static_cast<int>(room.log.size()))
      return reply(409,
                   {{"resync", true}, {"version", room.version}, {"epoch", 1}, {"text", shared(room.document).dump()}});
    json interval = json::array();
    for (auto entry = room.log.end() - missing; entry != room.log.end(); ++entry) interval.push_back(*entry);
    return reply(409, {{"version", room.version}, {"steps", std::move(interval)}});
  }
  if (steps.empty()) return reply(200, {{"version", room.version}});
  const auto batch = request.value("batch", "");
  if (batch.empty() || batch.size() > 128 ||
      room.version > std::numeric_limits<int>::max() - static_cast<int>(steps.size()))
    return reply(400);
  const auto initial = shared(room.document);
  const auto& graph = initial.at("flow");
  const json* next = &initial;
  try {
    for (const auto& step : steps) {
      const auto& after = step.at("after");
      if (step.at("before") != *next || !after.contains("flow")) return reply(422);
      const auto& flow = after.at("flow");
      if (!valid(flow, next->at("flow")) || flow.value("flow", json()) != graph.value("flow", json()))
        return reply(422);
      if (!valid_variables(*next, after, root, path, step.value("undo", false)))
        return reply(
            422,
            {{"why",
              "Check the variable name, bindings and linked files. Update dependent mask values before renaming or removing a variable."}});
      // an undo goes back to what the flow was, which the objects in the file were already in
      if (!step.value("undo", false))
        if (const auto why = kept_by_objects(room.document, *next, after); !why.empty())
          return reply(422, {{"why", why}});
      next = &after;
    }
  } catch (const json::exception&) {
    return reply(422, {{"why", "Invalid live edit. Reopen the flow and check its bindings."}});
  }
  auto document = room.document;
  apply_shared(document, *next);
  auto bytes = document.dump(2);
  if (auto failure = put(bytes, disk)) return failure;

  room.document = std::move(document);
  room.bytes = std::move(bytes);
  written(root, path, file);
  for (const auto& step : steps) log_step(room, {{"step", step}, {"by", window}, {"batch", batch}});
  return reply(200, {{"version", room.version}});
}

}  // namespace

namespace {

// A stamp of the names in the hub, as its Files lists them: another once a file or folder came or went, the same after a
// save (a program's .tmp on its way is none). Every window asks every second, so the hub is looked at once for them all,
// and less often the longer a look takes.
std::uint32_t names_stamp(const fs::path& root) {
  static std::mutex mutex;
  static std::map<fs::path, std::pair<Clock::time_point, std::uint32_t>> looks;  // by hub: good until, and the stamp
  const std::lock_guard lock(mutex);
  auto& [until, stamp] = looks[root];
  if (const auto began = Clock::now(); began >= until) {
    std::string names;
    for (const auto& entry : hubs::files(root)) {
      const std::string path = entry["path"];
      if (!path.ends_with(".tmp")) names += path + (entry["kind"] == "folder" ? "/\n" : "\n");
    }
    stamp = static_cast<std::uint32_t>(std::hash<std::string>{}(names));
    const auto now = Clock::now();
    until = now + std::max<Clock::duration>(std::chrono::milliseconds(500), 20 * (now - began));
  }
  return stamp;
}

// The windows of a hub as this server has them: who has what open, and where the file a window had open went.
ix::HttpResponsePtr presence_here(const Ask& a, const json& request, const std::string& hub, const fs::path& root) {
  const auto window = request.value("window", "");
  const auto action = request.value("action", "heartbeat");
  const auto files = names_stamp(root);  // before the locks: a look takes a while in a big hub
  std::scoped_lock lock(file_writer, workspace_lock);
  if (!has_open(hub, root)) return reply(403);
  expire();
  const ActorIdentity who = actor_of(a, root);
  if (others(root, window, who)) return reply(403);
  if (action == "leave") {
    if (const auto wit = hub_windows.find(root); wit != hub_windows.end()) {
      wit->second.erase(window);
      if (wit->second.empty()) hub_windows.erase(wit);
    }
    for (auto& [file, room] : rooms) {
      if (canonical_or_normal(file).generic_string().starts_with(root.generic_string() + "/"))
        room.windows.erase(window);
    }
    std::erase_if(rooms, [](const auto& entry) { return entry.second.windows.empty(); });
    return reply(200, {{"ok", true}});
  }
  if (action == "disconnect") {
    if (const auto wit = hub_windows.find(root); wit != hub_windows.end()) {
      if (const auto existing = wit->second.find(window); existing != wit->second.end()) {
        existing->second.online = false;
        existing->second.lost_at = Clock::now();
        existing->second.lost_at_ms = wall_now_ms();
      }
    }
    for (auto& [file, room] : rooms) {
      if (canonical_or_normal(file).generic_string().starts_with(root.generic_string() + "/"))
        room.windows.erase(window);
    }
    std::erase_if(rooms, [](const auto& entry) { return entry.second.windows.empty(); });
    return reply(200, {{"ok", true}});
  }

  std::string flow, candidate;
  json stamp;
  if (request.contains("flow") && request["flow"].is_string()) {
    candidate = request["flow"].get<std::string>();
    if (!candidate.empty()) {
      std::error_code ec;
      const auto at = hubs::inside(root, candidate);
      if (at && fs::is_regular_file(*at, ec) && (!who.is_guest || guest_path_allowed(root, candidate, false))) {
        flow = at->lexically_relative(root).generic_string();
        stamp = paperboat::trash::stamp_of(*at);
      }
    }
  }
  if (!touch_presence(root, window, who, flow)) return reply(403);
  json away;
  auto& own = hub_windows[root][window];
  if (!flow.empty() || candidate != own.had) {
    own.had = flow.empty() ? "" : candidate;
    own.stamp = stamp;
    own.seen = now_iso8601();
    own.seen.pop_back();  // no Z: before any time of this second, which the trash writes to the millisecond
    own.trash.clear();
    own.moved.clear();
    own.missed = 0;
  } else if (!candidate.empty()) {
    away = whereabouts(root, window, own, who.is_guest);
  }

  json participants = json::array();
  if (const auto wit = hub_windows.find(root); wit != hub_windows.end()) {
    for (const auto& [wid, w] : wit->second) {
      (void)wid;
      const bool can_see = visible_flow(root, w.flow, who.is_guest);
      json docs = json::array();
      if (can_see) docs.push_back(w.flow);
      else docs.push_back(nullptr);
      participants.push_back({{"actor", w.actor},
                              {"name", w.name},
                              {"color", w.color},
                              {"documents", std::move(docs)},
                              {"online", w.online},
                              {"lostAt", w.online ? 0 : w.lost_at_ms}});
    }
  }
  json out = {{"self", {{"actor", who.actor}, {"name", who.name}, {"color", who.color}}},
              {"participants", std::move(participants)},
              {"files", files}};
  if (!away.is_null()) out["away"] = std::move(away);
  return reply(200, out);
}

}  // namespace

ix::HttpResponsePtr hub_presence(const Ask& a) {
  if (a.request->method != "POST" || !from_page(a.request)) return reply(403);
  const auto hub = query(a.request->uri, "hub");
  if (hub.empty() || !query(a.request->uri, "folder").empty()) return reply(403);
  const auto request = json::parse(a.request->body, nullptr, false);
  if (!request.is_object()) return reply(400);
  const auto window = request.value("window", "");
  if (window.empty() || window.size() > 128) return reply(400);
  const auto root = canonical_or_normal(a.root);
  if (a.gateway.active) return presence_here(a, request, hub, root);
  {
    std::lock_guard lock(workspace_lock);
    if (!has_open(hub, root)) return reply(403);
  }
  // Here too while the hub is shared: this server goes on knowing the open file, to say where it went once the share ends
  const auto here = presence_here(a, request, hub, root);
  // while the hub is shared, the host is among its people, at the share
  const auto share = share_of(root, false);
  if (!share) return here;
  auto answer = pass_to_share(*share, a.request);
  if (answer->statusCode == 503) return here;
  // the page joins the open flow there, when a guest may write it
  const auto flow = request.value("flow", json());
  json out = json::parse(answer->body, nullptr, false);
  if (answer->statusCode != 200 || !out.is_object()) return answer;
  out["shared"] = flow.is_string() && flow.get_ref<const std::string&>().ends_with(".psf") &&
                  guest_path_allowed(root, flow.get<std::string>(), true);
  return reply(200, out);
}

ix::HttpResponsePtr revoke_live(const std::string& body) {
  const json req = json::parse(body, nullptr, false);
  if (!req.is_object()) return reply(400);
  const std::string session_id =
      req.contains("sessionId") && req["sessionId"].is_string() ? req["sessionId"].get<std::string>() : "";
  const std::string person_id =
      req.contains("personId") && req["personId"].is_string() ? req["personId"].get<std::string>() : "";
  const bool all = req.contains("all") && req["all"].is_boolean() && req["all"].get<bool>();
  if (!all && session_id.empty() && person_id.empty()) return reply(400);

  std::lock_guard lock(file_writer);
  std::set<std::string> dropped;
  for (auto& [root, windows] : hub_windows) {
    (void)root;
    for (auto it = windows.begin(); it != windows.end();) {
      const auto& w = it->second;
      const bool match = (all && !w.session_id.empty()) || (!session_id.empty() && w.session_id == session_id) ||
                         (!person_id.empty() && w.actor == person_id);
      if (match) {
        dropped.insert(it->first);
        it = windows.erase(it);
      } else {
        ++it;
      }
    }
  }
  std::erase_if(hub_windows, [](const auto& entry) { return entry.second.empty(); });
  if (!dropped.empty()) {
    for (auto& [file, room] : rooms) {
      (void)file;
      for (const auto& wid : dropped) room.windows.erase(wid);
    }
    std::erase_if(rooms, [](const auto& entry) { return entry.second.windows.empty(); });
  }
  return reply(200, {{"ok", true}});
}

}  // namespace paperboat::core::web
