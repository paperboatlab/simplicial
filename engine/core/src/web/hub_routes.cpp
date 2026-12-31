#include "page_server.hpp"
#include "live_flow.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/core/examples.hpp"
#include "paperboat/core/guest_list.hpp"
#include "paperboat/core/hubs.hpp"
#include "paperboat/core/process.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/core/subsystems.hpp"
#include "paperboat/core/workspace.hpp"
#include "paperboat/core/write_failure.hpp"

namespace paperboat::core::web {

namespace {

// The hubs for the page's File › Open and Save as (paperboat#16): GET /__paperboat/hubs, a hub's files
// (GET /__paperboat/hub/files?hub=<id>, with desktop entries from hubs::entries and filtered shared .pst metadata from
// hubs::stations), and one .psf in it (GET to read, POST
// to write: /__paperboat/hub/file?hub=<id>&path=<in the hub>). Only for this computer, and a write only from the
// page itself (its own header, which a cross-site form can't send). Nothing when `path` isn't a hub or station route.
// Ctrl+K's Open example: <name> (paperboat#72): GET /__paperboat/examples (`paperboat example list --app simplicial`,
// [] without the CLI) and POST /__paperboat/example/open?id=<id>[&to=<folder>] (`paperboat example open <id> --to`:
// in place, a new window; `to`, the page's folder, is where the example's banner copies it), and the banner's
// POST /__paperboat/example/copy?id=<id>&to=<folder> (`paperboat example copy <id> --to <folder> --open`, paperboat#75).
// An example of a package you don't have (paperboat#296): the list has it too (`--index`), open answers 409 with
// {error, install}, and POST /__paperboat/package/plan?package=<name> says what installing it would add.
// Screenshot and annotate's Save (the kit's): screenshots/<name>.webp, .png or .scene.toml in the hub or
// folder this window has open, and bytes that are that kind of file, at most kShotMax. The route writes them as it writes a flow, but never
// through a link (screenshots/x.png -> ../flow.psf would put an image over a flow).
constexpr std::size_t kShotMax = std::size_t{32} << 20;  // a 4K window as PNG is well under it
constexpr std::uintmax_t kSharedStationBytesMax = std::uintmax_t{8} << 30;

bool no_symlink_path(const fs::path& root, const std::string& rel) {
  const fs::path path = rel;
  if (path.empty() || path.is_absolute()) return false;
  std::error_code ec;
  fs::path at = root;
  for (const auto& part : path.lexically_normal()) {
    at /= part;
    const auto status = fs::symlink_status(at, ec);
    if (ec || fs::is_symlink(status)) return false;
  }
  return true;
}

bool screenshot_file(const std::string& rel, const std::string& body) {
  constexpr std::string_view dir = "screenshots/";
  if (!rel.starts_with(dir)) return false;
  const std::string name = rel.substr(dir.size());
  if (name.empty() || name.starts_with(".") || name.find_first_of("/\\") != std::string::npos) return false;
  if (name.ends_with(".png")) return body.starts_with(std::string_view("\x89PNG\r\n\x1a\n", 8));
  if (name.ends_with(".webp")) return body.size() >= 12 && body.starts_with("RIFF") && body.compare(8, 4, "WEBP") == 0;
  return name.ends_with(".scene.toml") && body.find('\0') == std::string::npos;
}

ix::HttpResponsePtr not_from_page() { return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}})); }
bool posted(const ix::HttpRequestPtr& request) { return request->method == "POST" && from_page(request); }

// Run › Manage runtimes…: the Launcher on its Runtimes page (paperboat#69); ?page=packages: Find in Packages…;
// ?page=apps: an app that isn't installed
ix::HttpResponsePtr launcher(const Ask& a) {
  if (!posted(a.request)) return not_from_page();
  const std::string asked = query(a.request->uri, "page");
  const std::string on = asked == "packages" ? "toolkits" : asked == "apps" ? "apps" : "runtimes";
  const auto r = ProcessRunner::run_sync({a.cli, "launcher", "--page", on}, {}, {}, std::chrono::seconds(10));
  return r.ok() ? respond(200, "application/json", "{}")
                : refuse(502, say("simplicial.msg.paperboat-said",
                                  {{"why", r.stderr_text.empty() ? "can't run " + a.cli : r.stderr_text}}));
}

