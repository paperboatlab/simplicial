#include "mesh_files.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <functional>
#include <iterator>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include <paperboat/files/files.hpp>

#include "web/http.hpp"

namespace paperboat::core {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

std::string lower(std::string text) {
  std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return text;
}

std::string ending(const std::string& name) { return lower(fs::path(name).extension().string()); }

// The files the kit reads as a mesh, and of these the ones that name files beside them.
bool mesh(const std::string& name) {
  static constexpr std::array<std::string_view, 5> kinds = {".stl", ".obj", ".ply", ".glb", ".gltf"};
  return std::ranges::find(kinds, ending(name)) != kinds.end();
}
bool names_others(const std::string& name) {
  const std::string kind = ending(name);
  return kind == ".obj" || kind == ".gltf" || kind == ".glb";
}
bool picture(const std::string& name) {
  static constexpr std::array<std::string_view, 7> kinds = {".png", ".jpg", ".jpeg", ".webp", ".gif", ".bmp", ".avif"};
  return std::ranges::find(kinds, ending(name)) != kinds.end();
}

std::string in_order(const std::string& name) { return fs::path(name).lexically_normal().generic_string(); }

std::string_view trimmed(std::string_view text) {
  const auto space = [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; };
  while (!text.empty() && space(text.front())) text.remove_prefix(1);
  while (!text.empty() && space(text.back())) text.remove_suffix(1);
  return text;
}

// `written`, as the file `of` names it, from the station's folder, as the kit asks for it (besideName of its
// stage/mesh/names.ts); none for an address, a path from the root or one that leads out.
std::optional<std::string> beside(const std::string& of, std::string_view written) {
  std::string name(trimmed(written));
  std::ranges::replace(name, '\\', '/');  // an OBJ made on Windows
  if (name.empty() || name.front() == '/' || name.find(':') != std::string::npos ||
      std::ranges::any_of(name, [](unsigned char c) { return c < 0x20 || c == 0x7f; }))
    return std::nullopt;
  std::string whole = in_order((fs::path(of).parent_path() / name).generic_string());
  if (whole.starts_with("..") || whole.ends_with('/') || whole == ".") return std::nullopt;
  return whole;
}

// What follows `word` in each line of `text` that begins with it (blanks before it aside).
std::vector<std::string_view> after_word(std::string_view text, std::string_view word, bool any_case = false) {
  std::vector<std::string_view> found;
  while (!text.empty()) {
    const auto end = text.find('\n');
    const std::string_view line = trimmed(text.substr(0, end));
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    if (line.size() <= word.size() || (line[word.size()] != ' ' && line[word.size()] != '\t')) continue;
    const std::string_view begins = line.substr(0, word.size());
    if (begins == word || (any_case && lower(std::string(begins)) == word))
      found.push_back(trimmed(line.substr(word.size())));
  }
  return found;
}

// A map's file, without the options before it, each with that many numbers.
std::string map_file(std::string_view map) {
  std::istringstream in{std::string(map)};
  std::vector<std::string> words;
  for (std::string word; in >> word;) words.push_back(word);
  for (const auto& [option, numbers] :
       {std::pair{"-bm", 1}, std::pair{"-mm", 2}, std::pair{"-s", 3}, std::pair{"-o", 3}}) {
    const auto at = std::ranges::find(words, option);
    if (at != words.end()) words.erase(at, at + std::min<std::ptrdiff_t>(1 + numbers, words.end() - at));
  }
  std::string file;
  for (const auto& word : words) file += (file.empty() ? "" : " ") + word;
  return file;
}

// The addresses in `list` ("buffers" or "images") of a glTF, or of a GLB, whose first piece is the glTF.
std::vector<std::string> gltf_names(std::string_view bytes, const char* list) {
  std::vector<std::string> found;
  if (bytes.starts_with("glTF")) {
    if (bytes.size() < 20) return found;
    std::uint32_t size = 0;
    for (std::size_t i = 0; i < 4; ++i) size |= std::uint32_t{static_cast<unsigned char>(bytes[12 + i])} << (8 * i);
    bytes = bytes.substr(20, size);
  }
  const json gltf = json::parse(bytes, nullptr, /*allow_exceptions=*/false);
  if (!gltf.is_object()) return found;
  if (const auto all = gltf.find(list); all != gltf.end() && all->is_array())
    for (const auto& one : *all)
      if (one.is_object() && one.contains("uri") && one["uri"].is_string())
        found.push_back(web::decode(one["uri"].get<std::string>()));  // it writes "my%20arm.bin"
  return found;
}

// The files the mesh file `name` is drawn with, `read` giving a file's bytes ("" for none): materials, pictures and data
// in the mesh's own folder or one in it. Whatever else it names is not a page's to read.
std::set<std::string> named_by(const std::string& name, const std::function<std::string(const std::string&)>& read) {
  const std::string folder = fs::path(name).parent_path().generic_string();
  std::set<std::string> found;
  const auto add = [&](const std::string& of, std::string_view written, bool right_kind(const std::string&)) {
    auto file = beside(of, written);
    if (!file || !right_kind(*file) || !(folder.empty() || file->starts_with(folder + "/"))) return std::string();
    found.insert(*file);
    return *file;
  };
  const std::string bytes = read(name);
  if (ending(name) != ".obj") {
    for (const auto& uri : gltf_names(bytes, "buffers"))
      add(name, uri, [](const std::string& file) { return ending(file) == ".bin"; });
    for (const auto& uri : gltf_names(bytes, "images")) add(name, uri, picture);
    return found;
  }
  for (const auto library : after_word(bytes, "mtllib")) {
    const std::string materials = add(name, library, [](const std::string& file) { return ending(file) == ".mtl"; });
    if (materials.empty()) continue;
    const std::string text = read(materials);
    for (const auto map : after_word(text, "map_kd", /*any_case=*/true)) add(materials, map_file(map), picture);
  }
  return found;
}

}  // namespace

