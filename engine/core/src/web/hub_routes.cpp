#include "page_server.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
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

// The hubs for the page's File › Open and Save as (paperboat#16): GET /__paperboat/hubs, a hub's files
// (GET /__paperboat/hub/files?hub=<id>, with their stations: hubs::entries), and one .psf in it (GET to read, POST
// to write: /__paperboat/hub/file?hub=<id>&path=<in the hub>). Only for this computer, and a write only from the
// page itself (its own header, which a cross-site form can't send). Nothing when `path` isn't a hub or station route.
// Ctrl+K's Open example: <name> (paperboat#72): GET /__paperboat/examples (`paperboat example list --app simplicial`,
// [] without the CLI) and POST /__paperboat/example/open?id=<id>[&to=<folder>] (`paperboat example open <id> --to`:
// in place, a new window; `to`, the page's folder, is where the example's banner copies it), and the banner's
// POST /__paperboat/example/copy?id=<id>&to=<folder> (`paperboat example copy <id> --to <folder> --open`, paperboat#75).
// An example of a package you don't have (paperboat#296): the list has it too (`--index`), open answers 409 with
// {error, install}, and POST /__paperboat/package/plan?package=<name> says what installing it would add.
// Screenshot and annotate's Save (the kit's, Alt S): screenshots/<name>.webp, .png or .scene.toml in the hub or
// folder this window has open, and bytes that are that kind of file, at most kShotMax. The route writes them as it writes a flow, but never
// through a link (screenshots/x.png -> ../flow.psf would put an image over a flow).
constexpr std::size_t kShotMax = std::size_t{32} << 20;  // a 4K window as PNG is well under it

static bool screenshot_file(const std::string& rel, const std::string& body) {
  constexpr std::string_view dir = "screenshots/";
  if (!rel.starts_with(dir)) return false;
  const std::string name = rel.substr(dir.size());
  if (name.empty() || name.starts_with(".") || name.find_first_of("/\\") != std::string::npos) return false;
  if (name.ends_with(".png")) return body.starts_with(std::string_view("\x89PNG\r\n\x1a\n", 8));
  if (name.ends_with(".webp")) return body.size() >= 12 && body.starts_with("RIFF") && body.compare(8, 4, "WEBP") == 0;
  return name.ends_with(".scene.toml") && body.find('\0') == std::string::npos;
}

