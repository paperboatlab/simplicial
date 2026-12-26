// Files' Delete and the Trash (simplicial#604), as in Julix, Articula and Malachite: the kit's file tree and its Trash
// ask here. The trash itself is Paperboat's library (paperboat/trash/trash.hpp), the same in every app: in a hub the hub's
// `.paperboat/trash/`, whichever app trashed the file, in a folder `.simplicial/trash/` in it. Under /__paperboat/hub/trash,
// with `hub=` or `folder=` the folder this window has open, never another one:
//   GET                                  {list, keep}: what is in it, newest first, and how long it keeps things (ms, null:
//                                        until it is emptied)
//   POST          {path, expect?}        to the trash: {id, path, kind, changed}
//   POST /restore {id, to?}              back, beside a newcomer that took its name: {path, kind, expect}
//   POST /delete  {id}, POST /empty {}   gone for good
#include <algorithm>
#include <chrono>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>

#include "live_flow.hpp"
#include "page_server.hpp"
#include "paperboat/core/examples.hpp"
#include "paperboat/core/hubs.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/server.hpp"

namespace paperboat::core::web {

namespace trash = paperboat::trash;

namespace {

// One step on the trash at a time: Empty trash can take a while, and a Restore meanwhile would bring half a folder back.
std::mutex one_step;

std::string text(const json& body, const char* key) {
  const auto at = body.find(key);
  return at != body.end() && at->is_string() ? at->get<std::string>() : std::string();
}

bool is_hub(const json& workspace) { return workspace.value("kind", "") == "hub"; }

// `workspace` (current_workspace, with workspace_lock held) is the folder or hub the request names.
bool is_open(const Ask& a, const json& workspace) {
  return workspace.is_object() && canonical_or_normal(workspace.value("root", "")) == canonical_or_normal(a.root);
}

// A link stands on the way to `rel`.
bool through_link(const fs::path& root, const std::string& rel) {
  std::error_code ec;
  fs::path at = root;
  for (const auto& part : fs::path(rel).parent_path())
    if (fs::is_symlink(fs::symlink_status(at /= part, ec))) return true;
  return false;
}

// A view of the hub's (Malachite's), which it trashes as its file: back in its folder, and nothing else in `.paperboat`.
bool is_view(const std::string& rel) {
  return rel.starts_with(".paperboat/views/") && fs::path(rel).lexically_normal().generic_string() == rel;
}

trash::Refused hosts(const std::string& rel) {
  return {rel + " is the host's: a package of this hub, a hub inside it, or a folder that holds one", "refused"};
}

// Refuses a Delete or a Restore at `rel` but where Files shows files: in the folder, never in a dot folder (`.paperboat`,
// `.malachite`) or node_modules, never through a link. A guest neither in a package of the hub's own or a hub inside it, nor
// in a folder that holds one.
void allow(const Ask& a, const fs::path& root, const std::string& rel) {
  if (!hubs::inside(root, rel)) throw trash::Refused(rel + " isn't in the files Simplicial shows here", "refused");
  if (through_link(root, rel)) throw trash::Refused(rel + " is reached through a link", "refused");
  if (examples::inside(root / rel))
    throw say("simplicial.msg.example-read-only", {{"name", fs::path(rel).filename().string()}});
  if (a.gateway.active && !guest_move_allowed(root, rel)) throw hosts(rel);
}

json put(const Ask& a, trash::Folder& bin, const json& body) {
  const std::string rel = text(body, "path");
  allow(a, bin.root(), rel);
  json out = bin.put(rel, body.value("expect", json()));
  went_to_trash(bin.root(), out["path"], out["id"]);
  return out;
}

json restore(const Ask& a, trash::Folder& bin, bool hub, const json& body) {
  const std::string id = text(body, "id"), to = text(body, "to");
  const json entries = bin.list();
  const auto entry = std::ranges::find_if(entries, [&](const json& e) { return e["id"] == id; });
  const std::string was = entry == entries.end() ? "" : (*entry)["path"].get<std::string>();
  const std::string where = to.empty() ? was : to;
  if (hub && is_view(was) && where == was) {
    if (through_link(bin.root(), was)) throw trash::Refused(was + " is reached through a link", "refused");
  } else if (entry != entries.end()) {
    allow(a, bin.root(), where);
    if (a.gateway.active && holds_hub(bin.held(id))) throw hosts(was);
  }
  json out = bin.restore(id, where);  // which says so when the entry has gone
  came_back(bin.root(), id, was, out["path"]);
  return out;
}

// How long the trash of `workspace` keeps things; none: until it is emptied.
std::optional<std::chrono::milliseconds> kept(const json& workspace, const trash::Folder& bin) {
  return is_hub(workspace) ? trash::kept_in_hub(bin.root()) : std::optional(trash::kept_in_folder);
}

ix::HttpResponsePtr answered(const json& body) { return respond(200, "application/json", body.dump()); }

}  // namespace

trash::Folder trash_of(const json& workspace, const std::string& actor) {
  const fs::path root = canonical_or_normal(workspace.value("root", ""));
  return {root, root / (is_hub(workspace) ? ".paperboat" : ".simplicial") / "trash", actor};
}

void clear_old_trash(const json& workspace) {
  if (!workspace.is_object() || examples::inside(workspace.value("root", ""))) return;
  const std::unique_lock step(one_step, std::try_to_lock);
  if (!step) return;  // it is being emptied: the next opening clears what is left
  try {
    trash::Folder bin = trash_of(workspace, "");
    if (const auto keep = kept(workspace, bin)) bin.clear(*keep);
  } catch (const std::exception& e) {
    std::cerr << "simplicial: trash: " << e.what() << std::endl;
  }
}

ix::HttpResponsePtr hub_trash(const Ask& a) {
  const std::string step = a.path.substr(std::string_view("/__paperboat/hub/trash").size());
  const bool list = a.request->method == "GET" && step.empty();
  if (!list && (a.request->method != "POST" || !from_page(a.request)))
    return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
  if (!list && !step.empty() && step != "/restore" && step != "/delete" && step != "/empty")
    return refuse(404, say("simplicial.msg.not-found"));
  const json body = list ? json::object() : json::parse(a.request->body, nullptr, /*allow_exceptions=*/false);
  if (!body.is_object()) return refuse(400, say("simplicial.msg.request", {{"why", "a JSON object"}}));
  const bool example = examples::inside(a.root);
  if (example && !list)
    return refuse(403, say("simplicial.msg.example-read-only", {{"name", a.root.filename().string()}}));
  const std::string actor = !a.gateway.active               ? "Simplicial"
                            : a.gateway.person_name.empty() ? "Guest"
                                                            : a.gateway.person_name;
  const auto not_open = [] { return refuse(403, say("simplicial.msg.not-this-folder")); };
  try {
    if (!list && (step.empty() || step == "/restore")) {
      // no flow is written, and no other folder opened, while a file goes or comes back
      const std::scoped_lock lock(one_step, file_writer, workspace_lock);
      if (!is_open(a, current_workspace)) return not_open();
      trash::Folder bin = trash_of(current_workspace, actor);
      return answered(step.empty() ? put(a, bin, body) : restore(a, bin, is_hub(current_workspace), body));
    }
    std::unique_lock at(workspace_lock);
    if (!is_open(a, current_workspace)) return not_open();
    trash::Folder bin = trash_of(current_workspace, actor);
    const auto keep = kept(current_workspace, bin);
    at.unlock();  // emptying can take a while, and the page's other requests don't wait for it
    if (list)
      return answered({{"list", example ? json::array() : bin.list()}, {"keep", keep ? json(keep->count()) : json()}});
    const std::lock_guard only(one_step);
    if (step == "/empty") bin.purge();
    else bin.purge(text(body, "id"));
    return answered(json::object());
  } catch (const trash::Refused& e) {
    const std::string why = e.what();
    return e.reason == "missing"      ? refuse(e.status(), say("simplicial.msg.file-gone", {{"error", why}}))
           : e.reason == "trash-gone" ? refuse(e.status(), say("simplicial.msg.not-in-trash", {{"error", why}}))
                                      : refuse(e.status(), say("simplicial.msg.file-refused", {{"error", why}}));
  } catch (const trash::Failed& e) {
    return refuse(500, say("simplicial.msg.trash-failed", {{"error", e.what()}}));
  } catch (const Said& e) {
    return refuse(403, e);
  }
}

}  // namespace paperboat::core::web
