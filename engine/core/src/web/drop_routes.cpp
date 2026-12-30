// What a drop from outside brings to Files (paperboat-ui's drop.ts): a new file or folder, or nothing. POST only from the
// page, into the folder or hub its window has open:
//   /__paperboat/hub/add?hub=|folder=&path=&dir=1                   the folder
//   /__paperboat/hub/add?hub=|folder=&path=&id=&at=&size= + bytes   a file, a part at a time (the kit's sendInParts)
//   /__paperboat/hub/add?hub=|folder=&path=&id=&stop=1              takes the half away
// 412: something has the name already, and the page takes the next free one. This server holds a request whole in
// memory, so a file comes in parts, into a hidden file beside the one it becomes.

#include "page_server.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>

#include "paperboat/core/examples.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/write_failure.hpp"

namespace paperboat::core::web {

namespace {

constexpr std::uint64_t kDropMax = std::uint64_t{2} << 30;  // a video from a lab camera, not a disk image
// a half left by a window that closed midway goes with the next drop into its folder, an hour on
constexpr auto kHalfKept = std::chrono::hours(1);
constexpr std::string_view kHalf = ".pb-drop-", kPart = ".part";

// Whether a drop may take the name `rel`: no way up or aside, no control character, and nothing of Git's (its hooks and
// settings run on this computer) or of what Paperboat keeps, in any case.
bool drop_name(const std::string& rel) {
  if (rel.empty()) return false;
  for (std::size_t from = 0; from <= rel.size();) {
    const std::size_t to = std::min(rel.find('/', from), rel.size());
    std::string part = rel.substr(from, to - from);
    if (part.empty() || part == "." || part == "..") return false;
    for (char& c : part) {
      const auto byte = static_cast<unsigned char>(c);
      if (byte < 0x20 || byte == 0x7f || c == '\\') return false;
      c = static_cast<char>(std::tolower(byte));
    }
    if (part == ".git" || part == ".paperboat" || part == ".simplicial") return false;
    from = to + 1;
  }
  return true;
}

// Where `rel` is under the folder `root`, by its names and by where a link leads: nothing of Git's or of Paperboat's
// either way, nothing outside. Not hubs::inside: a dropped folder brings its dot files, which a tree leaves out.
std::optional<fs::path> drop_place(const fs::path& root, const std::string& rel) {
  if (!drop_name(rel)) return std::nullopt;
  std::error_code ec;
  const fs::path base = fs::weakly_canonical(root, ec);
  if (ec) return std::nullopt;
  const fs::path file = fs::weakly_canonical(base / rel, ec);
  if (ec || !drop_name(file.lexically_relative(base).generic_string())) return std::nullopt;
  return file;
}

std::optional<std::uint64_t> number(const std::string& text) {
  std::uint64_t value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  return error == std::errc() && !text.empty() && end == text.data() + text.size() ? std::optional(value)
                                                                                   : std::nullopt;
}

bool upload_id(const std::string& id) {
  return id.size() >= 8 && id.size() <= 64 &&
         std::ranges::all_of(id, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == '-'; });
}

void sweep(const files::Beneath& file, const fs::path& folder) {
  std::error_code ec;
  const auto old = fs::file_time_type::clock::now() - kHalfKept;
  for (const auto& entry : fs::directory_iterator(folder, ec)) {
    const std::string name = entry.path().filename().string();
    if (!name.starts_with(kHalf) || !name.ends_with(kPart)) continue;
    std::error_code gone;
    if (const auto at = entry.last_write_time(gone); !gone && at < old) file.beside(name).remove();
  }
}

ix::HttpResponsePtr done(const std::string& rel, const fs::path& file) {
  return respond(200, "application/json", json{{"path", rel}, {"expect", trash::stamp_of(file)}}.dump());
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
  if (dot || !drop_name(rel)) return refuse(dot ? 403 : 400, say("simplicial.msg.drop-name", {{"name", rel}}));
  if (a.gateway.active && !guest_path_allowed(root, rel, true))
    return refuse(403, say("simplicial.msg.not-this-folder"));
  if (const fs::path open = opened_root(); open.empty() || canonical_or_normal(root) != open)
    return refuse(403, say("simplicial.msg.not-this-folder"));
  const auto file = drop_place(root, rel);
  if (!file) return refuse(403, say("simplicial.msg.not-this-folder"));
  if (examples::inside(*file))
    return refuse(403, say("simplicial.msg.example-read-only", {{"name", file->filename().string()}}));
  const std::string name = file->filename().string();
  const auto exists = [&] { return refuse(412, say("simplicial.msg.drop-exists", {{"name", rel}})); };
  try {
    const files::Beneath at = beneath(root, *file);
    if (query(request->uri, "dir") == "1") {
      if (at.what() != files::Beneath::What::nothing || !at.make_folder()) return exists();
      return done(rel, *file);
    }
    const std::string id = query(request->uri, "id");
    if (!upload_id(id)) return refuse(400, say("simplicial.msg.bad-request", {{"why", "an upload's id"}}));
    const files::Beneath half = at.beside(std::string(kHalf) + id + std::string(kPart));
    if (query(request->uri, "stop") == "1") {
      half.remove();
      return respond(200, "application/json", "{}");
    }
    const auto begin = number(query(request->uri, "at")), size = number(query(request->uri, "size"));
    if (!begin || !size) return refuse(400, say("simplicial.msg.bad-request", {{"why", "at and size"}}));
    if (*size > kDropMax) return refuse(413, say("simplicial.msg.drop-too-large"));
    const std::string& bytes = request->body;
    if (*begin > *size || bytes.size() > *size - *begin)
      return refuse(400, say("simplicial.msg.bad-request", {{"why", "more than the file's size"}}));
    const auto broken = [&] {
      half.remove();
      return refuse(409, say("simplicial.msg.drop-broken", {{"name", rel}}));
    };
    if (at.what() != files::Beneath::What::nothing) {
      if (*begin) half.remove();
      return exists();
    }
    if (*begin == 0) {
      at.make_parents();
      sweep(at, file->parent_path());
    } else if (half.what() != files::Beneath::What::file || half.bytes() != *begin) {
      return broken();
    }
    errno = 0;
    std::ofstream out = half.write(*begin > 0);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) {
      const std::error_code why(errno, std::generic_category());
      half.remove();
      return refuse(500, cant_write(name, why));
    }
    if (*begin + bytes.size() < *size) return respond(200, "application/json", "{}");
    if (!half.rename_new(at)) {
      half.remove();
      return exists();
    }
    return done(rel, *file);
  } catch (const files::Refused&) {
    return refuse(403, say("simplicial.msg.not-this-folder"));
  } catch (const fs::filesystem_error& e) {
    return refuse(500, cant_write(name, e.code()));
  }
}

}  // namespace paperboat::core::web
