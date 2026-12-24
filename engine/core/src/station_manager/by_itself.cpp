// StationManager, which stations start with nobody asking.
//
// Opening a flow never builds or starts a station written in code that came with a folder; a person's own start does.
// Such a station starts by itself only when everything that decides what it builds and runs is as it was at the last
// start a person asked for on this computer. What that was is kept in <paperboat home>/simplicial-started.json, on the
// computer and outside every folder. A package that runs from its WebAssembly module has no access to the computer,
// and Paperboat's own examples are nobody's to change: those start as ever. A native build never does: what it runs
// lies in its build folder, among the station's files.
//
// What decides it: of a C++ station, the files its start reads and its module is built from; of a Python or Julia
// station, whose code can load anything in its folder, every file but the flows and results, which no start reads.

#include "common.hpp"

#include "paperboat/core/workspace.hpp"
#include "paperboat/toolkit/module_cache.hpp"  // sha256_hex

#include <set>

namespace paperboat::core {

using namespace station_manager_detail;

namespace {

// A station's sources are small, the packages of a virtual environment are not; more than this is not compared, and
// waits for the person.
struct Much {
  std::size_t files;
  std::uintmax_t bytes;
};
constexpr Much kSources{5000, 64U << 20U};
constexpr Much kPackages{50000, 1U << 30U};
// The folders remembered, the newest kept.
constexpr std::size_t kMostFolders = 500;

fs::path store() { return workspace::home() / "simplicial-started.json"; }

std::string key(const fs::path& dir) {
  std::error_code ec;
  const fs::path real = fs::weakly_canonical(dir, ec);
  return (ec ? fs::absolute(dir) : real).generic_string();
}

// A folder left out of the comparison: git's and Paperboat's own records, Python's caches (removed before a start), and
// a C++ station's build folders, which its module is made into.
bool left_out(const std::string& name, const std::string& rel, bool cpp) {
  return name == ".git" || name == ".paperboat" || name == "__pycache__" ||
         (cpp && (rel == "build" || rel == "build-wasm"));
}

// A flow, a subsystem or saved results: what the app itself writes into a folder as it is used. No build and no start
// reads them.
bool apps_own(const fs::path& file) {
  const std::string ext = file.extension().string();
  return ext == ".psf" || ext == ".pss" || ext == ".pbr";
}

// Whether `path` is in a hub, whose editors can change what is there.
bool in_a_hub(const fs::path& path) {
  std::error_code ec;
  for (fs::path d = path.parent_path(); d != d.parent_path(); d = d.parent_path())
    if (fs::is_regular_file(d / ".paperboat" / "hub.toml", ec)) return true;
  return false;
}

// What a folder holds that decides what its station builds and runs: each file's SHA-256 by its path in it, a link by
// where it leads. An entry that can't be told (what it links to is not among the files compared, a file that can't be
// read, too much) makes the whole of it untold.
class Inputs {
 public:
  Inputs(fs::path root, bool cpp, std::string descriptor)
      : root_(std::move(root)), cpp_(cpp), descriptor_(std::move(descriptor)) {}

  bool compared(const fs::path& rel) const {
    if (rel.is_absolute() || rel.empty() || *rel.begin() == "..") return false;
    fs::path so_far;
    for (const auto& part : rel) {
      so_far /= part;
      if (left_out(part.string(), so_far.generic_string(), cpp_)) return false;
    }
    if (!cpp_) return !apps_own(rel);
    // what a C++ station's start reads, and what its module is built from (package_station.py, module_sources)
    const std::string name = rel.generic_string();
    return name == "station.toml" || name == "toolkit_requirements.toml" || name == "CMakeLists.txt" ||
           name == "main.cpp" || name == descriptor_ || *rel.begin() == "domain";
  }

  // The link that led out of the folder and so left it untold, when one did (read's).
  const std::string& out() const { return out_; }