// The examples a guest gets: Paperboat's and the hub's own (GuestList), with no path of this computer's and nothing to
// install with. From a Paperboat that doesn't say which those are: the ones it ships and the ones in the hub's folder.
json guest_examples(const Ask& a) {
  const fs::path root = shared_root(a.gateway);
  const auto known = GuestList::ask(a.cli, root);
  const auto named = [&](const json& e) {
    if (known.told()) return known.example(e["id"]);
    if (e.value("source", "") == "examples") return true;
    const auto at = e.find("path");  // null for one of a package that isn't installed
    if (root.empty() || at == e.end() || !at->is_string() || at->get<std::string>().empty()) return false;
    const fs::path in = canonical_or_normal(at->get<std::string>()).lexically_relative(root);
    return !in.empty() && *in.begin() != "..";
  };
  json out = json::array();
  for (const auto& e : hubs::examples(a.cli)) {
    if (!named(e)) continue;
    json row = json::object();
    for (const char* key : {"id", "name", "app", "description", "source", "package", "version"})
      if (e.contains(key)) row[key] = e[key];
    out.push_back(std::move(row));
  }
  return out;
}

ix::HttpResponsePtr example_list(const Ask& a) {
  return respond(200, "application/json", (a.gateway.active ? guest_examples(a) : hubs::examples(a.cli)).dump());
}

// What Ctrl K can find that this station doesn't have: Paperboat's list. A guest's page asks the share for theirs.
ix::HttpResponsePtr paperboat_list(const Ask& a) {
  return respond(200, "application/json", hubs::paperboat_list(a.cli).dump());
}

// A guest's Copy of an example: into a new folder at the top of the shared hub, never a place the guest names. What
// Paperboat says names this computer's paths, so it stays in this server's log.
ix::HttpResponsePtr copy_into_shared_hub(const Ask& a) {
  const std::string id = query(a.request->uri, "id");
  if (!query(a.request->uri, "to").empty()) return refuse(403, say("simplicial.msg.not-this-folder"));
  const fs::path root = shared_root(a.gateway);
  const std::string folder = id.substr(id.rfind('/') + 1);  // the copy's name, as `example copy` makes it
  if (root.empty() || folder.empty() || !guest_path_allowed(root, folder, true))
    return refuse(403, say("simplicial.msg.not-this-folder"));
  std::error_code ec;
  if (fs::exists(fs::symlink_status(root / folder, ec)))
    return refuse(409, say("simplicial.msg.in-hub-already", {{"name", folder}}));
  // one the guest wasn't told of is answered as one there isn't
  const bool told = std::ranges::any_of(guest_examples(a), [&](const json& e) { return e["id"] == id; });
  const json r = told ? hubs::copy_example(a.cli, id, root.string(), /*open=*/false) : json{{"error", "not listed"}};
  if (r.contains("error")) {
    std::cerr << "simplicial: a guest's copy of " << id << " failed: " << r["error"].get<std::string>() << std::endl;
    return refuse(502, say("simplicial.msg.copy-failed"));
  }
  return respond(200, "application/json", json{{"path", folder}}.dump());
}

ix::HttpResponsePtr example_open_or_copy(const Ask& a) {
  if (!posted(a.request)) return not_from_page();
  if (a.gateway.active) return copy_into_shared_hub(a);
  const std::string id = query(a.request->uri, "id"), to = query(a.request->uri, "to");
  const json r = a.path.ends_with("/open") ? hubs::open_example(a.cli, id, to) : hubs::copy_example(a.cli, id, to);
  if (r.contains("install") || r.contains("needs_app"))
    return respond(409, "application/json", r.dump());  // a package or newer app you don't have: the page offers it
  return r.contains("error")
             ? refuse(502, say("simplicial.msg.paperboat-said", {{"why", r["error"].get<std::string>()}}))
             : respond(200, "application/json", r.dump());
}

// the block library's Subsystems shelf: the .pss files packages installed (subsystems.hpp), each with what it holds
ix::HttpResponsePtr subsystem_shelf(const Ask&) { return respond(200, "application/json", subsystems::shelf().dump()); }

ix::HttpResponsePtr hub_list(const Ask& a) { return respond(200, "application/json", hubs::list(a.cli).dump()); }

