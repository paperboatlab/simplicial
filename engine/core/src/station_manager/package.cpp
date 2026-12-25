// StationManager, packing a station into a .pbpkg and unpacking one, and removing the older versions unpacked.

#include "common.hpp"

#include "paperboat/toolkit/module_cache.hpp"  // sha256_hex

namespace paperboat::core {

using namespace station_manager_detail;

namespace {

// The packer's own words when it gave a reason, else `what` and all it wrote.
std::string packer_failure(const std::string& what, const ProcessResult& r) {
  const json said = json::parse(r.stdout_text, nullptr, false);
  if (said.is_object() && said.contains("error") && said["error"].is_string()) return said["error"].get<std::string>();
  return what + output_of(r);
}

// Whether `dir` is as the start that unpacked it left it (package_station.py, --own): its stamp says this very folder was
// made for a start, so a copy or a renamed one is not, and it holds every file put there, unchanged and writable, and
// nothing else but what running the station makes: Python's caches and the module's build folder.
bool as_unpacked(const fs::path& dir) {
  constexpr std::string_view kStamp = ".pst-stamp.json";
  std::error_code ec;
  if (!fs::is_regular_file(fs::symlink_status(dir / kStamp, ec))) return false;
  std::ifstream stamp(dir / kStamp, std::ios::binary);
  const json doc = json::parse(stamp, nullptr, /*allow_exceptions=*/false);
  const json own = doc.is_object() ? doc.value("own", json()) : json();
  if (!own.is_object() || own.value("folder", json()) != dir.filename().string()) return false;
  const json files = own.value("files", json());
  if (!files.is_object()) return false;
  std::size_t found = 0;
  for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
    const fs::file_status status = it->symlink_status(ec);
    const std::string rel = it->path().lexically_relative(dir).generic_string();
    // one made read-only is one a person keeps (an unpack over it is refused too)
    const bool writable = (status.permissions() & fs::perms::owner_write) != fs::perms::none;
    if (fs::is_directory(status)) {
      if (it->path().filename() == "__pycache__" || rel == "build-wasm") it.disable_recursion_pending();
      else if (!writable) return false;
      continue;
    }
    if (rel == kStamp) continue;
    if (!fs::is_regular_file(status) || !writable || !files.contains(rel)) return false;
    std::ifstream in(it->path(), std::ios::binary);
    if (!in) return false;
    const std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (files[rel] != toolkit::sha256_hex(data)) return false;
    ++found;
  }
  return !ec && found == files.size();
}

// Whether a station runs from `dir` or is starting from it, or any process works in it or names it: one that another
// program started, with records of its own or none.
bool in_use(const fs::path& dir) {
  std::error_code ec;
  const fs::path real = fs::weakly_canonical(dir, ec);
  const auto within = [&](const fs::path& path) {
    std::error_code each;
    if (path.empty()) return false;
    const fs::path rel = fs::weakly_canonical(path, each).lexically_relative(real);
    return !rel.empty() && *rel.begin() != "..";
  };
  return std::ranges::any_of(StationManager::list_running_stations(),
                             [&](const RunningStation& r) { return within(r.station_dir) || within(r.cwd); }) ||
         std::ranges::any_of(StationManager::list_starting_stations(),
                             [&](const StartingStation& s) { return s.state != "failed" && within(s.dir); }) ||
         ProcessRunner::any_uses(dir);
}

}  // namespace

PackResult StationManager::pack_station(const fs::path& path, const fs::path& out_path, bool /*fast*/,
                                        const PackProgress& progress, const PackMessage& message) {
  PackResult res;
  const fs::path dir = resolve_station_dir(path);
  if (!fs::is_directory(dir)) {
    res.errors.push_back("directory not found: " + path.string());
    return res;
  }
  platform::keep_tools_out_of(dir);

  // Run fast check first
  auto check_res = check_station(dir, /*fast=*/true);
  if (!check_res.ok) {
    res.errors.push_back("cannot pack: station verification failed");
    for (const auto& err : check_res.errors) res.errors.push_back("  " + err);
    return res;
  }

  StationManifest manifest = load_manifest(dir);
  res.name = manifest.name.empty() ? dir.filename().string() : manifest.name;
  res.version = manifest.version.empty() ? "0.1.0" : manifest.version;

  fs::path package_out = out_path.empty() ? out_path : fs::absolute(out_path);  // the packer runs in the repo root
  if (package_out.empty()) {
    package_out = fs::current_path() / (res.name + "-" + res.version + ".pst");
  }

  const fs::path repo_root = toolkit::find_repo_root(dir);
  auto py_env = prepare_python_env(repo_root, dir);
  fs::path script = repo_root / "scripts" / "package_station.py";

  std::vector<std::string> pack_args = {
      py_env.python_bin.string(), script.string(), "pack", "--dir", dir.string(), "--out", package_out.string()};
  // A C++ station that runs natively (native_reason, as its start decides) has no module to build: packed without one,
  // with its reason in PACKAGE.json
  if (manifest.language == "cpp") res.native = native_reason(dir, manifest);
  if (!res.native.empty()) pack_args.push_back("--native=" + res.native);
  auto pack_proc = run_packer(pack_args, repo_root, py_env.env, progress, message);

  if (!pack_proc.ok()) {
    res.errors.push_back(packer_failure("packing script failed: ", pack_proc));
    return res;
  }

  try {
    auto j = json::parse(pack_proc.stdout_text);
    if (!j.value("ok", false)) {
      res.errors.push_back(j.value("error", "unknown packing error"));
      return res;
    }
    res.ok = true;
    res.package_path = package_out;
    res.name = j.value("name", res.name);
    res.version = j.value("version", res.version);
    res.file_count = j.value("file_count", 0);
    res.total_bytes = j.value("total_bytes", static_cast<uint64_t>(0));
    res.sha256 = j.value("sha256", std::string{});
    res.deps = j.value("deps", std::string{});
  } catch (const std::exception& e) {
    res.errors.push_back("failed to parse pack output: " + std::string(e.what()));
    return res;
  }

  return res;
}

