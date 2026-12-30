#include "page_server.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/core/examples.hpp"
#include "paperboat/core/hubs.hpp"
#include "paperboat/core/process.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/core/subsystems.hpp"
#include "paperboat/core/workspace.hpp"

namespace paperboat::core::web {

namespace {

// The page's live settings, over its socket: the file as it is, then at each change (read again only when its time or
// size moves; a hand edit keeps the rev, so the content says whether it did change).
EventStream settings_events(const std::string& cli) {
  const auto gone = std::make_shared<std::atomic<bool>>(false);
  return {[cli, gone, stamp = std::string(), said = json()](std::string& piece) mutable {
            for (; !*gone; std::this_thread::sleep_for(std::chrono::milliseconds(250))) {
              const std::string now_stamp = workspace::settings_stamp();
              if (!said.is_null() && now_stamp == stamp) continue;
              stamp = now_stamp;
              if (json now = workspace::settings(cli); now != said) {
                said = std::move(now);
                piece = "data: " + said.dump() + "\n\n";
                return true;
              }
            }
            return false;
          },
          [gone] { *gone = true; }};
}

}  // namespace

// A guest's recent files: this shared hub's, by their paths in it, and only those a guest may read.
json shared_recent(const GatewayContext& gateway) {
  const fs::path root = shared_root(gateway);
  json rows = json::array();
  const json all = workspace::recent();
  for (const auto& e : all["recent"]) {
    if (root.empty() || e.value("kind", "") != "file") continue;
    const std::string rel = canonical_or_normal(e.value("path", "")).lexically_relative(root).generic_string();
    std::error_code ec;
    if (rel.empty() || rel == "." || rel == ".." || rel.starts_with("../") || !guest_path_allowed(root, rel, false) ||
        !fs::is_regular_file(root / rel, ec))
      continue;
    rows.push_back(
        {{"kind", "file"}, {"path", rel}, {"hub", gateway.hub_id}, {"app", e.value("app", "")}, {"at", e["at"]}});
  }
  return {{"version", 1}, {"recent", std::move(rows)}};
}

// GET /__paperboat/workspace: {workspace, home}. POST (from the page) {folder: path} | {hub: id} | {file: path} | {}:
// work in that folder (or the hub whose folder holds it), that hub, the folder or hub of that file ({workspace,
// path}: the file's path in it), or nothing (Close folder, Close hub). {file: path, stay: true}, a window's address: a
// folder or hub that is open stays, and `path` is answered only for a file in it. The store every app shares:
// GET /__paperboat/recent and /__paperboat/settings (its changes: a socket at /__paperboat/settings/events); POST
// {clear: true} and {theme} (from the page).
ix::HttpResponsePtr workspace_route(const Ask& a) {
  const std::string& path = a.path;
  const auto& request = a.request;
  const std::string& cli = a.cli;
  if (a.gateway.active) {
    if (path == "/__paperboat/recent" && request->method == "GET")
      return respond(200, "application/json", shared_recent(a.gateway).dump());
    if (path != "/__paperboat/workspace" || request->method != "GET")
      return refuse(403, say("simplicial.msg.not-shared"));
    std::lock_guard lock(workspace_lock);
    if (!current_workspace.is_object() || current_workspace.value("hub", "") != a.gateway.hub_id)
      return refuse(403, say("simplicial.msg.not-this-folder"));
    const std::string name = a.gateway.hub_name.empty() ? current_workspace.value("name", "") : a.gateway.hub_name;
    json ws = {{"kind", "hub"}, {"root", name}, {"name", name}, {"hub", a.gateway.hub_id}};
    if (current_workspace.contains("example")) ws["example"] = current_workspace["example"];
    return respond(200, "application/json", json{{"workspace", std::move(ws)}, {"home", ""}}.dump());
  }
  const bool post = request->method == "POST";
  if (post && !from_page(request)) return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
  const json body = post ? json::parse(request->body, nullptr, /*allow_exceptions=*/false) : json::object();
  if (post && !body.is_object()) return refuse(400, say("simplicial.msg.request", {{"why", "a JSON object"}}));
  if (path == "/__paperboat/recent") {
    if (post && body.value("clear", false)) workspace::forget();
    return respond(200, "application/json", workspace::recent().dump());
  }
  if (path == "/__paperboat/settings") {
    if (post) {  // a patch: `paperboat settings set` writes it, under the lock every app's writes share
      // on its stdin, piped: a patch of any size (an argument stops at 128 KiB, 32 K on Windows), no file of its own
      const auto r =
          ProcessRunner::run_sync({cli, "settings", "set", "--json"}, {}, {}, std::chrono::seconds(10), body.dump());
      if (r.timed_out) return refuse(504, say("simplicial.msg.settings-locked"));
      if (!r.ok()) {
        const json said = json::parse(r.stdout_text, nullptr, false);
        return refuse(502, say("simplicial.msg.paperboat-said",
                               {{"why", said.is_object() && said.contains("error") ? said["error"].get<std::string>()
                                        : r.stderr_text.empty()                    ? "can't run " + cli
                                                                                   : r.stderr_text}}));
      }
      return respond(200, "application/json", workspace::settings(cli).dump());
    }
    return respond(200, "application/json", workspace::settings(cli).dump());
  }
  if (path == kSettingsEvents) {
    if (!a.events) return socket_only();
    *a.events = settings_events(cli);
    return respond(200, "", "");
  }
  std::lock_guard lock(workspace_lock);
  json out = {{"home", workspace::typed("~").string()}};
  if (post) {
    std::error_code ec;
    json next;  // the hub or folder to work in, null for none
    if (body.contains("hub")) {
      const std::string id = body.value("hub", "");
      json h;
      for (const auto& k : hubs::known(cli)) {
        if (k.value("id", "") == id) h = k;
      }
      const fs::path root = h.is_object() ? fs::path(h.value("path", "")) : fs::path{};
      if (root.empty() || !fs::is_directory(root, ec) || !hubs::of(root))
        return refuse(404, say("simplicial.msg.hub-gone"));
      next = workspace::place_of(root);  // its id is the folder's own, as when the folder is opened
    } else if (body.contains("folder") || body.contains("file")) {
      const bool file = body.contains("file");
      const fs::path at = workspace::typed(body.value(file ? "file" : "folder", ""));
      const fs::path dir = file ? at.parent_path() : at;
      if (at.empty() || !fs::is_directory(dir, ec)) return refuse(404, say("simplicial.msg.no-folder"));
      if (body.value("stay", false) && current_workspace.is_object()) {
        if (!fs::is_regular_file(at, ec)) return refuse(404, say("simplicial.msg.not-found"));
        if (const auto rel = hubs::path_in(current_workspace["root"].get<std::string>(), at)) out["path"] = *rel;
        out["workspace"] = current_workspace;
        return respond(200, "application/json", out.dump());
      }
      next = workspace::place_of(dir);
      if (file)
        out["path"] = fs::weakly_canonical(at, ec).lexically_relative(next["root"].get<std::string>()).generic_string();
    }
    if (next.contains("problem")) {  // its hub.toml can't be read: refused, but the hub that is open stays as it is
      if (!current_workspace.is_object() || next["root"] != current_workspace.value("root", ""))
        return refuse(502, say("simplicial.msg.hub-unreadable", {{"why", next["problem"]}}));
      next = current_workspace;
    }
    current_workspace = next;
    if (current_workspace.is_object()) {
      platform::keep_tools_out_of(current_workspace["root"].get<std::string>());
      files::no_links_in(current_workspace["root"].get<std::string>());
      workspace::remember(current_workspace["kind"], current_workspace["root"].get<std::string>(),
                          current_workspace.value("hub", ""));
      clear_old_trash(current_workspace);
    }
  }
  out["workspace"] = current_workspace;
  return respond(200, "application/json", out.dump());
}

}  // namespace paperboat::core::web