// the hub's other apps (paperboat-ui#129): the installed ones and the types each opens (`app list`, apps.toml
// `opens`), and what runs now (`session list`, Switch app…); [] without the CLI
ix::HttpResponsePtr hub_apps_or_sessions(const Ask& a) {
  if (a.gateway.active && !a.path.ends_with("/apps")) return refuse(403, say("simplicial.msg.not-shared"));
  const auto r = ProcessRunner::run_sync({a.cli, a.path.ends_with("/apps") ? "app" : "session", "list", "--json"}, {},
                                         {}, std::chrono::seconds(10));
  const json list = r.ok() ? json::parse(r.stdout_text, nullptr, false) : json::array();
  if (!list.is_array()) return respond(200, "application/json", "[]");
  if (!a.gateway.active) return respond(200, "application/json", list.dump());
  // For shared-hub guests, expose only safe app descriptors without host paths.
  json safe = json::array();
  for (const auto& item : list) {
    if (!item.is_object()) continue;
    const std::string name = item.value("name", "");
    if (name != "malachite" && name != "simplicial") continue;
    // The CLI reports an installation record or null. Never send that record to a guest.
    const auto installed = item.find("installed");
    const bool present = installed != item.end() && (installed->is_object() || *installed == true);
    json row = {{"name", name}, {"label", item.value("label", name)}, {"installed", present}};
    if (item.contains("opens") && item["opens"].is_array()) row["opens"] = item["opens"];
    safe.push_back(std::move(row));
  }
  return respond(200, "application/json", safe.dump());
}

ix::HttpResponsePtr hub_files(const Ask& a) {
  if (a.gateway.active) {
    json visible = json::array();
    std::vector<fs::path> packages;
    std::map<std::string, json> station_by_path;
    std::map<std::string, std::string> station_warnings;
    std::error_code ec;
    for (const auto& entry : hubs::files(a.root)) {
      const std::string path = entry.value("path", "");
      if (!guest_path_allowed(a.root, path, false)) continue;
      visible.push_back(entry);
      if (entry.value("kind", "") != "file" || !path.ends_with(".pst")) continue;
      if (!no_symlink_path(a.root, path)) {
        station_warnings[path] = "Station package links aren't followed in shared hubs.";
        continue;
      }
      const auto at = hubs::inside(a.root, path);
      if (!at || at->extension() != ".pst") {
        station_warnings[path] = "Station package couldn't be read.";
        continue;
      }
      const auto status = fs::symlink_status(*at, ec);
      if (ec || fs::is_symlink(status) || !fs::is_regular_file(status)) {
        station_warnings[path] = "Station package couldn't be read.";
        ec.clear();
        continue;
      }
      const auto size = fs::file_size(*at, ec);
      if (ec || size > kSharedStationBytesMax) {
        station_warnings[path] = "Station package is too large to inspect in a shared hub.";
        ec.clear();
        continue;
      }
      packages.push_back(*at);
    }
    // Read every filtered, in-hub .pst path in one batch so listing order never hides a
    // later package. The desktop reader has a fixed timeout; oversized and unreadable files
    // get an explicit warning and don't reach it.
    const fs::path canonical_root = fs::weakly_canonical(a.root, ec);
    if (!ec) {
      for (const auto& station : hubs::stations(packages)) {
        if (station.name.empty() || station.sha256.size() != 64) continue;
        const fs::path canonical_package = fs::weakly_canonical(station.at, ec);
        if (ec) {
          ec.clear();
          continue;
        }
        const std::string path = canonical_package.lexically_relative(canonical_root).generic_string();
        if (path.empty() || path.starts_with("..")) continue;
        station_by_path[path] = {{"name", station.name}, {"version", station.version}, {"sha256", station.sha256}};
      }
    }
    // The same rows a desktop listing has (hubs::annotate): each file's modification time, and for a flow its header
    // and the package it resolves to. A shared hub looks nowhere but in its own visible packages.
    std::vector<hubs::StationInfo> in_hub;
    for (const auto& [path, station] : station_by_path)
      in_hub.push_back({fs::path(path),
                        station.at("name").get<std::string>(),
                        station.at("version").get<std::string>(),
                        station.at("sha256").get<std::string>(),
                        0,
                        {}});
    // Nothing else of this computer is looked at (no running host, no installed station), but the one station every
    // window has: the built-in Scratchpad, which a flow saved on it names. In a shared hub a header with no name at all
    // is the Scratchpad's too (the page reads it so: a flow a pre-fix session saved).
    hubs::Elsewhere built_in;
    built_in.installed.push_back({fs::path(), "scratchpad", "", "", 0, {}});
    built_in.installed.push_back({fs::path(), "", "", "", 0, {}});
    hubs::annotate(visible, a.root, in_hub, built_in);
    for (auto& entry : visible) {
      const std::string path = entry.value("path", "");
      if (entry.contains("station") || !path.ends_with(".pst")) continue;
      if (auto warning = station_warnings.find(path); warning != station_warnings.end())
        entry["warn"] = warning->second;
      else if (entry.value("kind", "") == "file")
        entry["warn"] = "Station package metadata couldn't be read within the shared listing limit.";
    }
    return respond(200, "application/json", visible.dump());
  }
  return respond(200, "application/json", hubs::entries(a.root, hubs::elsewhere()).dump());
}