std::string StationManager::unpacked_digest(const fs::path& dir) {
  std::error_code ec;
  if (!fs::equivalent(dir / "..", user_stations_dir(), ec) || ec) return {};
  std::ifstream stamp(dir / ".pst-stamp.json", std::ios::binary);
  const json doc = json::parse(stamp, nullptr, /*allow_exceptions=*/false);
  const std::string sha = doc.is_object() ? doc.value("sha256", std::string{}) : std::string{};
  const bool whole = sha.size() == 64 && std::ranges::all_of(sha, [](unsigned char c) { return std::isxdigit(c); });
  return whole ? sha : std::string{};
}

UnpackResult StationManager::unpack_station(const fs::path& archive_in, const fs::path& dest_dir, bool verify,
                                            const PackProgress& progress, bool own) {
  UnpackResult res;
  const fs::path archive_path = fs::absolute(archive_in);  // the packer runs in the repo root
  if (!fs::is_regular_file(archive_path)) {
    res.errors.push_back("package archive not found: " + archive_path.string());
    return res;
  }

  const fs::path repo_root = toolkit::find_repo_root();
  auto py_env = prepare_python_env(repo_root);
  fs::path script = repo_root / "scripts" / "package_station.py";

  fs::path target_dir = dest_dir.empty() ? dest_dir : fs::absolute(dest_dir);
  if (target_dir.empty()) {
    std::string stem = archive_path.stem().string();
    target_dir = fs::current_path() / stem;
  }

  std::vector<std::string> args = {py_env.python_bin.string(), script.string(), "unpack",           "--pkg",
                                   archive_path.string(),      "--dir",         target_dir.string()};
  if (verify) args.push_back("--verify");
  if (own) args.push_back("--own");

  auto unpack_proc = run_packer(args, repo_root, py_env.env, progress);
  if (!unpack_proc.ok()) {
    res.errors.push_back(packer_failure("unpack failed: ", unpack_proc));
    return res;
  }

  try {
    auto j = json::parse(unpack_proc.stdout_text);
    if (!j.value("ok", false)) {
      res.errors.push_back(j.value("error", "unknown unpack error"));
      return res;
    }
    res.ok = true;
    res.destination_dir = target_dir;
    res.name = j.value("name", "");
    res.version = j.value("version", "");
    res.file_count = j.value("file_count", 0);
  } catch (const std::exception& e) {
    res.errors.push_back("failed to parse unpack output: " + std::string(e.what()));
    return res;
  }

  if (verify) {
    // a station that runs an FMU is refused naming this package, which the export takes (articula#186)
    if (auto why = fmu_refusal(target_dir, fs::absolute(archive_in)); !why.empty()) {
      res.errors.push_back(std::move(why));
      res.ok = false;
      return res;
    }
    auto check_res = check_station(target_dir, /*fast=*/true);
    if (!check_res.ok) {
      res.errors.push_back("post-unpack verification failed:");
      for (const auto& err : check_res.errors) res.errors.push_back("  " + err);
      res.ok = false;
      return res;
    }
  }

  return res;
}

std::vector<fs::path> StationManager::remove_older_versions(const fs::path& newest) {
  std::vector<fs::path> removed;
  const StationManifest now = load_manifest(newest);
  if (now.name.empty()) return removed;
  std::vector<fs::path> older;
  std::error_code ec;
  for (fs::directory_iterator it(user_stations_dir(), ec), end; !ec && it != end; it.increment(ec)) {
    if (it->is_symlink(ec) || !it->is_directory(ec) || it->path().filename().string().starts_with(".")) continue;
    const StationManifest was = load_manifest(it->path());
    if (was.name == now.name && hubs::newer(now.version, was.version)) older.push_back(it->path());
  }
  std::ranges::sort(older);
  for (const fs::path& dir : older) {
    // a start of its .pst has this lock while it unpacks and reads it (#655): the folder stays with it
    const RuntimeLock lock("unpack-" + dir.filename().string() + ".lock", std::chrono::seconds(0));
    if (!lock.held() || !as_unpacked(dir) || in_use(dir)) continue;
    const fs::path cache = examples::build_dir(dir).parent_path();  // its native build, named by the folder's path
    // renamed first: never half a station under its name; what a kill leaves, the next unpack of that name clears
    const fs::path gone =
        dir.parent_path() / ("." + dir.filename().string() + ".old-" + std::to_string(platform::current_pid()));
    fs::rename(dir, gone, ec);
    if (ec) continue;
    fs::remove(gone / "station.toml", ec);  // no station, however far the rest gets
    fs::remove_all(gone, ec);
    fs::remove_all(cache, ec);
    removed.push_back(dir);
  }
  return removed;
}

}  // namespace paperboat::core