void MeshFiles::saw(const json& message) {
  if (!message.is_object()) return;
  const std::string type = message.value("type", "");
  if (type != "scene" && type != "scene.patch") return;
  const auto entities = message.find("entities");
  if (entities == message.end() || !entities->is_array()) return;
  for (const auto& entity : *entities) {
    const auto src = entity.find("src");  // a patch has it only when it changed, and an image has one too
    if (src == entity.end() || !src->is_string()) continue;
    const auto& name = src->get_ref<const std::string&>();
    if (name.starts_with("data:")) continue;
    std::lock_guard lock(mutex_);
    meshes_.insert(in_order(name));
  }
}

bool MeshFiles::named(const std::string& name) {
  std::vector<std::string> meshes;  // those that may name it
  {
    std::lock_guard lock(mutex_);
    if ((mesh(name) && meshes_.contains(name)) || beside_.contains(name)) return true;
    std::ranges::copy_if(meshes_, std::back_inserter(meshes), names_others);
  }
  for (const auto& of : meshes) {
    const auto found = named_by(of, [&](const std::string& file) -> std::string {
      try {
        return files::Beneath::under(dir_, file).whole(kMost);
      } catch (const std::runtime_error&) {
        return "";
      }
    });
    std::lock_guard lock(mutex_);
    beside_.insert(found.begin(), found.end());
    if (found.contains(name)) return true;
  }
  return false;
}

MeshFiles::Piece MeshFiles::read(const std::string& asked, std::uint64_t at) {
  const std::string name = in_order(asked);
  if (!named(name)) {
    std::lock_guard lock(mutex_);
    throw std::runtime_error(meshes_.contains(name) ? asked + " is no mesh file: STL, OBJ, PLY, GLB or glTF"
                                                    : "no mesh of this station is in " + asked);
  }
  if (fs::path(name).is_absolute() || name.starts_with(".."))
    throw std::runtime_error(asked + " is outside the station's folder: a mesh's file has its place in it");
  try {
    std::ifstream in = files::Beneath::under(dir_, name).read();
    in.seekg(0, std::ios::end);
    const auto size = in.tellg();
    if (size < 0) throw std::runtime_error("no size");
    Piece piece{.size = static_cast<std::uint64_t>(size)};
    if (at < piece.size) {
      piece.bytes.resize(static_cast<std::size_t>(std::min<std::uint64_t>(kPiece, piece.size - at)));
      in.seekg(static_cast<std::streamoff>(at));
      in.read(piece.bytes.data(), static_cast<std::streamsize>(piece.bytes.size()));
      piece.bytes.resize(static_cast<std::size_t>(in.gcount()));
    }
    return piece;
  } catch (const files::Refused& refused) {
    throw std::runtime_error(asked + (refused.reason == "link"
                                          ? " is a link, or in a linked folder: the station's folder must hold the file"
                                          : " can't be read"));
  } catch (const std::exception&) {
    throw std::runtime_error(asked + " isn't in the station's folder");
  }
}

}  // namespace paperboat::core