// another app's page on the folder or hub `on`, or on its Start page with none: `paperboat app open <app> <root>
// --no-open`'s url, ending in "/"; the CLI's refusal as a 502 (else null). Never a window the CLI opens: the page morphs
// or opens one as the setting says (the kit's openInApp)
ix::HttpResponsePtr page_of(const Ask& a, const std::string& app, const fs::path& on, std::string& url) {
  const auto r =
      ProcessRunner::run_sync({a.cli, "app", "open", app, on.empty() ? "--start" : on.string(), "--no-open", "--json"},
                              {}, {}, std::chrono::seconds(60));
  const json said = json::parse(r.stdout_text, nullptr, false);
  if (!r.ok() || !said.is_object() || !said.contains("url") || !said["url"].is_string())
    return refuse(502, say("simplicial.msg.paperboat-said",
                           {{"why", said.is_object() && said.contains("error") && said["error"].is_string()
                                        ? said["error"].get<std::string>()
                                        : "can't open " + app}}));
  url = said["url"].get<std::string>();
  if (url.empty() || url.back() != '/') url += '/';
  return nullptr;
}
bool is_app_name(const std::string& app) {
  return !app.empty() && app.front() != '-' && std::all_of(app.begin(), app.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
  });
}

// POST /__paperboat/app/open?app=<name>: another app's page on what this window has open (Ctrl K's row for the app)
ix::HttpResponsePtr app_open(const Ask& a) {
  if (!posted(a.request)) return not_from_page();
  const std::string app = query(a.request->uri, "app");
  if (!is_app_name(app)) return refuse(400, say("simplicial.msg.request", {{"why", "an app"}}));
  std::string url;
  if (auto refused = page_of(a, app, opened_root(), url)) return refused;
  return respond(200, "application/json", json{{"url", url}}.dump());
}

// POST /__paperboat/app/reopen?action=update|install&app=<name>[&dry=1][&example=<id>]: dry-run or run
// `paperboat app update|install <app> --reopen` (and `--example <id>` to open afterwards).
ix::HttpResponsePtr app_reopen(const Ask& a) {
  if (!posted(a.request)) return not_from_page();
  const std::string action = query(a.request->uri, "action");
  const std::string app = query(a.request->uri, "app");
  const std::string example = query(a.request->uri, "example");
  const bool dry = query(a.request->uri, "dry") == "1";
  if ((action != "update" && action != "install") || !is_app_name(app))
    return refuse(400, say("simplicial.msg.request", {{"why", "action (update or install) and app"}}));
  if (!example.empty() && (example.front() == '-' || std::any_of(example.begin(), example.end(), [](unsigned char c) {
                             return c < 0x20 || c == 0x7f;
                           })))
    return refuse(400, say("simplicial.msg.request", {{"why", "an example id"}}));
  std::vector<std::string> argv = {a.cli, "app", action, app, "--reopen"};
  if (dry) {
    argv.push_back("--dry-run");
  } else if (!example.empty()) {
    argv.push_back("--example");
    argv.push_back(example);
  }
  argv.push_back("--json");
  const auto r = ProcessRunner::run_sync(argv, {}, {}, std::chrono::seconds(dry ? 60 : 120));
  const json doc = json::parse(r.stdout_text, nullptr, /*allow_exceptions=*/false);
  if (r.ok() && doc.is_object() && !doc.contains("error")) return respond(200, "application/json", doc.dump());
  std::string why = doc.is_object() && doc.contains("error") && doc["error"].is_string()
                        ? doc["error"].get<std::string>()
                        : r.stderr_text;
  while (!why.empty() && std::isspace(static_cast<unsigned char>(why.back()))) why.pop_back();
  return refuse(502, say("simplicial.msg.paperboat-said",
                         {{"why", why.empty() ? "can't run " + a.cli + " app " + action + " " + app : why}}));
}

