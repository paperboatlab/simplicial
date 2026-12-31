// A run's results (results.hpp, simplicial#465): its samples, messages and what made it, written as they come into a
// results file (paperboat::pbr) in the folder form among Simplicial's kept runs, and zipped where --results asks.
#include "paperboat/core/examples.hpp"
#include "paperboat/core/hubs.hpp"
#include "paperboat/core/results.hpp"
#include "paperboat/core/write_failure.hpp"
#include "paperboat/core/run.hpp"
#include "web/page_server.hpp"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#else
#include <fcntl.h>
#include <sys/file.h>  // flock
#include <sys/utsname.h>
#include <unistd.h>
#endif

#include <paperboat/pbr/results.hpp>
#include <paperboat/pbr/service_writer.hpp>
#include <paperboat/toolkit/installer.hpp>
#include <paperboat/toolkit/platform.hpp>
#include <paperboat/toolkit/self.hpp>
#include <paperboat/toolkit/variables.hpp>

#ifndef PAPERBOAT_VERSION  // set by engine/core/CMakeLists.txt from the project version
#define PAPERBOAT_VERSION "0.0.0-dev"
#endif

namespace paperboat::core {

namespace fs = std::filesystem;
namespace pbr = paperboat::pbr;

namespace {

constexpr std::size_t kLogHead = 10000, kLogTail = 1000;  // log.csv keeps these (container.md 4.5)
constexpr auto kFlushEvery = std::chrono::milliseconds(100);  // a table is flushed to disk at most this often

std::string env(const char* name) {
  const char* value = std::getenv(name);
  return value ? value : "";
}

std::string read_file(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

// A wall-clock time as RFC 3339 with Z, to the second or the millisecond
std::string wall_text(std::chrono::system_clock::time_point at, bool millis) {
  const std::time_t seconds = std::chrono::system_clock::to_time_t(at);
  std::tm utc{};
#if defined(_WIN32)
  gmtime_s(&utc, &seconds);
#else
  gmtime_r(&seconds, &utc);
#endif
  char text[40];
  std::strftime(text, sizeof text, "%Y-%m-%dT%H:%M:%S", &utc);
  std::string out = text;
  if (millis) {
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(at.time_since_epoch()).count() % 1000;
    char frac[8];
    std::snprintf(frac, sizeof frac, ".%03d", static_cast<int>(ms));
    out += frac;
  }
  return out + "Z";
}

// A spool's name: when it started (to the millisecond), the process and the run, so names sort as the runs started
std::string spool_name(const std::string& run) {
  const auto now = std::chrono::system_clock::now();
  const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
  std::tm utc{};
#if defined(_WIN32)
  gmtime_s(&utc, &seconds);
  const int pid = _getpid();
#else
  gmtime_r(&seconds, &utc);
  const int pid = static_cast<int>(getpid());
#endif
  char text[40];
  std::strftime(text, sizeof text, "%Y%m%d-%H%M%S", &utc);
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
  static std::atomic<unsigned> made{0};  // this process's runs: two in one millisecond still differ
  char rest[48];
  std::snprintf(rest, sizeof rest, "-%03d-%d-%06u-", static_cast<int>(ms), pid, made++ % 1000000u);
  std::string safe;
  for (const char c : run) safe += std::isalnum(static_cast<unsigned char>(c)) || c == '-' ? c : '-';
  return std::string(text) + rest + (safe.empty() ? "run" : safe) + ".pbr";
}

// The spool's runs, oldest first, by their names: complete ones (<name>.pbr) and those being written or left by a
// crash (.<name>.pbr.writing)
std::vector<std::pair<std::string, fs::path>> spooled(const fs::path& dir) {
  std::vector<std::pair<std::string, fs::path>> out;
  std::error_code ec;
  for (const auto& entry : fs::directory_iterator(dir, ec)) {
    std::string name = entry.path().filename().string();
    if (name.starts_with(".") && name.ends_with(".pbr.writing")) name = name.substr(1, name.size() - 9);
    else if (name.starts_with(".") || !name.ends_with(".pbr")) continue;
    out.emplace_back(name, entry.path());
  }
  std::ranges::sort(out);
  return out;
}

// [environment]: this machine
pbr::Value environment() {
  pbr::Value e;
#if defined(_WIN32)
  e.set("os", "windows");
#elif defined(__APPLE__)
  e.set("os", "macos");
#else
  e.set("os", "linux");
#endif
  std::string version;
#if defined(__linux__)
  {
    std::ifstream in("/etc/os-release");
    for (std::string line; std::getline(in, line);)
      if (line.starts_with("PRETTY_NAME=")) {
        version = line.substr(12);
        if (version.size() >= 2 && version.front() == '"' && version.back() == '"')
          version = version.substr(1, version.size() - 2);
      }
  }
#endif
#if !defined(_WIN32)
  if (version.empty()) {
    utsname u{};
    if (uname(&u) == 0) version = std::string(u.sysname) + " " + u.release;
  }
#endif
  if (!version.empty()) e.set("os_version", version);
#if defined(__x86_64__) || defined(_M_X64)
  e.set("arch", "x86_64");
#elif defined(__aarch64__) || defined(_M_ARM64)
  e.set("arch", "arm64");
#elif defined(__wasm__)
  e.set("arch", "wasm32");
#endif
#if defined(__linux__)
  {
    std::ifstream in("/proc/cpuinfo");
    for (std::string line; std::getline(in, line);)
      if (line.starts_with("model name")) {
        if (const auto colon = line.find(':'); colon != std::string::npos) {
          std::string cpu = line.substr(colon + 1);
          cpu.erase(0, cpu.find_first_not_of(' '));
          if (!cpu.empty()) e.set("cpu", cpu);
        }
        break;
      }
  }
#endif
  if (const unsigned cores = std::thread::hardware_concurrency(); cores > 0)
    e.set("cores", static_cast<std::int64_t>(cores));
  return e;
}

// A JSON value as parameters.csv's cell: a number, a bool, text; anything else as its JSON
pbr::Datum datum(const json& v) {
  if (v.is_boolean()) return v.get<bool>();
  if (v.is_number_integer()) return v.get<std::int64_t>();
  if (v.is_number_unsigned()) return static_cast<std::int64_t>(v.get<std::uint64_t>());
  if (v.is_number()) return v.get<double>();
  if (v.is_string()) return v.get<std::string>();
  if (v.is_null()) return std::monostate{};
  return v.dump();
}

// A JSON value as a manifest's, when it is one ([results.solver])
std::optional<pbr::Value> toml_value(const json& v) {
  if (v.is_boolean()) return pbr::Value(v.get<bool>());
  if (v.is_number_integer()) return pbr::Value(v.get<std::int64_t>());
  if (v.is_number_unsigned()) return pbr::Value(static_cast<std::int64_t>(v.get<std::uint64_t>()));
  if (v.is_number()) return pbr::Value(v.get<double>());
  if (v.is_string()) return pbr::Value(v.get<std::string>());
  return std::nullopt;
}

// A param's (or prop's) value as the run had it: a {"var"} or {"expr"} reference is its variable's value or the
// formula's, not the reference. A reference that does not resolve (the run failed on it, and says so) stays as written.
// A text a variable named like a secret fills it with is not written, whatever it looks like (container.md 5.6).
json value_the_run_had(const std::optional<toolkit::Variables>& vars, const std::string& key, const json& given) {
  if (!vars || !toolkit::is_reference(given)) return given;
  try {
    toolkit::ParamDef def;  // only its id and type are read: a formula is a number, a variable fits any type
    def.id = key;
    if (given.contains("var") && given["var"].is_string()) {
      const std::string name = given["var"].get<std::string>();
      const json values = vars->values();
      const auto it = values.find(name);
      if (it == values.end()) return given;
      if (it->is_string() && !it->get_ref<const std::string&>().empty() && pbr::names_secret(name)) return "[removed]";
      return *it;
    }
    return vars->value_for(given, def, "");
  } catch (const std::exception&) {
    return given;
  }
}

std::string opt_text(const json& object, const char* key) {
  const auto it = object.find(key);
  return it != object.end() && it->is_string() ? it->get<std::string>() : std::string();
}

// Each text of a setting, but not what names a variable or holds a formula
void remove_texts(json& value) {
  if (value.is_string()) {
    if (!value.get_ref<const std::string&>().empty()) value = "[removed]";
  } else if (value.is_structured() && !toolkit::is_reference(value)) {
    for (auto& v : value) remove_texts(v);
  }
}

// `list` (a graph's nodes, a station's objects), the texts of `settings` removed where the item is named like a secret:
// parameters.csv has such a row by its path, and the run as given goes by each text's own name (container.md 5.6)
void remove_named(json& list, const char* settings) {
  for (auto& item : list)
    if (item.is_object() && item.contains(settings) && pbr::names_secret(opt_text(item, "id")))
      remove_texts(item[settings]);
}

// A path as a [[source]] names it: `file` from `base`, with / (a file on another drive: its name)
std::string source_path(const fs::path& file, const fs::path& base) {
  std::error_code ec;
  const fs::path from = fs::weakly_canonical(fs::absolute(file, ec), ec);
  const fs::path rel = base.empty() ? fs::path() : from.lexically_relative(fs::weakly_canonical(base, ec));
  if (rel.empty() || rel.is_absolute() || *rel.begin() == "..") return from.filename().generic_string();  // outside it
  return rel.generic_string();
}

bool canonical_sha256(std::string_view hash) {
  return hash.size() == 71 && hash.starts_with("sha256:") && std::all_of(hash.begin() + 7, hash.end(), [](char c) {
           return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
         });
}

// Where a source is copied: sources/ and its path without its . and .. names
std::string copy_path(const std::string& path) {
  std::string out = "sources";
  std::size_t at = 0;
  while (at <= path.size()) {
    const std::size_t end = std::min(path.find('/', at), path.size());
    const std::string name = path.substr(at, end - at);
    if (!name.empty() && name != "." && name != "..") out += "/" + name;
    at = end + 1;
  }
  return out;
}

// A station's text files, as a .pst carries them: not its build folders, hidden files, nor a binary one
bool skipped_name(const std::string& name) {
  return name.empty() || name.starts_with(".") || name.starts_with("build") || name == "node_modules" ||
         name == "__pycache__" || name == "PACKAGE.json";
}

bool binary(std::string_view data) { return data.find('\0') != std::string_view::npos; }

// A file's hash and size, kept by this process while the file is the same (its size and time): a station's own
// program is hashed once, not at every run
struct FileHash {
  std::string sha256;
  std::uintmax_t bytes = 0;
};
std::optional<FileHash> file_hash(const fs::path& path) {
  static std::mutex mutex;
  static std::map<fs::path, std::tuple<std::uintmax_t, fs::file_time_type, FileHash>> known;
  std::error_code ec;
  if (path.empty() || !fs::is_regular_file(path, ec)) return std::nullopt;
  const auto bytes = fs::file_size(path, ec);
  const auto time = fs::last_write_time(path, ec);
  std::lock_guard lock(mutex);
  if (const auto it = known.find(path);
      it != known.end() && std::get<0>(it->second) == bytes && std::get<1>(it->second) == time)
    return std::get<2>(it->second);
  FileHash h{.sha256 = pbr::sha256_hex(read_file(path)), .bytes = bytes};
  known[path] = {bytes, time, h};
  return h;
}

}  // namespace

fs::path share_home() { return env("PAPERBOAT_SHARE_HOME"); }

std::string results_spool() {
  std::string share = share_home().lexically_normal().filename().string();
  std::ranges::transform(share, share.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return share.empty() ? "simplicial" : "simplicial-" + share;
}

fs::path results_spool_dir() { return toolkit::paperboat_home() / "cache" / "pbr" / "spool" / results_spool(); }

std::optional<fs::path> kept_run(std::string_view name) {
  if (name.empty() || name.starts_with(".") || !name.ends_with(".pbr") ||
      name.find_first_of("/\\:") != std::string_view::npos)
    return std::nullopt;
  return results_spool_dir() / name;
}

namespace {

// The run's folder locked, among others (LOCK_SH) or alone (LOCK_EX): its descriptor, or -1 and errno, EWOULDBLOCK when
// others hold it. Windows has no such lock, nor have some network drives: a run there is cleared by its age alone.
int lock_run([[maybe_unused]] const fs::path& folder, [[maybe_unused]] int how) {
#if !defined(_WIN32)
  const int fd = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (fd < 0) return -1;
  while (::flock(fd, how | LOCK_NB) != 0) {
    if (errno == EINTR) continue;
    const int why = errno;
    ::close(fd);
    errno = why;
    return -1;
  }
  return fd;
#else
  return -1;
#endif
}

void unlock_run([[maybe_unused]] int fd) {
#if !defined(_WIN32)
  if (fd < 0) return;
  ::flock(fd, LOCK_UN);  // a child forked meanwhile may still hold the descriptor
  ::close(fd);
#endif
}

// Removes a run's folder, unless somebody holds it.
void clear_run(const fs::path& folder) {
#if !defined(_WIN32)
  const int fd = lock_run(folder, LOCK_EX);
  if (fd < 0 && errno == EWOULDBLOCK) return;
#else
  const int fd = -1;
#endif
  std::error_code ec;
  fs::remove_all(folder, ec);
  unlock_run(fd);
}

// Runs were kept in a folder of Simplicial's own before they were Paperboat's to keep: they go, but one that is shown.
void clear_former_runs() {
  const fs::path former = toolkit::paperboat_home() / "cache" / "simplicial" / "runs";
  for (const auto& [name, run] : spooled(former)) clear_run(run);
  std::error_code ec;
  fs::remove(former, ec);
}

// A run written by Paperboat's results service, which keeps the number of runs too. None when it isn't running (a run
// starts it for nobody), when it is of an earlier Paperboat, and when the runs it keeps are another home's.
std::unique_ptr<pbr::RunWriter> by_service(const std::string& name, const fs::path& folder,
                                           const pbr::Value& manifest) {
  const fs::path socket = platform::runtime_dir() / "pbr.sock";
  std::error_code ec;
  if (!fs::exists(socket, ec)) return nullptr;
  try {
    const pbr::Client service(socket);
    const json hello = json::parse(service.take({.route = "hello"}));
    if (!hello.contains("features") || std::ranges::find(hello["features"], json("runs")) == hello["features"].end())
      return nullptr;
    auto w = std::make_unique<pbr::ServiceWriter>(
        service, pbr::ServiceWriter::Place{.spool = results_spool(), .path = name, .keep = kKeptRuns}, manifest);
    if (fs::is_directory(folder, ec)) return w;
    w->abort();
  } catch (const std::exception&) {
    // this process writes it
  }
  return nullptr;
}

}  // namespace

#if defined(_WIN32)
RunHold::RunHold(const fs::path&) {}
#else
RunHold::RunHold(const fs::path& folder) : fd_(lock_run(folder, LOCK_SH)) {}
#endif
RunHold::~RunHold() { unlock_run(fd_); }

std::optional<fs::path> results_target_from_env() {
  const std::string target = env("PAPERBOAT_RESULTS");
  if (target.empty()) return std::nullopt;
  return fs::absolute(fs::path(target)).lexically_normal();
}

// ---- the run's results ----

struct RunResults::State {
  ResultsStart start;
  std::optional<FileHash> module;  // the station's module, by its hash
  std::unique_ptr<pbr::RunWriter> w;
  fs::path folder, done_folder;
  RunHold hold;  // while it goes, and as long as its owner shows it
  std::string error;
  bool finished = false;
  std::atomic<bool> live{false}, keyed{false};
  std::mutex mutex;  // records and add come from the run's thread; live_input from the socket's

  std::chrono::system_clock::time_point started = std::chrono::system_clock::now();
  std::optional<double> last_t;  // the latest sample's t: the run's time as far as the results know
  bool from_records = false;  // samples came through records(): `signal` messages are only their copies

  // A series: a monitor input (node, or node.port), its table and its columns there
  struct Series {
    std::string id = {};
    enum class Kind { number, vector, text } kind = Kind::number;
    std::size_t width = 1;
    std::size_t table = 0, column = 0;  // its first column in its table (after t)
  };
  // A table: series sampled together, its row being filled
  struct Table {
    std::string id;
    pbr::RunWriter::TableRows* rows = nullptr;
    std::vector<pbr::Datum> row;  // t, then every column
    std::vector<bool> filled;  // by series, in the order they joined
    bool open = false;
    double t = 0;
    std::vector<std::uint32_t> series;
  };
  std::map<std::uint32_t, Series> series;
  std::vector<Table> tables;
  // A To series block (run.recorded): its samples are the signal `name`, and `file`, when set, holds that signal alone
  struct Recorded {
    std::string name = {}, unit = {}, interpolation = {}, file = {};
    std::vector<std::int64_t> shape = {};  // empty: a number
    std::vector<std::string> labels = {};
  };
  std::map<std::string, Recorded, std::less<>> recorded;  // by node
  std::vector<std::string> warnings;  // the files that were not written, and why
  bool files_said = false;
  // a table not yet written: the series sampled at its first time, until a sample of another time or one of them again
  struct Pending {
    double t = 0;
    std::vector<std::pair<std::uint32_t, Sample>> first = {};  // its first row's samples (their values copied)
    std::vector<std::string> ids = {};
    std::vector<std::vector<std::string>> units = {};  // a vector's components' units, as its port names them
  };
  std::optional<Pending> pending;
  // A sample's (node, port): its number here. Not Sample::series: a host may leave it 0 (a station's module, in
  // Paperboat's station host, does)
  std::map<std::string, std::uint32_t, std::less<>> numbers;
  std::string number_key;  // (node, port) as `numbers` keys it, reused
  std::chrono::steady_clock::time_point last_flush = std::chrono::steady_clock::now();

  std::vector<pbr::Event> events;
  std::vector<pbr::LogLine> log_head;
  std::deque<pbr::LogLine> log_tail;
  std::size_t log_lines = 0;

  void fail(const std::exception& err) {
    if (error.empty()) error = err.what();
    w.reset();  // the folder stays as far as it got, as a crash leaves it
  }

  // ---- what made the run ----

  static pbr::Value origin() {
    pbr::Value o;
    o.set("app", "simplicial");
    o.set("app_version", PAPERBOAT_VERSION);
    o.set("engine_version", PAPERBOAT_VERSION);
    // Paperboat's own, when the command that asked for the run said it (PAPERBOAT_VERSION is this engine's there)
    if (const std::string pb = env("PAPERBOAT_PLATFORM_VERSION"); !pb.empty()) o.set("paperboat_version", pb);
    return o;
  }

  pbr::Value manifest() {
    pbr::Value m;
    m.set("created", pbr::Value::datetime(wall_text(started, false)));
    m.set("origin", origin());
    m.set("environment", environment());
    pbr::Value results;
    if (!start.engine.empty()) results.set("model", start.engine);
    results.set("guaranteed", start.guaranteed);
    pbr::Value run;
    run.set("id", start.run);
    run.set("status", "running");
    run.set("started", pbr::Value::datetime(wall_text(started, false)));
    run.set("start", 0.0);
    results.set("run", run);
    if (pbr::Value solver = solver_section(); !solver.keys().empty()) results.set("solver", solver);
    m.set("results", results);
    m.set("component", components());
    return m;
  }

  // [results.solver]: the solver's name, then every setting, the solver's options among them, as the run names them
  pbr::Value solver_section() const {
    pbr::Value s;
    if (!start.settings.is_object()) return s;
    if (const auto it = start.settings.find("solver"); it != start.settings.end() && it->is_string())
      s.set("name", it->get<std::string>());
    std::map<std::string, json> flat;
    for (const auto& [key, value] : start.settings.items()) {
      if (key == "solver") continue;
      if (key == "solver_options" && value.is_object()) {
        for (const auto& [k, v] : value.items()) flat[k] = v;
      } else {
        flat[key] = value;
      }
    }
    for (const auto& [key, value] : flat)
      if (const auto v = toml_value(value)) s.set(key, *v);
    return s;
  }

  // [[component]]: the station's module, then each toolkit the station or the run uses, with its version and hash
  pbr::Value components() const {
    pbr::Value list = pbr::Value::array();
    std::error_code ec;
    if (module) {
      pbr::Value c;
      c.set("kind", "module");
      c.set("name", start.engine.empty() ? start.module.filename().string() : start.engine);
      c.set("version", PAPERBOAT_VERSION);
      c.set("sha256", "sha256:" + module->sha256);
      list.push_back(std::move(c));
    }
    for (const auto& t : start.toolkits) {
      if (!t.is_object()) continue;
      const bool builtin = t.value("builtin", false), installed = t.value("installed", false);
      const std::string name = opt_text(t, "name");
      if (name.empty()) continue;
      if (!builtin && !(installed && (t.value("required", false) || start.uses.contains(name)))) continue;
      pbr::Value c;
      c.set("kind", "toolkit");
      c.set("name", name);
      const std::string version = opt_text(t, "version");
      c.set("version", builtin && version.empty() ? std::string(PAPERBOAT_VERSION) : version);
      if (!builtin && !start.toolkit_root.empty()) {  // its plugin: what the run loaded of it
        const fs::path plugin = toolkit::toolkit_dir(start.toolkit_root, name) / "lib" / (name + ".plugin.wasm");
        if (fs::is_regular_file(plugin, ec)) c.set("sha256", "sha256:" + pbr::sha256_hex(read_file(plugin)));
      }
      list.push_back(std::move(c));
    }
    return list;
  }

  // What the sources' paths are relative to (paperboat's container.md 2.3): the hub or folder of the results file, else
  // of the flow
  fs::path source_base() const {
    if (!start.target.empty()) return hubs::hub_or_folder(start.target.parent_path());
    return start.flow.empty() ? fs::path() : hubs::hub_or_folder(fs::absolute(start.flow).parent_path());
  }

  // A data source's: a run from the page has no flow file among its sources, only the saved flow's folder
  fs::path data_base() const {
    const fs::path base = source_base();
    return base.empty() && !start.flow_dir.empty() ? hubs::hub_or_folder(start.flow_dir) : base;
  }

  // sources/: the flow file, the station's text files (its module by its hash only); the run as given in
  // extensions/simplicial/run.json
  void sources() {
    const fs::path base = source_base();
    std::error_code ec;
    if (!start.flow.empty() && fs::is_regular_file(start.flow, ec)) {
      const std::string path = source_path(start.flow, base);
      w->source(path, read_file(start.flow), copy_path(path), "flow");
    }
    if (!start.station_dir.empty() && fs::is_directory(start.station_dir, ec)) {
      const std::string rel = source_path(start.station_dir, base.empty() ? start.station_dir.parent_path() : base);
      pbr::Value entry;
      entry.set("path", rel);
      entry.set("role", "station");
      if (module) {
        entry.set("sha256", "sha256:" + module->sha256);
        entry.set("bytes", static_cast<std::int64_t>(module->bytes));
      }
      w->manifest().get_or_add("source", pbr::Value::array()).push_back(std::move(entry));
      std::vector<std::string> files;
      for (auto it = fs::recursive_directory_iterator(start.station_dir, ec); !ec && it != fs::end(it);
           it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (skipped_name(name)) {
          if (it->is_directory(ec)) it.disable_recursion_pending();
          continue;
        }
        if (it->is_symlink(ec) || !it->is_regular_file(ec)) continue;
        if (it->file_size(ec) > pbr::kCopyLimit) continue;
        files.push_back(it->path().lexically_relative(start.station_dir).generic_string());
        if (files.size() >= 4096) break;  // a folder that is no station's (a whole checkout): enough
      }
      std::ranges::sort(files);
      std::size_t taken = 0;  // a station's text files up to the copy limit; past it, none listed
      for (const auto& file : files) {
        const std::string data = read_file(start.station_dir / file);
        if (binary(data)) continue;  // a module, a picture: not a text source
        if ((taken += data.size()) > pbr::kCopyLimit) break;
        const std::string path = rel + "/" + file;
        try {
          w->source(path, data, copy_path(path), "station");
        } catch (const pbr::Error&) {
          // a name the container can't hold (container.md 1.2): left out
        }
      }
    }
    json run = {{"graph", start.graph}, {"variables", start.variables}, {"settings", start.settings}};
    if (!start.station.is_null()) run["station"] = start.station;
    if (run["graph"].is_object() && run["graph"].contains("nodes")) remove_named(run["graph"]["nodes"], "params");
    if (run.contains("station") && run["station"].is_object() && run["station"].contains("objects"))
      remove_named(run["station"]["objects"], "props");
    w->add("extensions/simplicial/run.json", run.dump(2) + "\n", "application/json", "extension");
  }

  // An updated host reports what it actually read. Keep its name and exact content metadata: looking at the file again
  // here could record bytes different from the ones the module consumed.
  void data_source(const RunDataSource& source) {
    if (!source.file.is_absolute()) throw std::invalid_argument("data source file must be an absolute path");
    if (source.bytes > static_cast<std::uint64_t>(INT64_MAX))
      throw std::invalid_argument("data source byte count is too large");
    if (!canonical_sha256(source.sha256))
      throw std::invalid_argument("data source hash must be sha256 followed by 64 lowercase hex digits");
    const std::string path = source_path(source.file, data_base());
    pbr::Value& list = w->manifest().get_or_add("source", pbr::Value::array());
    for (const auto& entry : list.items()) {
      const auto* bytes = entry.find("bytes");
      if (entry.string_or("path") == path && entry.string_or("role") == "data" &&
          entry.string_or("sha256") == source.sha256 && bytes && bytes->is_integer() &&
          bytes->as_int() == static_cast<std::int64_t>(source.bytes))
        return;
    }
    pbr::Value entry;
    entry.set("path", path);
    entry.set("role", "data");
    entry.set("bytes", static_cast<std::int64_t>(source.bytes));
    entry.set("sha256", source.sha256);
    list.push_back(std::move(entry));
  }

  // parameters.csv: the flow's variables, its blocks' params, the station's props and the run's settings, each with
  // the value it ran with
  void parameters() {
    std::vector<pbr::Parameter> rows;
    std::optional<toolkit::Variables> vars;  // to resolve the references in params and props
    try {
      vars.emplace(start.variables.is_array() ? start.variables : json::array());
    } catch (const std::exception&) {
      vars.reset();  // variables that do not hold: the run said so, and its params stay as written
    }
    // a formula variable has no value of its own in the flow file: the one the run computed for it
    const json computed = vars ? vars->values() : json::object();
    for (const auto& v : start.variables.is_array() ? start.variables : json::array()) {
      if (!v.is_object()) continue;
      const std::string name = opt_text(v, "name");
      json had = v.value("value", json());
      if (had.is_null())
        if (const auto it = computed.find(name); it != computed.end()) had = *it;
      pbr::Parameter p{.kind = "variable", .name = name, .value = datum(had)};
      if (const std::string unit = opt_text(v, "unit"); !unit.empty()) p.unit = unit;
      p.path = name;
      if (const std::string expr = opt_text(v, "expr"); !expr.empty()) p.description = "= " + expr;
      rows.push_back(std::move(p));
    }
    for (const auto& n : start.graph.value("nodes", json::array())) {
      if (!n.is_object()) continue;
      const std::string id = opt_text(n, "id");
      const auto params = n.find("params");
      if (params == n.end() || !params->is_object()) continue;
      for (const auto& [key, value] : params->items())
        rows.push_back({.kind = "parameter",
                        .name = key,
                        .value = datum(value_the_run_had(vars, key, value)),
                        .path = id + "." + key});
    }
    const json objects = start.station.is_object() ? start.station.value("objects", json::array()) : json::array();
    for (const auto& o : objects) {
      if (!o.is_object()) continue;
      const std::string id = opt_text(o, "id");
      const auto props = o.find("props");
      if (props == o.end() || !props->is_object()) continue;
      for (const auto& [key, value] : props->items())
        rows.push_back(
            {.kind = "prop", .name = key, .value = datum(value_the_run_had(vars, key, value)), .path = id + "." + key});
    }
    if (start.settings.is_object())
      for (const auto& [key, value] : start.settings.items()) {
        if (key == "solver_options" && value.is_object()) {
          for (const auto& [k, v] : value.items())
            rows.push_back({.kind = "setting", .name = k, .value = datum(v), .path = "settings.solver_options." + k});
        } else {
          rows.push_back({.kind = "setting", .name = key, .value = datum(value), .path = "settings." + key});
        }
      }
    w->parameters(rows);
  }

  // ---- the samples ----

  static std::string series_id(std::string_view node, std::string_view port) {
    return port.empty() ? std::string(node) : std::string(node) + "." + std::string(port);
  }

  void flush_rows(bool force) {
    const auto now = std::chrono::steady_clock::now();
    if (!force && now - last_flush < kFlushEvery) return;
    last_flush = now;
    for (auto& t : tables)
      if (t.rows) t.rows->flush();
  }

  void close_row(Table& t) {
    if (!t.open) return;
    t.rows->append(t.row);
    std::ranges::fill(t.row, pbr::Datum{});
    std::fill(t.filled.begin(), t.filled.end(), false);
    t.open = false;
    flush_rows(false);
  }

  // A sample's value into its columns of `row`, as its series' kind holds it; another kind is missing there
  static void put(std::vector<pbr::Datum>& row, const Series& s, const Sample& sample) {
    const std::size_t at = 1 + s.column;
    switch (s.kind) {
      case Series::Kind::number:
        if (const auto* x = std::get_if<double>(&sample.v)) row[at] = *x;
        break;
      case Series::Kind::text:
        if (const auto* x = std::get_if<std::string>(&sample.v)) row[at] = *x;
        else if (const auto* d = std::get_if<double>(&sample.v)) row[at] = pbr::format_double(*d);
        break;
      case Series::Kind::vector:
        if (const auto* x = std::get_if<std::vector<double>>(&sample.v))
          for (std::size_t i = 0; i < std::min(s.width, x->size()); ++i) row[at + i] = (*x)[i];
        break;
    }
  }

  // The pending table written: its signals in the manifest, its header and its first row
  void commit() {
    if (!pending) return;
    Pending p = std::move(*pending);
    pending.reset();
    std::vector<const Recorded*> as(p.first.size(), nullptr);
    for (std::size_t i = 0; i < p.ids.size(); ++i)
      if (const auto it = recorded.find(p.ids[i]); it != recorded.end()) {
        as[i] = &it->second;
        p.ids[i] = it->second.name;
      }
    std::vector<std::size_t> order(p.first.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::ranges::sort(order, [&](std::size_t a, std::size_t b) { return p.ids[a] < p.ids[b]; });
    Table table;
    table.id = tables.empty() ? "main" : "main" + std::to_string(tables.size() + 1);
    std::vector<std::string> columns = {"t"};
    pbr::Value& signals =
        w->manifest().get_or_add("results", pbr::Value::table()).get_or_add("signal", pbr::Value::array());
    for (const std::size_t i : order) {
      const auto& [number, first] = p.first[i];
      Series s{.id = p.ids[i], .table = tables.size(), .column = columns.size() - 1};
      pbr::Value signal;
      signal.set("id", s.id);
      signal.set("table", table.id);
      std::string unit;  // a vector's, when its components share one
      const auto component_units = [&](std::vector<std::string> units) {
        if (!units.empty() && !units.front().empty() &&
            std::ranges::all_of(units, [&](const auto& u) { return u == units.front(); }))
          unit = units.front();
      };
      if (const auto* v = std::get_if<std::vector<double>>(&first.v)) {
        s.kind = Series::Kind::vector;
        s.width = v->size();
        if (p.units[i].size() == s.width) component_units(p.units[i]);
      } else if (std::holds_alternative<std::string>(first.v)) {
        s.kind = Series::Kind::text;
      }
      const Recorded* rec = as[i];
      if (rec && !rec->unit.empty()) unit = rec->unit;
      if (!unit.empty()) signal.set("unit", unit);
      signal.set("path", s.id);
      if (s.kind == Series::Kind::text) signal.set("type", "text");
      const bool matrix =
          rec && rec->shape.size() == 2 && rec->shape[0] * rec->shape[1] == static_cast<std::int64_t>(s.width);
      if (matrix) {
        signal.set("shape", pbr::Value::array({pbr::Value(rec->shape[0]), pbr::Value(rec->shape[1])}));
      } else if (s.kind == Series::Kind::vector) {
        signal.set("shape", pbr::Value::array({pbr::Value(static_cast<std::int64_t>(s.width))}));
      }
      if (rec && rec->labels.size() == s.width && !rec->labels.empty()) {
        pbr::Value labels = pbr::Value::array();
        for (const auto& label : rec->labels) labels.push_back(label);
        signal.set("labels", std::move(labels));
      }
      if (rec && rec->interpolation == "hold") signal.set("interpolation", "hold");
      if (matrix) {
        for (auto& column : pbr::element_ids(signal)) columns.push_back(std::move(column));
      } else if (s.kind == Series::Kind::vector) {
        for (std::size_t e = 1; e <= s.width; ++e) columns.push_back(s.id + "[" + std::to_string(e) + "]");
      } else {
        columns.push_back(s.id);
      }
      signals.push_back(std::move(signal));
      table.series.push_back(number);
      series[number] = s;
    }
    table.rows = &w->open_table(table.id, columns);
    table.row.assign(columns.size(), pbr::Datum{});
    table.filled.assign(table.series.size(), false);
    tables.push_back(std::move(table));
    Table& t = tables.back();
    t.t = p.t;
    t.row[0] = p.t;
    for (const auto& [number, first] : p.first) put(t.row, series.at(number), first);
    t.open = true;
    close_row(t);
  }

  void sample(std::uint32_t number, const Sample& s, const json* units_json = nullptr) {
    if (!last_t || s.t > *last_t || std::isnan(*last_t)) last_t = s.t;
    if (pending &&
        (pending->t != s.t || std::ranges::any_of(pending->first, [&](const auto& f) { return f.first == number; })))
      commit();
    const auto known = series.find(number);
    if (known == series.end()) {
      if (!pending) pending = Pending{.t = s.t};
      Sample copy = s;  // its value kept; its views are the run's, read only while this sample's call lasts
      copy.node = {};
      copy.port = {};
      copy.components = nullptr;
      pending->first.emplace_back(number, std::move(copy));
      pending->ids.push_back(series_id(s.node, s.port));
      std::vector<std::string> units;  // copied: the port outlives this call, but not by the results' rules
      if (s.components)
        for (const auto& c : s.components->components) units.push_back(c.unit);
      else if (units_json)
        for (const auto& c : *units_json) units.push_back(c.is_object() ? opt_text(c, "unit") : "");
      pending->units.push_back(std::move(units));
      return;
    }
    const Series& ser = known->second;
    Table& t = tables[ser.table];
    const std::size_t slot = static_cast<std::size_t>(std::ranges::find(t.series, number) - t.series.begin());
    if (t.open && (t.t != s.t || t.filled[slot])) close_row(t);
    if (!t.open) {
      t.open = true;
      t.t = s.t;
      t.row[0] = s.t;
    }
    put(t.row, ser, s);
    t.filled[slot] = true;
  }

  std::uint32_t number(std::string_view node, std::string_view port) {
    number_key.assign(node);
    number_key += '\n';
    number_key += port;
    const auto it = numbers.find(number_key);
    if (it != numbers.end()) return it->second;
    return numbers.emplace(number_key, static_cast<std::uint32_t>(numbers.size())).first->second;
  }

  void samples(std::span<const Sample> list) {
    for (const auto& s : list) sample(number(s.node, s.port), s);
  }

  // A `signal` message as a sample, when the page gave the run no records sink
  void signal_message(const json& m) {
    if (!m.is_object() || !m.contains("t") || !m["t"].is_number()) return;
    const std::string node = opt_text(m, "node"), port = opt_text(m, "port");
    Sample s{.node = node, .port = port, .t = m["t"].get<double>()};
    const json& v = m.contains("v") ? m["v"] : json();
    if (v.is_string()) {
      s.v = v.get<std::string>();
    } else if (v.is_array()) {
      std::vector<double> x;
      for (const auto& e : v) x.push_back(e.is_number() ? e.get<double>() : std::nan(""));
      s.v = std::move(x);
    } else {
      s.v = v.is_number() ? v.get<double>() : std::nan("");  // a NaN is null in JSON
    }
    const json units = m.value("components", json::array());
    sample(number(node, port), s, &units);
  }

  // ---- To series ----

  void recording(const json& m) {
    const std::string node = opt_text(m, "node");
    Recorded r{.name = opt_text(m, "name"),
               .unit = opt_text(m, "unit"),
               .interpolation = opt_text(m, "interpolation"),
               .file = opt_text(m, "file")};
    if (node.empty() || r.name.empty()) return;
    if (const auto it = m.find("shape"); it != m.end() && it->is_array())
      for (const auto& d : *it)
        if (d.is_number_integer()) r.shape.push_back(d.get<std::int64_t>());
    if (const auto it = m.find("labels"); it != m.end() && it->is_array())
      for (const auto& label : *it)
        if (label.is_string()) r.labels.push_back(label.get<std::string>());
    recorded.insert_or_assign(node, std::move(r));
  }

  static std::string not_written(std::string_view node, std::string_view file, std::string_view why) {
    return std::string(node) + ": " + std::string(file) + " was not written: " + std::string(why);
  }

  // The results failed: no To series file either, each of them said
  void files_lost() {
    if (files_said) return;
    files_said = true;
    for (const auto& [node, r] : recorded)
      if (!r.file.empty()) warnings.push_back(not_written(node, r.file, "this run's results are not kept"));
  }

  // Where a To series' `file` goes: from the flow's folder, inside its hub. A shared station
  // (PAPERBOAT_STATION_TOKEN) writes only inside the folder it shares, and only where a guest may save.
  fs::path series_target(const std::string& file) const {
    const fs::path flows = !start.flow_dir.empty() ? start.flow_dir
                           : start.flow.empty()    ? fs::path()
                                                   : fs::absolute(start.flow).parent_path();
    const fs::path given = file;
    if (given.extension() != ".pbr") throw std::runtime_error("its name must end in .pbr");
    if (flows.empty()) throw std::runtime_error("the flow is not saved, so it has no folder");
    const fs::path target = (flows / given).lexically_normal();  // an absolute `file` replaces the folder
    const bool shared = std::getenv("PAPERBOAT_STATION_TOKEN") != nullptr;
    const fs::path root = shared ? web::shared_folder() : hubs::hub_or_folder(flows);
    const fs::path base = fs::canonical(root);
    const fs::path inside = fs::weakly_canonical(target).lexically_relative(base);
    if (inside.empty() || inside == "." || *inside.begin() == "..")
      throw std::runtime_error(shared ? "it is outside the shared folder" : "it is outside the hub");
    if (examples::inside(target)) throw std::runtime_error("the examples are read-only");
    if (shared && !web::guest_file_allowed(root, target)) throw std::runtime_error("a shared hub does not save there");
    if (!shared) return target;
    files::no_links_in(base);  // it is written beneath the shared folder, to the place that was checked
    return base / inside;
  }

  // `dir`'s zip form at `target`, made beside it and renamed onto it in one step
  static void zip_to(const fs::path& dir, const fs::path& target) {
    const files::Beneath at = files::Beneath::to_write(target),
                         zipping = at.beside("." + target.filename().string() + ".zipping");
    at.make_parents();
    if (read_only(target)) throw say("simplicial.msg.file-read-only", {{"name", target.string()}});
    zipping.remove();  // one a crash left, whatever its mode
    pbr::zip_folder(dir, zipping.at());
    zipping.mode_of(at);
    zipping.rename(at);
  }

  // A recorded signal as a results file of its own, from the finished results
  void series_file(const pbr::Results& done, const Recorded& r) const {
    const pbr::Value* entry = done.signal(r.name);
    if (!entry) throw std::runtime_error("it recorded no sample");
    const fs::path target = series_target(r.file);
    const pbr::Series kept = done.series(r.name);
    const std::vector<std::string> ids = pbr::element_ids(*entry);
    std::vector<pbr::Column> columns = {{.id = "t", .values = {}}};
    for (const auto& id : ids) columns.push_back({.id = id, .values = {}});
    for (std::size_t row = 0; row < kept.t.size(); ++row) {
      const auto& cells = kept.value[row];
      // a row of its table where only the table's other signals were sampled
      if (std::ranges::all_of(cells, [](const pbr::Datum& v) { return std::holds_alternative<std::monostate>(v); }))
        continue;
      columns.front().values.emplace_back(kept.t[row]);
      for (std::size_t i = 0; i < cells.size(); ++i) columns[i + 1].values.push_back(cells[i]);
    }
    pbr::Value signal = *entry;
    signal.set("table", "main");
    pbr::Value results;
    results.set("signal", pbr::Value::array({std::move(signal)}));
    pbr::Value m;
    m.set("created", pbr::Value::datetime(wall_text(started, false)));
    m.set("origin", origin());
    m.set("results", std::move(results));

    const fs::path made = start.spool / ("." + done_folder.filename().string() + ".series");
    fs::remove_all(made);
    pbr::ResultsWriter writer(made, std::move(m));
    writer.table("main", columns);
    writer.close(pbr::Form::folder);
    try {
      zip_to(made, target);
    } catch (...) {
      std::error_code ec;
      fs::remove_all(made, ec);
      throw;
    }
    fs::remove_all(made);
  }

  // Each To series' `file`, once the run's results are whole: one that can't be written is said, the results stay
  void series_files() {
    files_said = true;
    std::optional<pbr::Results> done;
    for (const auto& [node, r] : recorded) {
      if (r.file.empty()) continue;
      try {
        if (!done) done.emplace(pbr::Results::open(done_folder));
        series_file(*done, r);
      } catch (const std::exception& err) {
        warnings.push_back(not_written(node, r.file, err.what()));
      }
    }
  }

  // ---- the messages ----

  void log_line(pbr::LogLine line) {
    ++log_lines;
    if (log_head.size() < kLogHead) {
      log_head.push_back(std::move(line));
      return;
    }
    log_tail.push_back(std::move(line));
    if (log_tail.size() > kLogTail) log_tail.pop_front();
  }

  void message(const json& m) {
    const std::string type = opt_text(m, "type");
    if (type == "signal") {
      if (!from_records) signal_message(m);
    } else if (type == "signals") {
      if (!from_records)
        for (const auto& s : m.value("list", json::array())) signal_message(s);
    } else if (type == "run.seeds") {
      pbr::Value& list = w->manifest().get_or_add("seed", pbr::Value::array());
      for (const auto& s : m.value("seeds", json::array())) {
        if (!s.is_object() || !s.contains("seed")) continue;
        pbr::Value seed;
        seed.set("path", opt_text(s, "node") + ".seed");
        const json& v = s["seed"];
        if (v.is_number_unsigned() && v.get<std::uint64_t>() > static_cast<std::uint64_t>(INT64_MAX))
          seed.set("value", std::to_string(v.get<std::uint64_t>()));  // past TOML's integers: its digits
        else if (v.is_number_integer()) seed.set("value", v.get<std::int64_t>());
        list.push_back(std::move(seed));
      }
    } else if (type == "log") {
      std::string level = opt_text(m, "level");
      if (level == "warn") level = "warning";
      pbr::LogLine line{.wall = wall_text(std::chrono::system_clock::now(), true), .t = last_t, .level = level};
      if (const std::string node = opt_text(m, "node"); !node.empty()) line.source = node;
      line.text = opt_text(m, "text");
      log_line(std::move(line));
    } else if (type == "monitor.state") {
      const double t = m.contains("t") && m["t"].is_number() ? m["t"].get<double>() : last_t.value_or(0.0);
      pbr::Event e{.t = t,
                   .kind = "monitor",
                   .name = series_id(opt_text(m, "node"), opt_text(m, "port")),
                   .value = opt_text(m, "state")};
      if (m.contains("v") && m["v"].is_number()) e.note = "at " + pbr::format_double(m["v"].get<double>());
      events.push_back(std::move(e));
    } else if (type == "node.state") {
      const std::string state = opt_text(m, "state");
      if (state == "running" || state == "done" || state == "failed")  // a Step flow's path, a block at fault
        events.push_back({.t = last_t, .kind = "state", .name = opt_text(m, "node"), .value = state});
    } else if (type == "run.finished") {
      finish(m);
    }
  }

  void finish(const json& m) {
    if (keyed && m.value("keys", true)) live = true;  // a module that doesn't say: it may have
    const std::string status = opt_text(m, "status");
    events.push_back({.t = last_t, .kind = "stop", .name = start.run, .value = status});
    commit();
    for (auto& t : tables) close_row(t);
    w->events(events);
    std::vector<pbr::LogLine> lines = std::move(log_head);
    if (log_lines > lines.size() + log_tail.size())
      lines.push_back({.wall = wall_text(std::chrono::system_clock::now(), true),
                       .level = "info",
                       .source = "results",
                       .text = std::to_string(log_lines - lines.size() - log_tail.size()) + " lines left out"});
    lines.insert(lines.end(), log_tail.begin(), log_tail.end());
    w->log(lines);
    pbr::Value& results = w->manifest().get_or_add("results", pbr::Value::table());
    results.set("guaranteed", start.guaranteed && !live);
    pbr::Value& run = results.get_or_add("run", pbr::Value::table());
    run.set("status", status == "done" ? "finished" : status == "cancelled" ? "stopped" : "failed");
    run.set("finished", pbr::Value::datetime(wall_text(std::chrono::system_clock::now(), false)));
    run.set("stop", last_t && std::isfinite(*last_t) ? *last_t : 0.0);
    if (const std::string why = opt_text(m, "error"); !why.empty())
      w->manifest()
          .get_or_add("extensions", pbr::Value::table())
          .get_or_add("simplicial", pbr::Value::table())
          .set("error", why);
    w->close(pbr::Form::folder);
    w.reset();
    finished = true;
    series_files();
    if (!start.target.empty()) zip_to(done_folder, start.target);  // --results: the zip form there
  }
};

ToolkitTypes toolkit_types(const json& catalog) {
  ToolkitTypes types;
  for (const char* kind : {"blocks", "objects"})
    for (const auto& part : catalog.value(kind, json::array()))
      types[part.value("group", "")].insert(part.value("type", ""));
  return types;
}

std::set<std::string> toolkits_used(const ToolkitTypes& types, const json& graph, const json& station) {
  std::set<std::string> used;
  const auto use = [&](const json& of, const char* list) {
    if (!of.is_object()) return;
    for (const auto& part : of.value(list, json::array()))
      for (const auto& [toolkit, has] : types)
        if (part.is_object() && has.contains(opt_text(part, "type"))) used.insert(toolkit);
  };
  use(graph, "nodes");
  use(station, "objects");
  return used;
}

RunResults::RunResults(ResultsStart start) : state_(std::make_unique<State>()) {
  auto& s = *state_;
  s.start = std::move(start);
  s.module = file_hash(s.start.module);
  const bool kept = s.start.spool.empty();
  if (kept) {
    s.start.spool = results_spool_dir();
    clear_former_runs();
  }
  const std::string name = spool_name(s.start.run);
  s.done_folder = s.start.spool / name;
  s.folder = s.start.spool / ("." + name + ".writing");
  if (kept) s.w = by_service(name, s.folder, s.manifest());
  const bool alone = !s.w;
  if (alone) {
    std::error_code ec;
    fs::create_directories(s.start.spool, ec);
    if (ec) throw std::runtime_error("cannot make the results' folder " + s.start.spool.string() + ": " + ec.message());
    s.w = std::make_unique<pbr::ResultsWriter>(s.done_folder, s.manifest());
  }
  s.hold = RunHold(s.folder);
  try {
    s.parameters();  // first: what its rows name is followed into the sources and run.json
    s.sources();
  } catch (const std::exception& err) {
    s.fail(err);
  }
  if (!alone) return;
  // the last kKeptRuns, this one among them: older ones go, a crash's left folder too, but none that goes or is shown
  auto runs = spooled(s.start.spool);
  if (runs.size() > kKeptRuns)
    for (std::size_t i = 0; i + kKeptRuns < runs.size(); ++i)
      if (runs[i].second != s.folder) clear_run(runs[i].second);
}

RunResults::~RunResults() = default;

Records RunResults::records() {
  return [this](std::span<const Sample> samples) {
    auto& s = *state_;
    std::lock_guard lock(s.mutex);
    if (!s.w || samples.empty()) return;
    s.from_records = true;
    try {
      s.samples(samples);
    } catch (const std::exception& err) {
      s.fail(err);
    }
  };
}

void RunResults::add(const json& message) {
  auto& s = *state_;
  std::lock_guard lock(s.mutex);
  const std::string type = opt_text(message, "type");
  if (type == "run.recorded") s.recording(message);
  if (s.w) {
    try {
      s.message(message);
    } catch (const std::exception& err) {
      s.fail(err);
    }
  }
  if (type == "run.finished" && !s.error.empty()) s.files_lost();
}

std::vector<std::string> RunResults::warnings() const {
  auto& s = *state_;
  std::lock_guard lock(s.mutex);
  return s.warnings;
}

void RunResults::add_source(const RunDataSource& source) {
  auto& s = *state_;
  std::lock_guard lock(s.mutex);
  if (!s.w) return;
  try {
    s.data_source(source);
  } catch (const std::exception& err) {
    s.fail(err);
  }
}

void RunResults::live_input() { state_->live = true; }
void RunResults::key_held() { state_->keyed = true; }

bool RunResults::finished() const { return state_->finished; }

json RunResults::summary() const {
  auto& s = *state_;
  std::lock_guard lock(s.mutex);
  return {{"spool", results_spool()},
          {"run", s.done_folder.filename().string()},
          {"guaranteed", s.start.guaranteed && !s.live},
          {"tables", s.tables.size()},
          {"signals", s.series.size()}};
}

const fs::path& RunResults::folder() const { return state_->finished ? state_->done_folder : state_->folder; }

const std::string& RunResults::error() const { return state_->error; }

MessageResults::MessageResults(std::function<void(const json&)> emit, std::function<void(const std::string&)> warn)
    : emit_(std::move(emit)), warn_(std::move(warn)) {}

void MessageResults::next(ResultsStart start) {
  start.guaranteed = false;
  std::lock_guard lock(mutex_);
  next_ = std::move(start);
}

void MessageResults::written(const std::string& run, json settings) {
  std::lock_guard lock(mutex_);
  if (next_ && next_->run == run) next_->settings = std::move(settings);
}

void MessageResults::says(const json& message) {
  const std::string type = message.value("type", "");
  if (type == "run.started") {
    std::optional<ResultsStart> start;
    {
      std::lock_guard lock(mutex_);
      if (next_ && next_->run == message.value("run", "")) start = std::exchange(next_, std::nullopt);
    }
    going_.reset();
    try {
      if (start) going_ = std::make_shared<RunResults>(std::move(*start));
    } catch (const std::exception& err) {
      warn_(std::string("this run's results are not kept: ") + err.what());
    }
    last_ = going_;
  } else if ((type == "signal" || type == "run.finished") && going_) {
    going_->add(message);
    if (type == "run.finished") {
      json said = message;
      if (!going_->error().empty()) warn_("this run's results are not kept: " + going_->error());
      if (going_->finished()) said["results"] = going_->summary();
      going_.reset();
      return emit_(said);
    }
  }
  emit_(message);
}

}  // namespace paperboat::core
