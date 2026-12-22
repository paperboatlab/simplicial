// StationManager, which stations start with nobody asking.
//
// Opening a flow never builds or starts a station written in code that came with a folder; a person's own start does.
// Such a station starts by itself only when everything that decides what it builds and runs is as it was at the last
// start a person asked for on this computer. What that was is kept in <paperboat home>/simplicial-started.json, on the
// computer and outside every folder. A package that runs from its WebAssembly module has no access to the computer,
// and Paperboat's own examples are nobody's to change: those start as ever. A native build never does: what it runs
// lies in its build folder, among the station's files.

#include "common.hpp"

#include "paperboat/core/workspace.hpp"
#include "paperboat/toolkit/module_cache.hpp"  // sha256_hex

#include <set>

namespace paperboat::core {

using namespace station_manager_detail;

namespace {

// A station's sources are small; more than this is not compared, and waits for the person.
constexpr std::uintmax_t kMostBytes = 64U << 20U;
constexpr std::size_t kMostFiles = 5000;
// The folders remembered, the newest kept.
constexpr std::size_t kMostFolders = 500;

fs::path store() { return workspace::home() / "simplicial-started.json"; }

std::string key(const fs::path& dir) {
  std::error_code ec;
  const fs::path real = fs::weakly_canonical(dir, ec);
  return (ec ? fs::absolute(dir) : real).generic_string();
}

// A folder left out of the comparison: git's own records, Python's caches (removed before a start), and a C++
// station's build folders, which its module is made into.
bool left_out(const std::string& name, const std::string& rel, bool cpp) {
  return name == ".git" || name == "__pycache__" || (cpp && (rel == "build" || rel == "build-wasm"));
}

// What `dir` holds that decides what its station builds and runs: each file's SHA-256 by its path in it, a link by where
// it leads. Nothing when that can't be told: what it names or links to is not among the files compared, a file that
// can't be read, or too much.
std::optional<json> inputs(const fs::path& dir) {
  std::error_code ec;
  const fs::path root = fs::weakly_canonical(dir, ec);
  if (ec) return std::nullopt;
  const bool cpp = StationManager::detect_station_kind(dir) == StationKind::Cpp;
  const StationManifest manifest = StationManager::load_manifest(dir);
  const auto compared = [&](const fs::path& rel) {
    if (rel.is_absolute() || rel.empty() || *rel.begin() == "..") return false;
    fs::path so_far;
    for (const auto& part : rel) {
      so_far /= part;
      if (left_out(part.string(), so_far.generic_string(), cpp)) return false;
    }
    return true;
  };
  for (const std::string& named : {cpp ? std::string() : manifest.run, manifest.descriptor})
    if (!named.empty() && !compared(fs::path(named).lexically_normal())) return std::nullopt;
  json files = json::object();
  std::uintmax_t bytes = 0;
  fs::recursive_directory_iterator it(root, ec), end;
  for (; !ec && it != end; it.increment(ec)) {
    const fs::path at = it->path();
    const std::string rel = at.lexically_relative(root).generic_string();
    const std::string name = at.filename().string();
    const bool link = it->is_symlink(ec);
    if (!link && it->is_directory(ec)) {
      if (left_out(name, rel, cpp)) it.disable_recursion_pending();
      continue;
    }
    if (files.size() >= kMostFiles) return std::nullopt;
    if (link) {
      const fs::path to = fs::weakly_canonical(at, ec);
      const fs::path inside = to.lexically_relative(root);
      if (ec || !compared(inside)) return std::nullopt;
      files[rel] = "-> " + inside.generic_string();  // what it leads to is compared where it is
      continue;
    }
    if (!it->is_regular_file(ec)) return std::nullopt;
    bytes += it->file_size(ec);
    if (ec || bytes > kMostBytes) return std::nullopt;
    std::ifstream in(at, std::ios::binary);
    if (!in) return std::nullopt;
    const std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    files[rel] = toolkit::sha256_hex(data);
  }
  if (ec) return std::nullopt;
  return files;
}

// Unpacked from a package into the user's stations (unpack_station leaves its stamp).
bool unpacked_package(const fs::path& dir) {
  std::error_code ec;
  return fs::equivalent(dir.parent_path(), StationManager::user_stations_dir(), ec) && !ec &&
         fs::is_regular_file(dir / ".pst-stamp.json", ec);
}

json kept() {
  const json doc = workspace::read(store());
  if (!doc.is_object() || !doc.value("folders", json()).is_object()) return json::object();
  return doc["folders"];
}

}  // namespace

bool StationManager::starts_by_itself(const fs::path& dir) {
  if (examples::shipped(dir)) return true;
  if (detect_station_kind(dir) == StationKind::Cpp) {
    if (dir.filename() == "scratchpad" || !native_reason(dir, load_manifest(dir)).empty()) return false;
    if (unpacked_package(dir)) return true;
  }
  const json folders = kept();
  const std::string at = key(dir);
  if (!folders.contains(at) || !folders[at].is_object() || !folders[at].contains("files")) return false;
  const auto now = inputs(dir);
  return now && *now == folders[at]["files"];
}

std::vector<std::string> StationManager::changed_since_start(const fs::path& dir) {
  const json folders = kept();
  const std::string at = key(dir);
  if (!folders.contains(at) || !folders[at].is_object() || !folders[at].value("files", json()).is_object()) return {};
  const json& then = folders[at]["files"];
  const auto now = inputs(dir);
  if (!now) return {};
  std::set<std::string> changed;
  for (const auto& [name, hash] : then.items())
    if (!now->contains(name) || (*now)[name] != hash) changed.insert(name);
  for (const auto& [name, hash] : now->items())
    if (!then.contains(name)) changed.insert(name);
  return {changed.begin(), changed.end()};
}

void StationManager::remember_start(const fs::path& dir) {
  if (examples::shipped(dir)) return;
  json folders = kept();
  const std::string at = key(dir);
  if (const auto now = inputs(dir)) folders[at] = {{"files", *now}, {"at", std::time(nullptr)}};
  else folders.erase(at);  // it can't be told: it waits for the person each time
  while (folders.size() > kMostFolders) {
    auto oldest = folders.begin();
    for (auto it = folders.begin(); it != folders.end(); ++it)
      if (it->value("at", std::int64_t{0}) < oldest->value("at", std::int64_t{0})) oldest = it;
    folders.erase(oldest);
  }
  if (!workspace::write(store(), {{"version", 1}, {"folders", folders}}))
    std::cerr << "warning: can't write " << store().string() << ": the station waits for you the next time\n";
}

void StationManager::drop_python_caches(const fs::path& dir) {
  std::error_code ec;
  std::vector<fs::path> caches;
  for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
    if (!it->is_symlink(ec) && it->is_directory(ec) && it->path().filename() == "__pycache__") {
      caches.push_back(it->path());
      it.disable_recursion_pending();
    }
  for (const auto& cache : caches) fs::remove_all(cache, ec);
}

}  // namespace paperboat::core