// POST /__paperboat/hub/open?hub=|folder=&path=<in it>&app=<name>: another app's page on this hub or folder, at that
// file (`paperboat app open <app> <root> --no-open`, `?open=<path>`): a file the hub tree picks that the app opens
ix::HttpResponsePtr hub_open(const Ask& a) {
  if (!posted(a.request)) return not_from_page();
  const std::string app = query(a.request->uri, "app"), rel = query(a.request->uri, "path");
  if (a.gateway.active && !guest_path_allowed(a.root, rel, false))
    return refuse(403, say("simplicial.msg.not-this-folder"));
  std::error_code ec;
  const auto at = hubs::inside(a.root, rel);
  if (!is_app_name(app) || !at || !fs::is_regular_file(*at, ec))
    return refuse(400, say("simplicial.msg.request", {{"why", "an app and a file in the hub or folder"}}));
  std::string url;
  if (a.gateway.active) {
    if (a.gateway.hub_base.empty() || (app != "malachite" && app != "simplicial"))
      return refuse(403, say("simplicial.msg.not-shared"));
    url = a.gateway.hub_base + "/" + app + "/";
  } else if (auto refused = page_of(a, app, a.root, url)) {
    return refused;
  }
  const std::string open = percent_encoded(at->lexically_relative(fs::weakly_canonical(a.root, ec)).generic_string());
  return respond(200, "application/json", json{{"url", url + "?open=" + open}}.dump());
}

// A preview never changes recent files. Only the page can read a visible file of its open workspace.
ix::HttpResponsePtr hub_preview(const Ask& a) {
  if (a.request->method != "GET" || !from_page(a.request)) return not_from_page();
  if (const fs::path open = opened_root(); open.empty() || canonical_or_normal(a.root) != open)
    return refuse(403, say("simplicial.msg.not-this-folder"));
  const std::string rel = query(a.request->uri, "path");
  if (a.gateway.active && !guest_path_allowed(a.root, rel, false))
    return refuse(403, say("simplicial.msg.not-this-folder"));
  const auto file = hubs::inside(a.root, rel);
  std::error_code ec;
  if (!file || !fs::is_regular_file(*file, ec) ||
      !hubs::inside(a.root, file->lexically_relative(canonical_or_normal(a.root)).generic_string()))
    return refuse(404, say("simplicial.msg.not-found"));
  // The kit reads at most 20 MiB for a picture. One extra byte tells it the file is too big.
  try {
    return respond(200, "application/octet-stream", beneath(a.root, *file).whole(20 * 1024 * 1024 + 1));
  } catch (const std::runtime_error&) {
    return refuse(404, say("simplicial.msg.not-found"));
  }
}

// GET /__paperboat/hub/subsystems?hub=|folder=: every .pss file in it with what it holds, [{path, pss}], for the block
// library's Subsystems shelf (#243). All in one answer: a hub may have thousands, and a hub's folder is looked up anew
// for each request. One that isn't JSON or can't be read is left out, and a guest gets the ones their listing has.
ix::HttpResponsePtr hub_subsystems(const Ask& a) {
  json out = json::array();
  for (const auto& entry : hubs::files(a.root)) {
    const std::string path = entry.value("path", "");
    if (entry.value("kind", "") != "file" || !path.ends_with(".pss")) continue;
    if (a.gateway.active && !guest_path_allowed(a.root, path, false)) continue;
    const auto file = hubs::inside(a.root, path);
    if (!file) continue;
    try {
      if (json doc = json::parse(beneath(a.root, *file).whole(), nullptr, false); doc.is_object())
        out.push_back({{"path", path}, {"pss", std::move(doc)}});
    } catch (const std::runtime_error&) {  // gone since it was listed, or not to be read
    }
  }
  return respond(200, "application/json", out.dump());
}

