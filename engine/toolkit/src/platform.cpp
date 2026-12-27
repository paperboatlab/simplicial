#include "paperboat/toolkit/platform.hpp"
#include "paperboat/toolkit/self.hpp"  // paperboat_home(): the Windows runtime dir

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <mutex>
#include <random>
#include <string_view>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <io.h>
#include <process.h>
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
extern char** environ;
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>  // _NSGetExecutablePath
#include <mach/mach.h>    // host_statistics64
#endif

namespace paperboat::platform {

namespace fs = std::filesystem;

int current_pid() {
#ifdef _WIN32
  return _getpid();
#else
  return getpid();
#endif
}

bool is_tty(int fd) {
#ifdef _WIN32
  return _isatty(fd) != 0;
#else
  return isatty(fd) != 0;
#endif
}

fs::path exe_path() {
#ifdef _WIN32
  std::wstring buf(MAX_PATH, L'\0');
  for (;;) {
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (n == 0) return {};
    if (n < buf.size()) {
      buf.resize(n);
      return fs::path(buf);
    }
    buf.resize(buf.size() * 2);
  }
#elif defined(__APPLE__)
  // no /proc on macOS: ask dyld, then resolve symlinks (an npm or Homebrew bin/ link) the way
  // /proc/self/exe does on Linux
  uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::string buf(size, '\0');
  if (_NSGetExecutablePath(buf.data(), &size) != 0) return {};
  buf.resize(std::char_traits<char>::length(buf.c_str()));
  std::error_code ec;
  const fs::path p = fs::canonical(buf, ec);
  return ec ? fs::path(buf) : p;
#else
  std::error_code ec;
  const fs::path p = fs::read_symlink("/proc/self/exe", ec);
  return ec ? fs::path{} : p;
#endif
}

fs::path home_dir() {
#ifdef _WIN32
  const char* v = std::getenv("USERPROFILE");
#else
  const char* v = std::getenv("HOME");
#endif
  return v && *v ? fs::path(v) : fs::path{};
}

std::uint64_t free_memory_mb() {
#ifdef _WIN32
  MEMORYSTATUSEX m{};
  m.dwLength = sizeof(m);
  return GlobalMemoryStatusEx(&m) ? m.ullAvailPhys >> 20 : 0;
#elif defined(__APPLE__)
  vm_statistics64_data_t vm{};
  mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
  if (host_statistics64(mach_host_self(), HOST_VM_INFO64, reinterpret_cast<host_info64_t>(&vm), &count) != KERN_SUCCESS)
    return 0;
  const std::uint64_t pages = std::uint64_t{vm.free_count} + vm.inactive_count;  // the inactive ones are given back
  return (pages * static_cast<std::uint64_t>(sysconf(_SC_PAGESIZE))) >> 20;
#else
  std::ifstream in("/proc/meminfo");
  for (std::string key; in >> key; in.ignore(std::numeric_limits<std::streamsize>::max(), '\n'))
    if (std::uint64_t kb = 0; key == "MemAvailable:") return in >> kb ? kb >> 10 : 0;
  return 0;
#endif
}

fs::path new_temp_dir(const std::string& prefix) {
  std::error_code ec;
  const fs::path tmp = fs::temp_directory_path(ec);
  if (ec) return {};
#ifdef _WIN32  // the temporary folder is the user's own
  std::random_device random;
  for (int i = 0; i < 16; ++i)
    if (const fs::path dir = tmp / (prefix + std::to_string(random())); fs::create_directory(dir, ec)) return dir;
  return {};
#else
  std::string pattern = (tmp / (prefix + "XXXXXX")).string();
  return ::mkdtemp(pattern.data()) ? fs::path(pattern) : fs::path{};
#endif
}

fs::path runtime_dir() {
  const char* own = std::getenv("PAPERBOAT_RUNTIME_DIR");
  if (own && *own) return own;
#ifdef _WIN32
  return toolkit::paperboat_home() / "run";
#else
  const char* xdg = std::getenv("XDG_RUNTIME_DIR");
  if (xdg && *xdg) return fs::path(xdg) / "paperboat";
  // No runtime dir of the session's (ssh, cron): one in the shared temp dir, only when it is ours. Another user's, or
  // a link, could have records planted in it (whose pids `stop` kills) or its logs read (#176); ours under home then.
  std::error_code ec;
  const fs::path tmp = fs::temp_directory_path(ec) / ("paperboat-" + std::to_string(getuid()));
  ::mkdir(tmp.c_str(), 0700);
  struct stat st{};
  if (::lstat(tmp.c_str(), &st) == 0 && S_ISDIR(st.st_mode) && st.st_uid == getuid()) {
    // an older one made under the umask (0755): ours, in a sticky dir nobody else can swap it in
    if ((st.st_mode & 077) != 0) ::chmod(tmp.c_str(), 0700);
    return tmp;
  }
  return toolkit::paperboat_home() / "run";
#endif
}

std::string cmake_command(const fs::path& build_dir) {
  const auto from_cache = [](const fs::path& dir, std::string& out) {
    std::ifstream in(dir / "CMakeCache.txt");
    if (!in) return false;
    static constexpr std::string_view key = "CMAKE_COMMAND:INTERNAL=";
    for (std::string line; std::getline(in, line);) {
      if (!line.starts_with(key)) continue;
      std::string path = line.substr(key.size());
      while (!path.empty() && (path.back() == '\r' || path.back() == ' ' || path.back() == '\t')) path.pop_back();
      std::error_code ec;
      if (!path.empty() && fs::is_regular_file(path, ec) && !kept_out(path)) out = std::move(path);
      return !out.empty();
    }
    return false;
  };
  std::string found;
  for (fs::path dir = build_dir; !dir.empty(); dir = dir.parent_path()) {
    if (from_cache(dir, found)) return found;
    if (dir == dir.parent_path()) break;
  }
  for (fs::path dir = exe_path().parent_path(); !dir.empty(); dir = dir.parent_path()) {
    if (from_cache(dir, found)) return found;
    if (dir == dir.parent_path()) break;
  }
  return "cmake";
}

namespace {

#ifdef _WIN32
constexpr char kListSep = ';';
#else
constexpr char kListSep = ':';
#endif

// A folder tools are kept out of: as it was named, and where its links lead.
struct KeptOut {
  fs::path named, real;
};
std::mutex kept_mutex;
std::vector<KeptOut> kept;

KeptOut both_names(const fs::path& p) {
  std::error_code ec;
  fs::path named = fs::absolute(p, ec).lexically_normal();
  if (named.filename().empty() && named.has_relative_path()) named = named.parent_path();  // a trailing separator
  fs::path real = fs::weakly_canonical(named, ec);
  return {named, ec ? named : real};
}

bool under(const fs::path& path, const fs::path& folder) {
  const fs::path rel = path.lexically_relative(folder);
  return !rel.empty() && *rel.begin() != "..";
}

fs::path hub_holding(const fs::path& folder) {
  std::error_code ec;
  for (fs::path d = folder; !d.empty(); d = d.parent_path()) {
    if (fs::is_regular_file(d / ".paperboat" / "hub.toml", ec)) return d;
    if (d == d.parent_path()) break;
  }
  return {};
}

void keep(const KeptOut& at) {
  if (at.real.empty() || at.real == at.real.root_path()) return;
  if (const fs::path home = home_dir(); !home.empty() && under(both_names(home).real, at.real)) return;
  const std::lock_guard lock(kept_mutex);
  if (std::ranges::none_of(kept, [&](const KeptOut& k) { return k.named == at.named && k.real == at.real; }))
    kept.push_back(at);
}

// Variables that are search paths: each folder of theirs is judged.
constexpr const char* kSearchPaths[] = {"PATH",       "LD_LIBRARY_PATH",       "DYLD_LIBRARY_PATH", "CMAKE_PREFIX_PATH",
                                        "PYTHONPATH", "PAPERBOAT_TOOLKIT_PATH"};
// Variables that name one program (a bare name is found on the PATH) and those that name a file or folder.
constexpr const char* kPrograms[] = {
    "PAPERBOAT_PYTHON", "PAPERBOAT_BIN", "PAPERBOAT_STATION", "PAPERBOATD", "CC", "CXX", "CMAKE_MAKE_PROGRAM"};
constexpr const char* kPlaces[] = {"PAPERBOAT_ROOT", "PAPERBOAT_CONSOLE", "CMAKE_TOOLCHAIN_FILE", "PYTHONUSERBASE",
                                   "LD_PRELOAD"};

}  // namespace

void keep_tools_out_of(const fs::path& folder) {
  if (folder.empty()) return;
  const KeptOut at = both_names(folder);
  keep(at);
  keep_tools_out_of_hub_at(folder);
}

void keep_tools_out_of_hub_at(const fs::path& folder) {
  if (folder.empty()) return;
  const KeptOut at = both_names(folder);
  for (const fs::path& name : {at.named, at.real})
    if (const fs::path hub = hub_holding(name); !hub.empty()) keep(both_names(hub));
}

bool kept_out(const fs::path& path) {
  if (path.empty()) return false;
  const std::lock_guard lock(kept_mutex);
  if (kept.empty()) return false;
  const KeptOut p = both_names(path);
  return std::ranges::any_of(kept, [&](const KeptOut& k) {
    return under(p.named, k.named) || under(p.named, k.real) || under(p.real, k.real);
  });
}

std::string tool_folders(std::string_view list) {
  std::string out;
  for (std::size_t at = 0; at <= list.size();) {
    const std::size_t end = std::min(list.find(kListSep, at), list.size());
    const std::string_view dir = list.substr(at, end - at);
    at = end + 1;
    if (dir.empty() || !fs::path(dir).is_absolute() || kept_out(dir)) continue;
    if (!out.empty()) out += kListSep;
    out += dir;
  }
  return out;
}

std::string tool_env(const char* name) {
  const char* v = std::getenv(name);
  if (!v || !*v) return {};
  std::string value = v;
  const bool program = std::ranges::any_of(kPrograms, [&](const char* k) { return std::string_view(k) == name; });
  // CC and CXX may carry arguments ("ccache g++"): the program is their first word
  const std::string_view n = name;
  const std::string first = n == "CC" || n == "CXX" ? value.substr(0, value.find(' ')) : value;
  if (program && !fs::path(first).has_parent_path()) return value;  // a bare name: found on the PATH's tool folders
  return kept_out(first) ? std::string{} : value;
}

fs::path find_tool(const std::string& name) {
  if (name.empty() || fs::path(name).has_parent_path()) return name;
  const char* path = std::getenv("PATH");
  const std::string dirs = tool_folders(path ? path : "");
  for (std::size_t at = 0; at < dirs.size();) {
    const std::size_t end = std::min(dirs.find(kListSep, at), dirs.size());
    const fs::path dir = dirs.substr(at, end - at);
    at = end + 1;
    std::error_code ec;
#ifdef _WIN32
    for (const char* ext : {"", ".exe", ".cmd", ".bat"}) {
      const fs::path found = dir / (name + ext);
      if (found.has_extension() && fs::is_regular_file(found, ec) && !kept_out(found)) return found;
    }
#else
    const fs::path found = dir / name;
    // a link in a good folder that leads into a kept one is that folder's program
    if (fs::is_regular_file(found, ec) && ::access(found.c_str(), X_OK) == 0 && !kept_out(found)) return found;
#endif
  }
  return {};
}

std::vector<std::pair<std::string, std::string>> tool_environment_changes() {
  std::vector<std::pair<std::string, std::string>> out;
  for (const char* name : kSearchPaths) {
    const char* v = std::getenv(name);
    if (!v) continue;
    std::string folders = tool_folders(v);
#ifndef _WIN32
    if (folders.empty() && std::string_view(name) == "PATH") folders = "/usr/bin:/bin";
#endif
    if (folders != v) out.emplace_back(name, folders);
  }
  for (const auto& names : {std::vector<const char*>(std::begin(kPrograms), std::end(kPrograms)),
                            std::vector<const char*>(std::begin(kPlaces), std::end(kPlaces))})
    for (const char* name : names) {
      const char* v = std::getenv(name);
      if (v && *v && tool_env(name).empty()) out.emplace_back(name, "");
    }
  return out;
}

#ifndef _WIN32
std::vector<std::string> tool_environment(const std::vector<std::pair<std::string, std::string>>& own) {
  std::vector<std::string> out, set;
  for (const auto& [k, v] : own) {
    set.push_back(k);
    out.push_back(k + "=" + v);
  }
  for (const auto& [k, v] : tool_environment_changes()) {
    if (std::ranges::find(set, k) != set.end()) continue;
    set.push_back(k);
    if (!v.empty()) out.push_back(k + "=" + v);
  }
  for (char** e = environ; e && *e; ++e) {
    const std::string entry = *e;
    const auto eq = entry.find('=');
    if (eq != std::string::npos && std::ranges::find(set, entry.substr(0, eq)) == set.end()) out.push_back(entry);
  }
  return out;
}
#endif

}  // namespace paperboat::platform