ix::HttpResponsePtr hub_route(const std::string& path, const ix::HttpRequestPtr& request, const std::string& remote) {
  const bool station = path.starts_with("/__paperboat/station/");
  const bool store =
      path == "/__paperboat/workspace" || path == "/__paperboat/recent" || path == "/__paperboat/settings";
  const bool launcher = path == "/__paperboat/launcher";
  const bool example =
      path == "/__paperboat/examples" || path == "/__paperboat/example/open" || path == "/__paperboat/example/copy";
  const bool package = path.starts_with("/__paperboat/package/");
  const bool shelf = path == "/__paperboat/subsystems";
  if (!path.starts_with("/__paperboat/hub") && !station && !store && !launcher && !example && !package && !shelf)
    return nullptr;
  if (!from_here(remote)) return refuse(403, say("simplicial.msg.hubs-here-only"));
  const std::string cli = paperboat_cli();
  if (launcher) {  // Run › Manage runtimes…: the Launcher on its Runtimes page (paperboat#69); ?page=packages: Find in Packages…
    if (request->method != "POST" || !from_page(request))
      return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
    const std::string on =
        query(request->uri, "page") == "packages" ? "toolkits" : "runtimes";  // the Launcher's Packages page
    const auto r = ProcessRunner::run_sync({cli, "launcher", "--page", on}, {}, {}, std::chrono::seconds(10));
    return r.ok() ? respond(200, "application/json", "{}")
                  : refuse(502, say("simplicial.msg.paperboat-said",
                                    {{"why", r.stderr_text.empty() ? "can't run " + cli : r.stderr_text}}));
  }
  if (path == "/__paperboat/examples") return respond(200, "application/json", hubs::examples(cli).dump());
  if (path == "/__paperboat/example/open" || path == "/__paperboat/example/copy") {
    if (request->method != "POST" || !from_page(request))
      return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
    const std::string id = query(request->uri, "id"), to = query(request->uri, "to");
    const json r = path.ends_with("/open") ? hubs::open_example(cli, id, to) : hubs::copy_example(cli, id, to);
    if (r.contains("install"))
      return respond(409, "application/json", r.dump());  // a package you don't have: the page offers it
    return r.contains("error")
               ? refuse(502, say("simplicial.msg.paperboat-said", {{"why", r["error"].get<std::string>()}}))
               : respond(200, "application/json", r.dump());
  }
  if (station) return station_route(path, request, cli);
  if (package) return package_route(path, request, cli);
  // the block library's Subsystems shelf: the .pss files packages installed (subsystems.hpp), each with what it holds
  if (shelf) return respond(200, "application/json", subsystems::shelf().dump());
  if (store) return workspace_route(path, request, cli);
  if (path == "/__paperboat/hubs") return respond(200, "application/json", hubs::list(cli).dump());
  // the hub's other apps (paperboat-ui#129): the installed ones and the types each opens (`app list`, apps.toml
  // `opens`), and what runs now (`session list`, Switch app…); [] without the CLI
  if (path == "/__paperboat/hub/apps" || path == "/__paperboat/hub/sessions") {
    const auto r = ProcessRunner::run_sync({cli, path.ends_with("/apps") ? "app" : "session", "list", "--json"}, {}, {},
                                           std::chrono::seconds(10));
    const json list = r.ok() ? json::parse(r.stdout_text, nullptr, false) : json::array();
    return respond(200, "application/json", list.is_array() ? list.dump() : "[]");
  }
  const fs::path root = root_of(cli, request->uri);
  std::error_code ec;
  if (root.empty() || !fs::is_directory(root, ec)) return refuse(404, say("simplicial.msg.no-hub-or-folder"));
  if (path == "/__paperboat/hub/files")
    return respond(200, "application/json", hubs::entries(root, hubs::elsewhere()).dump());
  // another app's page on this hub or folder: `paperboat app open <app> <root> --no-open`'s url, ending in "/"; the
  // CLI's refusal as a 502 (else null). Never a window the CLI opens: the page morphs or opens one as the setting says
  // (the kit's openInApp)
  const auto page_of = [&](const std::string& app, std::string& url) -> ix::HttpResponsePtr {
    const auto r = ProcessRunner::run_sync({cli, "app", "open", app, root.string(), "--no-open", "--json"}, {}, {},
                                           std::chrono::seconds(60));
    const json said = json::parse(r.stdout_text, nullptr, false);
    if (!r.ok() || !said.is_object() || !said.contains("url") || !said["url"].is_string())
      return refuse(502, say("simplicial.msg.paperboat-said",
                             {{"why", said.is_object() && said.contains("error") && said["error"].is_string()
                                          ? said["error"].get<std::string>()
                                          : "can't open " + app}}));
    url = said["url"].get<std::string>();
    if (url.empty() || url.back() != '/') url += '/';
    return nullptr;
  };
  // POST: Open in Malachite (the well's menu): Malachite's page on this hub, for the page to go to (QA of Morph mode, B3:
  // it opened a second window and server, whatever the setting said)
  if (path == "/__paperboat/hub/malachite") {
    if (request->method != "POST" || !from_page(request))
      return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
    std::string url;
    if (auto refused = page_of("malachite", url)) return refused;
    return respond(200, "application/json", json{{"url", url}}.dump());
  }
  // POST /__paperboat/hub/open?hub=|folder=&path=<in it>&app=<name>: another app's page on this hub or folder, at that
  // file (`paperboat app open <app> <root> --no-open`, `?open=<path>`): a file the hub tree picks that the app opens
  if (path == "/__paperboat/hub/open") {
    if (request->method != "POST" || !from_page(request))
      return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
    const std::string app = query(request->uri, "app"), rel = query(request->uri, "path");
    const bool named = !app.empty() && std::all_of(app.begin(), app.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
    });
    const auto at = hubs::inside(root, rel);
    if (!named || !at || !fs::is_regular_file(*at, ec))
      return refuse(400, say("simplicial.msg.request", {{"why", "an app and a file in the hub or folder"}}));
    std::string url;
    if (auto refused = page_of(app, url)) return refused;
    std::string open;  // the path, percent-encoded but for what a path keeps
    for (const unsigned char c : at->lexically_relative(fs::weakly_canonical(root, ec)).generic_string()) {
      if (std::isalnum(c) || std::strchr("-._~/", c)) open += static_cast<char>(c);
      else open += "%" + std::string(1, "0123456789ABCDEF"[c >> 4]) + "0123456789ABCDEF"[c & 15];
    }
    return respond(200, "application/json", json{{"url", url + "?open=" + open}}.dump());
  }
  if (path != "/__paperboat/hub/file") return refuse(404, say("simplicial.msg.not-found"));
  const auto file = hubs::inside(root, query(request->uri, "path"));
  // a screenshot Save writes (only a write: what it writes isn't a file Simplicial opens or remembers)
  const bool shot = request->method == "POST" && screenshot_file(query(request->uri, "path"), request->body);
  if (!file ||
      (!shot && file->extension() != ".psf" && file->extension() != ".pss"))  // a flow, or a subsystem file (#235)
    return refuse(400, say("simplicial.msg.not-a-flow-file"));
  if (shot && request->body.size() > kShotMax)
    return refuse(413, say("simplicial.msg.bad-request", {{"why", "a screenshot is at most 32 MiB"}}));
  if (shot && fs::is_symlink(fs::symlink_status(root / query(request->uri, "path"), ec)))
    return refuse(400, say("simplicial.msg.bad-request", {{"why", "a screenshot isn't written through a link"}}));
  const std::string hub = query(request->uri, "folder").empty() ? query(request->uri, "hub") : "";
  if (request->method == "GET") {
    std::ifstream in(*file, std::ios::binary);
    if (!in) return refuse(404, say("simplicial.msg.not-found"));
    std::stringstream body;
    body << in.rdbuf();
    workspace::remember("file", *file, hub);
    return respond(200, "application/json", body.str());
  }
  if (request->method != "POST" || !from_page(request))
    return refuse(405, say("simplicial.msg.post-from-page", {{"what", " writes a file"}}));
  // only into the folder or hub this window has open (simplicial#435): `folder=` or `hub=` is that place, by any name
  // (a link to it too), never another one, one inside it or around it; the path stays in it (hubs::inside)
  if (const fs::path open = opened_root(); open.empty() || canonical_or_normal(root) != open)
    return refuse(403, say("simplicial.msg.not-this-folder"));
  if (examples::inside(*file))  // read-only (paperboat#75): the banner's Copy makes one to change
    return refuse(403, say("simplicial.msg.example-read-only", {{"name", file->filename().string()}}));
  // to a temp file, then renamed: a sync client never sees half a file
  fs::create_directories(file->parent_path(), ec);
  const fs::path tmp = file->string() + ".saving";
  fs::remove(tmp, ec);  // a link left at the temporary name goes, never written through
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out << request->body;
    if (!out) return refuse(500, say("simplicial.msg.cant-write", {{"name", file->filename().string()}}));
  }
  fs::rename(tmp, *file, ec);
  if (ec) {
    fs::remove(tmp, ec);
    return refuse(500, say("simplicial.msg.cant-write", {{"name", file->filename().string()}}));
  }
  if (!shot) workspace::remember("file", *file, hub);
  return respond(200, "application/json", "{}");
}

}  // namespace paperboat::core::web