// GET or POST /__paperboat/hub/file?hub=|folder=&path=: a flow or subsystem file to read or write, or a screenshot to
// write
ix::HttpResponsePtr hub_file(const Ask& a) {
  const auto& request = a.request;
  const fs::path& root = a.root;
  std::error_code ec;
  const std::string rel = query(request->uri, "path");
  if (a.gateway.active && !guest_path_allowed(root, rel, request->method == "POST"))
    return refuse(403, say("simplicial.msg.not-this-folder"));
  const auto file = hubs::inside(root, rel);
  // a screenshot Save writes (only a write: what it writes isn't a file Simplicial opens or remembers)
  const bool shot = request->method == "POST" && screenshot_file(rel, request->body);
  if (!file ||
      (!shot && file->extension() != ".psf" && file->extension() != ".pss"))  // a flow, or a subsystem file (#235)
    return refuse(400, say("simplicial.msg.not-a-flow-file"));
  if (shot && request->body.size() > kShotMax)
    return refuse(413, say("simplicial.msg.bad-request", {{"why", "a screenshot is at most 32 MiB"}}));
  if (shot && fs::is_symlink(fs::symlink_status(root / rel, ec)))
    return refuse(400, say("simplicial.msg.bad-request", {{"why", "a screenshot isn't written through a link"}}));
  const std::string hub = query(request->uri, "folder").empty() ? query(request->uri, "hub") : "";
  if (request->method == "GET") {
    std::string text;
    try {
      text = beneath(root, *file).whole();
    } catch (const std::runtime_error&) {
      return refuse(404, say("simplicial.msg.not-found"));
    }
    if (!a.gateway.active) workspace::remember("file", *file, hub);
    return respond(200, "application/json", text);
  }
  if (request->method != "POST" || !from_page(request))
    return refuse(405, say("simplicial.msg.post-from-page", {{"what", " writes a file"}}));
  // only into the folder or hub this window has open (simplicial#435): `folder=` or `hub=` is that place, by any name
  // (a link to it too), never another one, one inside it or around it; the path stays in it (hubs::inside)
  if (const fs::path open = opened_root(); open.empty() || canonical_or_normal(root) != open)
    return refuse(403, say("simplicial.msg.not-this-folder"));
  if (examples::inside(*file))  // read-only (paperboat#75): the banner's Copy makes one to change
    return refuse(403, say("simplicial.msg.example-read-only", {{"name", file->filename().string()}}));
  std::lock_guard writer(file_writer);
  if (editing_live(*file)) return refuse(409, say("simplicial.msg.flow-live"));
  // create=1: only as a new file. An imported flow never takes the place of one that came in since the page listed the
  // hub, nor a .pss saved from a flow that of one that is there, unless Replace was chosen; and a legacy linked draft,
  // which may have only the visible fields, can be rescued under a new name but must never replace a complete file.
  // Asked again just before the file is put in place.
  const bool create = !shot && query(request->uri, "create") == "1";
  const auto taken = [&] {
    std::error_code why;
    return fs::symlink_status(*file, why).type() != fs::file_type::not_found;  // what can't be told counts as there
  };
  const auto exists = [&] { return refuse(409, say("simplicial.msg.flow-exists", {{"name", rel}})); };
  if (create && taken()) return exists();
  const auto now = [&]() -> std::optional<std::string> {
    try {
      return beneath(root, *file).whole();
    } catch (const std::runtime_error&) {  // none there
      return std::nullopt;
    }
  };
  const auto changed = [] { return refuse(409, say("simplicial.msg.flow-changed")); };
  // What is saved takes the place of the file as this request found it, and of nothing that another program wrote since:
  // a shared hub's page server writes what its guests change.
  const std::optional<std::string> there = shot || create ? std::nullopt : now();
  std::optional<std::string> text;
  // compare=1: over the flow as the window opened it (`before`), and over no other. What another program wrote since, or
  // a live session whose last editor has left, stays as it is, in a hub, in a folder and for a file opened alone. One that
  // is gone is written anew: nobody's work is there to lose.
  if (file->extension() == ".psf" && query(request->uri, "compare") == "1") {
    const auto body = json::parse(request->body);
    if (there) {
      const auto disk = json::parse(*there, nullptr, false);
      if (disk.is_discarded() || disk != body.at("before")) return changed();  // a discarded one is != to nothing
    }
    text = body.at("text").get<std::string>();
  }
  const auto unchanged = [&] { return shot || (create ? !taken() : now() == there); };
  if (auto failure = write_file(root, *file, text ? *text : request->body, unchanged, create))
    return failure->statusCode != 412 ? failure : create ? exists() : changed();
  if (!shot && !a.gateway.active) workspace::remember("file", *file, hub);
  return respond(200, "application/json", "{}");
}

