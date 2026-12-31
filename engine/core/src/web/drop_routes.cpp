// What a drop from outside brings to Files (paperboat-ui's drop.ts): a new file or folder, or nothing. POST only from the
// page, into the folder or hub its window has open:
//   /__paperboat/hub/add?hub=|folder=&path=&dir=1                   the folder
//   /__paperboat/hub/add?hub=|folder=&path=&id=&at=&size= + bytes   a file, a part at a time (the kit's sendInParts)
//   /__paperboat/hub/add?hub=|folder=&path=&id=&stop=1              takes the half away
// 412: something has the name already, and the page takes the next free one. The shared rules, link checks, part writes
// and stale-half sweep live in paperboat::files (drop.hpp).

#include "page_server.hpp"

#include <charconv>
#include <cstdint>
#include <optional>
#include <string>

#include <paperboat/files/drop.hpp>

#include "paperboat/core/examples.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/write_failure.hpp"

namespace paperboat::core::web {

namespace {

constexpr std::string_view kAppFolder = ".simplicial";

std::optional<std::uint64_t> number(const std::string& text) {
  std::uint64_t value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  return error == std::errc() && !text.empty() && end == text.data() + text.size() ? std::optional(value)
                                                                                   : std::nullopt;
}

ix::HttpResponsePtr done(const std::string& rel, const fs::path& file) {
  return respond(200, "application/json", json{{"path", rel}, {"expect", trash::stamp_of(file)}}.dump());
}

ix::HttpResponsePtr drop_reply(const std::string& rel, const std::string& name, const files::DropResult& r) {
  switch (r.status) {
    case files::DropStatus::ok: return done(rel, r.file);
    case files::DropStatus::partial: return respond(200, "application/json", "{}");
    case files::DropStatus::bad_name:
    case files::DropStatus::outside: return refuse(403, say("simplicial.msg.not-this-folder"));
    case files::DropStatus::bad_id: return refuse(400, say("simplicial.msg.bad-request", {{"why", "an upload's id"}}));
    case files::DropStatus::bad_range:
      return refuse(400, say("simplicial.msg.bad-request", {{"why", "more than the file's size"}}));
    case files::DropStatus::too_large: return refuse(413, say("simplicial.msg.drop-too-large"));
    case files::DropStatus::exists: return refuse(412, say("simplicial.msg.drop-exists", {{"name", rel}}));
    case files::DropStatus::broken: return refuse(409, say("simplicial.msg.drop-broken", {{"name", rel}}));
    case files::DropStatus::unwritten: return refuse(500, cant_write(name, r.error));
  }
  return refuse(500, cant_write(name, r.error));
}

}  // namespace

ix::HttpResponsePtr hub_add(const Ask& a) {
  const auto& request = a.request;
  const fs::path& root = a.root;
  const std::string rel = query(request->uri, "path");
  if (request->method != "POST" || !from_page(request))
    return refuse(405, say("simplicial.msg.post-from-page", {{"what", " adds a file"}}));
  // by its name: what a drop never brings, and what starts with a dot, never a guest's (guest_path_allowed)
  const bool dot = a.gateway.active && (rel.starts_with('.') || rel.find("/.") != std::string::npos);
  if (dot || !files::drop_name(rel, kAppFolder))
    return refuse(dot ? 403 : 400, say("simplicial.msg.drop-name", {{"name", rel}}));
  if (a.gateway.active && !guest_path_allowed(root, rel, true))
    return refuse(403, say("simplicial.msg.not-this-folder"));
  if (const fs::path open = opened_root(); open.empty() || canonical_or_normal(root) != open)
    return refuse(403, say("simplicial.msg.not-this-folder"));
  const fs::path target = root / rel;
  if (examples::inside(target.parent_path()))
    return refuse(403, say("simplicial.msg.example-read-only", {{"name", target.filename().string()}}));
  const std::string name = target.filename().string();
  if (query(request->uri, "dir") == "1") return drop_reply(rel, name, files::drop_folder(root, rel, kAppFolder));
  const std::string id = query(request->uri, "id");
  if (query(request->uri, "stop") == "1") {
    const files::DropResult r = files::drop_stop(root, rel, id, kAppFolder);
    return r.status == files::DropStatus::ok ? respond(200, "application/json", "{}") : drop_reply(rel, name, r);
  }
  if (!files::drop_upload_id(id)) return refuse(400, say("simplicial.msg.bad-request", {{"why", "an upload's id"}}));
  const auto begin = number(query(request->uri, "at")), size = number(query(request->uri, "size"));
  if (!begin || !size) return refuse(400, say("simplicial.msg.bad-request", {{"why", "at and size"}}));
  return drop_reply(rel, name, files::drop_part(root, rel, {id, *begin, *size, request->body}, kAppFolder));
}

}  // namespace paperboat::core::web