  std::optional<json> read() {
    std::error_code ec;
    if (!cpp_) {
      if (!walk(root_)) return std::nullopt;
      return files_;
    }
    for (const std::string& name : {std::string("station.toml"), std::string("toolkit_requirements.toml"),
                                    std::string("CMakeLists.txt"), std::string("main.cpp"), descriptor_}) {
      const fs::path at = root_ / name;
      if (name.empty() || !fs::exists(fs::symlink_status(at, ec)) || files_.contains(name)) continue;
      if (!add(at, name, fs::is_symlink(fs::symlink_status(at, ec)))) return std::nullopt;
    }
    const fs::path domain = root_ / "domain";
    const fs::file_status status = fs::symlink_status(domain, ec);
    if (fs::is_symlink(status)) {
      if (!add(domain, "domain", true)) return std::nullopt;
    } else if (fs::is_directory(status) && !walk(domain)) {
      return std::nullopt;
    }
    return files_;
  }

 private:
  bool walk(const fs::path& from) {
    std::error_code ec;
    fs::recursive_directory_iterator it(from, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
      const fs::path at = it->path();
      const std::string rel = at.lexically_relative(root_).generic_string();
      const bool link = it->is_symlink(ec);
      if (!link && it->is_directory(ec)) {
        if (left_out(at.filename().string(), rel, cpp_)) it.disable_recursion_pending();
        else if (fs::is_regular_file(at / "pyvenv.cfg", ec)) environments_.push_back(rel + "/");
        continue;
      }
      if (compared(fs::path(rel)) && !add(at, rel, link)) return false;
    }
    return !ec;
  }

  // The virtual environment `rel` is in: its path with a "/", or "".
  std::string environment(const std::string& rel) const {
    for (const auto& env : environments_)
      if (rel.starts_with(env)) return env;
    return {};
  }

  bool add(const fs::path& at, const std::string& rel, bool link) {
    std::error_code ec;
    const std::string env = environment(rel);
    Much& had = env.empty() ? sources_ : packages_;
    const Much& most = env.empty() ? kSources : kPackages;
    if (++had.files > most.files) return false;
    if (link) {
      const fs::path to = fs::weakly_canonical(at, ec);
      if (ec) return false;
      const fs::path inside = to.lexically_relative(root_);
      if (compared(inside)) {
        files_[rel] = "-> " + inside.generic_string();  // what it leads to is compared where it is
        return true;
      }
      // A virtual environment's interpreter leads to the computer's own Python, which is nobody's in a hub to change.
      const bool interpreter = !env.empty() &&
                               (rel.starts_with(env + "bin/python") || rel.starts_with(env + "Scripts/python")) &&
                               (inside.empty() || *inside.begin() == "..") && !in_a_hub(to);
      if (!interpreter) {
        if (inside.empty() || *inside.begin() == "..") out_ = rel;
        return false;
      }
      files_[rel] = "-> " + to.generic_string();
      return true;
    }
    if (!fs::is_regular_file(at, ec)) return false;
    had.bytes += fs::file_size(at, ec);
    if (ec || had.bytes > most.bytes) return false;
    std::ifstream in(at, std::ios::binary);
    if (!in) return false;
    const std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    files_[rel] = toolkit::sha256_hex(data);
    return true;
  }

  fs::path root_;
  bool cpp_;
  std::string descriptor_;
  std::string out_;
  std::vector<std::string> environments_;
  Much sources_{}, packages_{};
  json files_ = json::object();
};

// What `dir` holds that decides what its station builds and runs, or nothing when that can't be told; `out`, the link
// that leads out of it when that is why.
std::optional<json> inputs(const fs::path& dir, std::string* out = nullptr) {
  std::error_code ec;
  const fs::path root = fs::weakly_canonical(dir, ec);
  if (ec) return std::nullopt;
  const bool cpp = StationManager::detect_station_kind(dir) == StationKind::Cpp;
  const StationManifest manifest = StationManager::load_manifest(dir);
  const fs::path descriptor = manifest.descriptor.empty() ? "descriptor.toml" : manifest.descriptor;  // as the start
  Inputs in(root, cpp, descriptor.lexically_normal().generic_string());
  // what the manifest names has to be among what is compared
  for (const std::string& named : {cpp ? std::string() : manifest.run, manifest.descriptor})
    if (!named.empty() && !in.compared(fs::path(named).lexically_normal())) return std::nullopt;
  auto files = in.read();
  if (out) *out = in.out();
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

std::string StationManager::link_leading_out(const fs::path& dir) {
  std::string out;
  if (!examples::shipped(dir)) inputs(dir, &out);
  return out;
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