ix::HttpResponsePtr not_found(const Ask&) { return refuse(404, say("simplicial.msg.not-found")); }

}  // namespace

ix::HttpResponsePtr write_file(const fs::path& root, const fs::path& file, const std::string& bytes,
                               const std::function<bool()>& unchanged, bool as_new) {
  const std::string name = file.filename().string();
  if (read_only(file)) return refuse(403, say("simplicial.msg.file-read-only", {{"name", name}}));
  try {
    const files::Beneath at = beneath(root, file);
    at.make_parents();
    // through a hidden file beside it: a sync client never sees half a file. Held for that step, so that no other
    // program writes between `unchanged` and it
    const bool put = at.put(
        bytes,
        {.only_new = as_new, .still = [&] { return !unchanged || (unchanged() && !read_only(file)); }, .hold = true});
    return put ? nullptr : respond(412, "application/json", "{}");
  } catch (const files::Refused&) {
    return refuse(403, say("simplicial.msg.not-this-folder"));
  } catch (const fs::filesystem_error& e) {
    return refuse(500, cant_write(name, e.code()));
  }
}

std::vector<Route> hub_routes() {
  using enum Match;
  using enum Guard;
  const auto subject =
      [](ix::HttpResponsePtr (*route)(const std::string&, const ix::HttpRequestPtr&, const std::string&)) {
        return [route](const Ask& a) { return route(a.path, a.request, a.cli); };
      };
  // a guest's make and pack are the same routes, on the shared hub's files only
  const auto make_or_pack = [](const Ask& a) {
    return a.gateway.active ? shared_package_route(a) : package_route(a.path, a.request, a.cli);
  };
  return {
      {"/__paperboat/launcher", exact, here, launcher, false},
      {"/__paperboat/list", exact, here, paperboat_list, false},
      {"/__paperboat/app/open", exact, here, app_open, false},
      {"/__paperboat/app/reopen", exact, here, app_reopen, false},
      {"/__paperboat/examples", exact, here, example_list, true},
      {"/__paperboat/example/open", exact, here, example_open_or_copy, false},
      {"/__paperboat/example/copy", exact, here, example_open_or_copy, true},
      {"/__paperboat/station/", prefix, here, subject(station_route), false},
      {"/__paperboat/package/make", exact, here, make_or_pack, true},
      {"/__paperboat/package/pack", exact, here, make_or_pack, true},
      {"/__paperboat/package/", prefix, here, subject(package_route), false},
      {"/__paperboat/subsystems", exact, here, subsystem_shelf, false},
      {"/__paperboat/workspace", exact, here, workspace_route, true},
      {"/__paperboat/recent", exact, here, workspace_route, true},
      {"/__paperboat/settings", exact, here, workspace_route, false},
      {kSettingsEvents, exact, here, workspace_route, false},
      {"/__paperboat/hubs", exact, here, hub_list, false},
      {"/__paperboat/hub/apps", exact, here, hub_apps_or_sessions, true},
      {"/__paperboat/hub/sessions", exact, here, hub_apps_or_sessions, false},
      {"/__paperboat/hub/files", exact, in_root, hub_files, true},
      {"/__paperboat/hub/open", exact, in_root, hub_open, true},
      {"/__paperboat/hub/preview", exact, in_root, hub_preview, true},
      {"/__paperboat/hub/presence", exact, in_root, hub_presence, true},
      {"/__paperboat/hub/live", exact, in_root, live_flow, true},
      {"/__paperboat/hub/file", exact, in_root, hub_file, true},
      {"/__paperboat/hub/subsystems", exact, in_root, hub_subsystems, true},
      {"/__paperboat/hub/add", exact, in_root, hub_add, true},
      {"/__paperboat/hub/trash", prefix, in_root, hub_trash, true},
      {"/__paperboat/hub", prefix, in_root, not_found, false},
  };
}

}  // namespace paperboat::core::web
