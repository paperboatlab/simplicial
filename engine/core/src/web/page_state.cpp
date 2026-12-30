#include "page_server.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <toml++/toml.hpp>

#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/core/examples.hpp"
#include "paperboat/core/hubs.hpp"
#include "paperboat/core/process.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/station.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/core/subsystems.hpp"
#include "paperboat/core/workspace.hpp"

namespace paperboat::core::web {

// The hub `id` as Malachite's `hub list` names it: its folder, or empty.
fs::path hub_root(const std::string& cli, const std::string& id) {
  for (const auto& h : hubs::known(cli)) {
    if (!id.empty() && h.value("id", "") == id) return h.value("path", "");
  }
  return {};
}

// The workspace a route works in: `folder=<absolute path>` (a folder on this computer), else `hub=<id>` (Malachite's);
// empty when neither names one that is there.
fs::path root_of(const std::string& cli, const std::string& uri) {
  const std::string folder = query(uri, "folder");
  if (folder.empty()) return hub_root(cli, query(uri, "hub"));
  const fs::path p = folder;
  std::error_code ec;
  return p.is_absolute() && fs::is_directory(p, ec) ? p : fs::path{};
}

std::mutex workspace_lock;

json current_workspace = nullptr;  // {kind, root, name, hub?} or null: no folder or hub open

// The paperboat CLI (Malachite adds `hub`), or $PAPERBOAT_BIN (the platform's name for it; a stand-in in tests).
std::string paperboat_cli() {
  const std::string named = platform::tool_env("PAPERBOAT_BIN");
  return named.empty() ? "paperboat" : named;
}

fs::path canonical_or_normal(const fs::path& p) {
  std::error_code ec;
  const fs::path c = fs::weakly_canonical(p, ec);
  return ec ? p.lexically_normal() : c;
}

// The folder or hub this window has open (the page's workspace), as its real path; empty with none open.
fs::path opened_root() {
  std::lock_guard lock(workspace_lock);
  const std::string root = current_workspace.is_object() ? current_workspace.value("root", "") : "";
  return root.empty() ? fs::path{} : canonical_or_normal(root);
}

namespace {

bool has_hidden_segment(const fs::path& p) {
  for (const auto& part : p) {
    const std::string s = part.string();
    if (s.empty() || s == "." || s == ".." || s[0] == '.') return true;
  }
  return false;
}

std::string lower_ascii(std::string s) {
  for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return s;
}

bool under_dir(const std::string& rel_low, const std::string& dir_low) {
  return !dir_low.empty() && (rel_low == dir_low || rel_low.starts_with(dir_low + "/"));
}

// The folders hub.toml names as a hub's own packages, which a guest changes nothing in (Malachite's rule, the same
// for every guest of a hub: shareRoutes.ts `ownPackages`): every path it names, as it is written and where a link leads.
struct Packages {
  // Nothing to go by (named_in_hub_toml): any folder might be one of them, so no guest writes anywhere
  bool unknown = false;
  std::vector<std::string> folders;  // hub-relative, lower case, as written and as a link leads
};

// Every string that a key naming a path holds in `node` and below, whatever it is in (a table of any depth, an inline
// table, a table of an array of tables, a dotted or a quoted key: all of them are tables, or keys of tables, once read
// as TOML; `path = { dir = "…" }` names `dir`'s folder too).
void named_paths(const toml::node& node, std::vector<std::string>& out, bool named = false) {
  if (const auto* text = node.as_string()) {
    if (named) out.push_back(text->get());
  } else if (const auto* table = node.as_table()) {
    for (const auto& [key, child] : *table)  // under a key that names a path, every string below it does too
      named_paths(child, out, named || lower_ascii(std::string(key.str())).find("path") != std::string::npos);
  } else if (const auto* list = node.as_array()) {
    for (const auto& child : *list) named_paths(child, out, named);
  }
}

// hub.toml, the hub's own settings (and which packages are its own: `[packages]`).
fs::path hub_toml(const fs::path& root) { return root / ".paperboat" / "hub.toml"; }

// A folder named by `at` as a key under `base`: hub-relative, lower case, "/" between its parts and none at the end,
// no empty or "." part and ".." resolved (the lexical forms `ghost/pkg/`, `./ghost//pkg/.` and `ghost/x/../pkg` are one
// folder); "" for the hub itself; none when it leaves the hub (it names nothing in it).
std::optional<std::string> folder_key(const fs::path& at, const fs::path& base) {
  const fs::path rel = at.lexically_normal().lexically_relative(base);
  std::string key = rel.generic_string();
  while (!key.empty() && key.back() == '/') key.pop_back();
  if (rel.empty() || key == ".." || key.starts_with("../")) return std::nullopt;
  return key == "." ? std::string() : lower_ascii(key);
}

// The paths hub.toml names, as written. While it is gone or empty, the ones it named when it was last read. None: it
// can't be read or isn't TOML, or it is gone or empty and was never read.
std::optional<std::vector<std::string>> named_in_hub_toml(const fs::path& root) {
  static std::mutex lock;
  static std::map<std::string, std::vector<std::string>> last_read;  // by hub
  const fs::path file = hub_toml(root);
  std::error_code ec;
  std::string text;
  // a link is there, though it lead nowhere
  if (fs::symlink_status(file, ec).type() != fs::file_type::not_found) {
    ec.clear();
    const auto status = fs::status(file, ec);  // follows a link: one that leads nowhere, or to a folder, can't be read
    if (ec || !fs::is_regular_file(status)) return std::nullopt;
    std::ifstream in(file, std::ios::binary);
    if (!in) return std::nullopt;
    std::stringstream read;
    read << in.rdbuf();
    if (in.bad()) return std::nullopt;
    text = read.str();
  }
  if (text.starts_with("\xEF\xBB\xBF")) text.erase(0, 3);  // a byte order mark alone is an empty file too
  const std::string hub = canonical_or_normal(root).generic_string();
  const std::lock_guard guard(lock);
  if (text.find_first_not_of(" \t\r\n") == std::string::npos) {
    const auto last = last_read.find(hub);
    if (last == last_read.end()) return std::nullopt;
    return last->second;
  }
  std::vector<std::string> paths;
  try {
    named_paths(toml::parse(text), paths);
  } catch (...) {  // toml::parse_error, or anything else that stops it reading: not known is not none
    return std::nullopt;
  }
  last_read[hub] = paths;
  return paths;
}

Packages declared_packages(const fs::path& root) {
  Packages found;
  const auto paths = named_in_hub_toml(root);
  if (!paths) {
    found.unknown = true;
    return found;
  }
  const fs::path base = canonical_or_normal(root);
  for (const std::string& declared : *paths) {
    if (declared.empty()) continue;  // no path written: none named
    const fs::path abs = (root / declared).lexically_normal();
    // As it is written and where a link leads (the folder need not be there: both are then the written one). The hub's
    // root is no package of its own: Paperboat installs none that lies there.
    for (const auto& folder : {folder_key(abs, root.lexically_normal()), folder_key(canonical_or_normal(abs), base)})
      if (folder && !folder->empty()) found.folders.push_back(*folder);
  }
  return found;
}

// Whether `rel` is in `packages/` or in a folder hub.toml names as a package.
bool in_packages(const Packages& declared, const fs::path& rel) {
  const std::string rel_low = lower_ascii(rel.generic_string());
  if (under_dir(rel_low, "packages") || declared.unknown) return true;
  return std::ranges::any_of(declared.folders, [&](const std::string& dir) { return under_dir(rel_low, dir); });
}

// Whether the folder `dir` is a hub, or nothing can say so: its .paperboat can't be looked into.
bool is_hub(const fs::path& dir) {
  std::error_code ec;
  return fs::symlink_status(hub_toml(dir), ec).type() != fs::file_type::not_found;
}

// Whether `rel` is a hub inside the hub at `base`, or in one.
bool in_inner_hub(const fs::path& base, const fs::path& rel) {
  fs::path at = base;
  return std::ranges::any_of(rel, [&](const fs::path& part) { return is_hub(at /= part); });
}

// The hubs in the folder `dir`, by their paths from it; and a folder there that can't be looked into, as nothing says what
// is in it: that one alone, the walk goes on beside it ("." for `dir` itself). A link is none of its folders.
std::vector<std::string> hubs_in(const fs::path& dir) {
  std::vector<std::string> out;
  for (std::vector<fs::path> left{dir}; !left.empty();) {
    const fs::path folder = std::move(left.back());
    left.pop_back();
    std::error_code ec;
    for (fs::directory_iterator at(folder, ec), end; !ec && at != end; at.increment(ec)) {
      std::error_code gone;
      if (at->path().filename().string().starts_with('.') ||
          at->symlink_status(gone).type() != fs::file_type::directory)
        continue;
      if (is_hub(at->path())) out.push_back(at->path().lexically_relative(dir).generic_string());
      else left.push_back(at->path());
    }
    if (ec && ec != std::errc::no_such_file_or_directory && ec != std::errc::not_a_directory)
      out.push_back(folder.lexically_relative(dir).generic_string());
  }
  return out;
}

// hubs_in(root), which is looked for again after three seconds: a run is saved in many requests, and only the host makes a
// hub inside the hub.
std::vector<std::string> inner_hubs(const fs::path& root) {
  using Clock = std::chrono::steady_clock;
  static std::mutex lock;
  static std::map<fs::path, std::pair<Clock::time_point, std::vector<std::string>>> found;  // by hub
  const std::lock_guard guard(lock);
  const auto known = found.find(root);
  if (known != found.end() && Clock::now() - known->second.first < std::chrono::seconds(3)) return known->second.second;
  auto now = hubs_in(root);
  found[root] = {Clock::now(), now};
  return now;
}

}  // namespace

bool guest_path_allowed(const fs::path& root, const std::string& rel, bool write) {
  if (rel.empty() || rel.find('\\') != std::string::npos) return false;
  const fs::path norm = fs::path(rel).lexically_normal();
  if (norm.is_absolute() || has_hidden_segment(norm)) return false;
  const auto at = hubs::inside(root, rel);
  if (!at) return false;
  const fs::path base = canonical_or_normal(root);
  const fs::path real_rel = canonical_or_normal(*at).lexically_relative(base);
  if (real_rel.empty() || has_hidden_segment(real_rel)) return false;
  if (examples::inside(*at)) return false;
  // Reject symlinks anywhere along the requested path that point outside or to a hidden/package path.
  const Packages declared = write ? declared_packages(root) : Packages{};
  const auto hosts = [&](const fs::path& place) { return in_packages(declared, place) || in_inner_hub(base, place); };
  std::error_code ec;
  fs::path walk = root;
  for (const auto& part : norm) {
    walk /= part;
    if (fs::is_symlink(fs::symlink_status(walk, ec))) {
      const fs::path target = canonical_or_normal(walk).lexically_relative(base);
      if (target.empty() || has_hidden_segment(target)) return false;
      if (write && hosts(target)) return false;
    }
  }
  return !write || !(hosts(norm) || hosts(real_rel));
}

bool holds_hub(const fs::path& at) {
  std::error_code ec;
  return !fs::is_symlink(fs::symlink_status(at, ec)) && (is_hub(at) || !hubs_in(at).empty());
}

fs::path shared_folder() {
  const char* told = std::getenv("PAPERBOAT_STATION_ROOT");
  std::error_code ec;
  return told && *told ? fs::path(told) : fs::current_path(ec);
}

bool guest_file_allowed(const fs::path& root, const fs::path& file) {
  const auto at = followed(file);  // where it leads: also a link to a file the write would make
  if (!at) return false;
  const fs::path base = canonical_or_normal(root);
  const fs::path real = at->lexically_relative(base);
  if (real.empty() || *real.begin() == "..") return false;
  fs::path named = fs::absolute(file).lexically_normal().lexically_relative(root);  // a folder named on the way
  if (named.empty() || *named.begin() == "..") named = real;
  return guest_path_allowed(base, named.generic_string(), true) &&
         guest_path_allowed(base, real.generic_string(), true);
}

bool guest_move_allowed(const fs::path& root, const std::string& rel) {
  if (!guest_path_allowed(root, rel, true) || holds_hub(root / rel)) return false;
  const std::string rel_low = lower_ascii(fs::path(rel).lexically_normal().generic_string());
  return std::ranges::none_of(declared_packages(root).folders,
                              [&](const std::string& dir) { return under_dir(dir, rel_low); });
}

std::optional<std::vector<std::string>> guest_readonly(const fs::path& root) {
  Packages declared = declared_packages(root);
  if (declared.unknown) return std::nullopt;
  std::vector<std::string> out = inner_hubs(root);
  if (std::ranges::find(out, ".") != out.end()) return std::nullopt;
  out.insert(out.end(), declared.folders.begin(), declared.folders.end());
  out.emplace_back("packages");
  return out;
}

files::Beneath beneath(const fs::path& root, const fs::path& file) {
  const fs::path base = canonical_or_normal(root);
  return files::Beneath::under(base, file.lexically_relative(base).generic_string());
}

fs::path shared_root(const GatewayContext& gateway) {
  std::lock_guard lock(workspace_lock);
  if (!current_workspace.is_object() || current_workspace.value("hub", "") != gateway.hub_id) return {};
  return canonical_or_normal(current_workspace.value("root", ""));
}

// Taken: a folder or a [packages] entry has the name. Refused: hub.toml names that folder (or one in it, or around it) as
// a package's, can't be read, or packages/ is a link, a file or a hub of its own.
PackagePlace place_for_package(const fs::path& root, const std::string& name) {
  std::error_code ec;
  const auto packages = fs::symlink_status(root / "packages", ec);
  if (packages.type() != fs::file_type::not_found && !fs::is_directory(packages)) return PackagePlace::refused;
  if (is_hub(root / "packages")) return PackagePlace::refused;
  if (fs::symlink_status(root / "packages" / name, ec).type() != fs::file_type::not_found) return PackagePlace::taken;
  const Packages declared = declared_packages(root);
  if (declared.unknown) return PackagePlace::refused;
  try {
    if (const toml::table toml = toml::parse_file(hub_toml(root).string()); toml["packages"][name])
      return PackagePlace::taken;
  } catch (const toml::parse_error&) {
    return PackagePlace::refused;
  }
  const std::string rel = lower_ascii("packages/" + name);
  for (const std::string& dir : declared.folders)
    if (under_dir(rel, dir) || under_dir(dir, rel)) return PackagePlace::refused;
  return PackagePlace::free;
}

ix::HttpResponsePtr answer(const std::vector<Route>& table, const std::string& path, const ix::HttpRequestPtr& request,
                           const std::string& remote, const GatewayContext& gateway,
                           std::shared_ptr<paperboat::pbr::ServiceAnswer>* events) {
  const auto route = std::find_if(table.begin(), table.end(), [&](const Route& r) {
    return r.match == Match::exact ? path == r.path : path.starts_with(r.path);
  });
  if (route == table.end()) return nullptr;
  if (gateway.active && !route->guest_allowed) return refuse(403, say("simplicial.msg.not-shared"));
  Ask ask{path, request, {}, {}, gateway, events};
  if (route->guard != Guard::page) {
    if (!from_here(remote)) return refuse(403, say("simplicial.msg.hubs-here-only"));
    ask.cli = paperboat_cli();
  }
  if (route->guard == Guard::in_root) {
    if (gateway.active) {
      if (!query(request->uri, "folder").empty()) return refuse(403, say("simplicial.msg.not-this-folder"));
      const std::string requested_hub = query(request->uri, "hub");
      if (!requested_hub.empty() && requested_hub != gateway.hub_id)
        return refuse(403, say("simplicial.msg.not-this-folder"));
      ask.root = shared_root(gateway);
      if (ask.root.empty()) return refuse(403, say("simplicial.msg.not-this-folder"));
    } else {
      ask.root = root_of(ask.cli, request->uri);
    }
    std::error_code ec;
    if (ask.root.empty() || !fs::is_directory(ask.root, ec)) return refuse(404, say("simplicial.msg.no-hub-or-folder"));
  }
  return route->answer(ask);
}

}  // namespace paperboat::core::web
