// StationManager, what runs: the stations running and starting, in paperboatd's list (paperboat/docs/control.md, "What
// runs"), each held by a process that lives as long as what it names; this server's session there; and `status --json`.
// Nothing is written to disk: an entry goes with its process, however that ends.

#include "common.hpp"

#include "paperboat/core/remote.hpp"
#include "paperboat/session/session.hpp"

#include <ixwebsocket/IXHttpClient.h>

#include <atomic>
#include <map>
#include <mutex>

#ifndef _WIN32
#include <sys/file.h>  // flock
#endif

namespace paperboat::core {

using namespace station_manager_detail;

fs::path StationManager::runtime_dir() { return platform::runtime_dir(); }

// The runtime dir, made if missing: the user's alone (0700), as paperboatd makes it.
fs::path station_manager_detail::made_runtime_dir() {
  std::error_code ec;
  const fs::path dir = StationManager::runtime_dir();
  if (fs::create_directories(dir, ec)) fs::permissions(dir, fs::perms::owner_all, ec);
  return dir;
}

namespace {

// What a `start` tells the station's process it launches, which holds the entry itself once it serves (serve.cpp).
constexpr const char* kStartedEnv = "PAPERBOAT_STATION_START";

std::atomic<int> served_page{0};  // the port of the page this process serves (serving_page); 0: it serves none

fs::path control_socket() { return StationManager::runtime_dir() / "control.sock"; }

int64_t now_ms() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
      .count();
}
constexpr int64_t kFailedKeptMs = 60'000;  // a failed start stays this long for a wait screen to read

std::atomic<bool> holding = false;  // held() has been made

// What this process holds: the stations it has said, by port, and its connection to paperboatd, made at the first thing
// it holds.
struct Held {
  session::Holder holder{{control_socket(), [] {
                            try {
                              start_paperboatd();
                            } catch (const std::exception&) {  // no Paperboat here: nothing lists what runs
                            }
                          }}};
  std::mutex mutex;
  std::map<int, json> stations;
  std::atomic<bool> unheard = false;
};
Held& held() {
  static Held out;
  holding = true;
  return out;
}

// What this process holds, to say something more: a paperboatd that has answered all that was said is waited for again.
Held& saying() {
  Held& h = held();
  if (h.unheard && h.holder.said(std::chrono::milliseconds(0))) h.unheard = false;
  return h;
}

// So that what this process reads next has what it said. With no paperboatd to hear it, not waited for a second time.
void heard() {
  Held& h = held();
  h.unheard = !h.holder.said(std::chrono::milliseconds(h.unheard ? 0 : 3000));
}

void hold(json entry) {
  Held& h = saying();
  {
    const std::lock_guard lock(h.mutex);
    h.stations[entry.value("port", 0)] = entry;
  }
  h.holder.station(std::move(entry));
  heard();
}

// The entries of the stations, running and starting; none without a paperboatd.
json stations() { return session::list(control_socket(), "station.list").value_or(json::array()); }

// The process an entry names: the one it was launched as, or that it was said for, else the one that holds it.
int process_of(const json& e) { return e.value("for_pid", e.value("pid", 0)); }
int start_of(const json& e) { return e.value("start_pid", e.value("pid", 0)); }

json start_entry(const StartingStation& b) {
  json doc = {{"port", b.port},
              {"name", b.name},
              {"dir", b.dir.string()},
              {"start_pid", b.pid},
              {"state", b.state},
              {"stage", b.stage},
              {"started_at_ms", b.started_at_ms},
              {"updated_at_ms", b.updated_at_ms},
              {"error", b.error},
              {"missing", b.missing},
              {"port_taken", b.port_taken}};
  if (!b.package_path.empty()) doc["package"] = b.package_path.string();
  if (!b.package_sha256.empty()) doc["sha256"] = b.package_sha256;
  return doc;
}

StartingStation starting_from(const json& e) {
  StartingStation b;
  b.name = e.value("name", "");
  b.dir = e.value("dir", "");
  b.port = e.value("port", 0);
  b.pid = start_of(e);
  b.state = e.value("state", "");
  b.stage = e.value("stage", "");
  b.started_at_ms = e.value("started_at_ms", int64_t{0});
  b.updated_at_ms = e.value("updated_at_ms", int64_t{0});
  b.error = e.value("error", "");
  b.missing = e.value("missing", std::vector<std::string>{});
  b.package_path = e.value("package", "");
  b.package_sha256 = e.value("sha256", "");
  b.port_taken = e.value("port_taken", false);
  return b;
}

// `b` as it is said now, stamped; false for a start with no port (a headless run), which nothing lists.
bool stamp(StartingStation& b) {
  b.updated_at_ms = now_ms();
  if (b.started_at_ms == 0) b.started_at_ms = b.updated_at_ms;
  return b.port > 0;
}

}  // namespace

std::pair<std::string, std::string> station_manager_detail::told_to_station(const StartingStation& b) {
  json told = start_entry(b);
  told["own"] = held().holder.own();
  return {kStartedEnv, told.dump()};
}

void StationManager::register_running_station(const RunningStation& station) {
  made_runtime_dir();
  json doc = {{"port", station.port},
              {"state", "running"},
              {"name", station.domain.empty() ? station.engine : station.domain},
              {"engine", station.engine},
              {"domain", station.domain},
              {"cwd", station.cwd.string()},
              {"dir", station.station_dir.string()},
              {"executable", station.executable},
              {"ws_url", local_ws(station.ws_url) ? station.ws_url : ws_url(station.port)},
              {"started_at", station.started_at > 0 ? station.started_at : current_timestamp()},
              {"started_at_ms", now_ms()},
              {"start_pid", station.pid}};
  if (station.pid != platform::current_pid()) doc["for_pid"] = station.pid;
  if (station.page_port > 0) doc["page_port"] = station.page_port;
  if (holding) {  // said for a station this process started: its package and when it was asked for stay
    Held& h = held();
    const std::lock_guard lock(h.mutex);
    if (const auto it = h.stations.find(station.port); it != h.stations.end())
      for (const char* key : {"name", "package", "sha256", "started_at_ms", "start_pid"})
        if (it->second.contains(key)) doc[key] = it->second[key];
  }
  // what the start that launched this process says of it: its package, when a person asked for it
  if (const char* told = std::getenv(kStartedEnv)) {
    const json start = json::parse(told, nullptr, false);
    if (start.is_object() && start.value("port", 0) == station.port)
      for (const char* key : {"name", "package", "sha256", "started_at_ms", "start_pid", "own"})
        if (start.contains(key)) doc[key] = start[key];
  }
  hold(std::move(doc));
}

void StationManager::unregister_running_station(int port) {
  if (!holding) return;
  Held& h = saying();
  {
    const std::lock_guard lock(h.mutex);
    if (!h.stations.erase(port)) return;
  }
  h.holder.drop_station(port);
  heard();
}

void StationManager::serving_page(int port) { served_page = port; }

std::vector<RunningStation> StationManager::list_running_stations() {
  std::vector<RunningStation> result;
  const int page = served_page;
  for (const json& e : stations()) {
    try {
      if (e.value("state", "") != "running") continue;
      const int port = e.value("port", 0), pid = process_of(e);
      if (port <= 0 || pid <= 0 || !ProcessRunner::is_alive(pid) || !is_port_listening(port)) continue;
      RunningStation b;
      b.port = port;
      b.pid = pid;
      b.engine = e.value("engine", "");
      b.domain = e.value("domain", "");
      b.cwd = e.value("cwd", "");
      b.station_dir = e.value("dir", "");
      b.executable = e.value("executable", "");
      b.ws_url = e.value("ws_url", ws_url(port));
      if (!local_ws(b.ws_url)) continue;  // not on this machine: never connected to
      b.started_at = e.value("started_at", int64_t{0});
      b.package_path = e.value("package", "");
      b.package_sha256 = e.value("sha256", "");
      b.page_port = e.value("page_port", 0);
      if (page && b.page_port && b.page_port != page) continue;  // another page's scratchpad
      result.push_back(std::move(b));
    } catch (const json::exception&) {  // said by something else: not a station of ours
    }
  }
  std::ranges::sort(result, [](const RunningStation& a, const RunningStation& b) { return a.port < b.port; });
  return result;
}

RuntimeLock::RuntimeLock(const std::string& name, std::chrono::seconds wait) {
#ifndef _WIN32
  fd_ = ::open((made_runtime_dir() / name).c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
  const auto until = std::chrono::steady_clock::now() + wait;
  while (fd_ >= 0 && !(held_ = ::flock(fd_, LOCK_EX | LOCK_NB) == 0) && (errno == EWOULDBLOCK || errno == EINTR) &&
         std::chrono::steady_clock::now() < until)
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
#else
  (void)name;
  (void)wait;
  held_ = true;  // no lock here: nothing to wait for
#endif
}

RuntimeLock::~RuntimeLock() {
#ifndef _WIN32
  if (fd_ < 0) return;
  ::flock(fd_, LOCK_UN);  // a child forked meanwhile may still hold the descriptor
  ::close(fd_);
#endif
}

void StationManager::write_start_record(StartingStation& b) {
  if (stamp(b)) hold(start_entry(b));
}

void StationManager::claim_start_record(StartingStation& b) {
  if (!stamp(b)) return;
  json doc = start_entry(b);
  doc["claim"] = true;  // nothing once the launched start has said its own
  hold(std::move(doc));
}

void StationManager::remove_start_record(int pid) {
  if (!holding) return;
  std::vector<int> ports;
  {
    Held& h = held();
    const std::lock_guard lock(h.mutex);
    for (const auto& [port, e] : h.stations)
      if (start_of(e) == pid || e.value("start_pid", 0) == pid) ports.push_back(port);
  }
  for (const int port : ports) unregister_running_station(port);
}

bool StationManager::update_start_stage(int port, std::string_view stage, int pid) {
  if (pid <= 0) return false;
  for (const json& e : stations()) {
    if (e.value("port", 0) != port || e.value("state", "") != "starting" || start_of(e) != pid) continue;
    StartingStation b = starting_from(e);
    b.stage = std::string(stage);
    write_start_record(b);
    return true;
  }
  return false;
}

std::vector<StartingStation> StationManager::list_starting_stations() {
  std::vector<StartingStation> out;
  const int64_t now = now_ms();
  for (const json& e : stations()) {
    try {
      if (e.value("state", "") == "running") continue;
      StartingStation b = starting_from(e);
      // A failed start is kept a minute (its process has usually exited); any other dies with its process. One that
      // failed for toolkits it needs stays until a later start on its port replaces it: the wait screen offers to
      // install them, and the install route reads them from it, however long that takes.
      const bool stale = b.state == "failed" ? b.missing.empty() && now - b.updated_at_ms > kFailedKeptMs
                                             : (b.pid <= 0 || !ProcessRunner::is_alive(b.pid));
      if (stale) {
        unregister_running_station(b.port);  // one of this process's own goes with it
        continue;
      }
      out.push_back(std::move(b));
    } catch (const json::exception&) {
    }
  }
  std::ranges::sort(out, [](const StartingStation& a, const StartingStation& b) {
    return std::tie(a.started_at_ms, a.updated_at_ms) < std::tie(b.started_at_ms, b.updated_at_ms);
  });
  return out;
}

bool StationManager::superseded(const StartingStation& start) {
  const bool package = !start.package_path.empty();
  std::error_code ec;
  const fs::path target = fs::weakly_canonical(package ? start.package_path : start.dir, ec);
  if (ec || target.empty()) return false;
  return std::ranges::any_of(list_running_stations(), [&](const RunningStation& later) {
    std::error_code each;
    // another export of the package, or the folder started again
    if (package ? later.package_path.empty() || later.package_sha256 == start.package_sha256
                : !later.package_path.empty())
      return false;
    return later.port != start.port &&
           fs::weakly_canonical(package ? later.package_path : later.station_dir, each) == target &&
           started_after(later.port, start.started_at_ms);
  });
}

bool StationManager::started_after(int port, int64_t ms) {
  return std::ranges::any_of(stations(), [&](const json& e) {
    return e.value("port", 0) == port && e.value("started_at_ms", int64_t{0}) > ms;
  });
}

int station_manager_detail::recorded_pid(int port) {
  for (const char* op : {"station.list", "session.list"})  // a station, a page's server
    for (const json& e : session::list(control_socket(), op).value_or(json::array())) {
      if (e.value("port", 0) != port || e.value("state", "running") != "running") continue;
      if (const int pid = process_of(e); pid > 0 && ProcessRunner::is_alive(pid)) return pid;
    }
  return 0;
}

std::string StationManager::cant_hold() {
  auto keeps = session::keeps_list(control_socket());
  if (!keeps) {
    try {
      start_paperboatd();
    } catch (const std::exception&) {
      return {};  // no Paperboat here at all
    }
    keeps = session::keeps_list(control_socket());
  }
  if (keeps.value_or(true)) return {};
  return "this Simplicial needs Paperboat 0.21.0 or newer: the paperboatd running here doesn't keep the list of "
         "what runs, so what Simplicial starts couldn't be ended. Update Paperboat, then run: paperboat daemon stop";
}

void StationManager::hold_session(int port, const fs::path& folder, std::function<void()> idle) {
  Held& h = saying();
  h.holder.on_event([idle = std::move(idle)](const json& event) {
    if (event.value("event", "") == "session.idle") idle();
  });
  std::error_code ec;
  const char* example = std::getenv("PAPERBOAT_EXAMPLE");
  h.holder.session({{"id", "simplicial-" + std::to_string(port)},
                    {"app", "simplicial"},
                    {"project", folder.empty() ? std::string() : fs::absolute(folder, ec).lexically_normal().string()},
                    {"example", example ? example : ""},
                    {"port", port},
                    {"url", "http://127.0.0.1:" + std::to_string(port) + "/"},
                    {"log", ""},
                    {"started", current_timestamp()}});
  heard();
}

void StationManager::session_windows(int count) { held().holder.windows(count); }

std::vector<int> StationManager::session_processes() {
  std::vector<int> out;
  const std::string tag = held().holder.tag();
  for (const json& e : stations())
    if (e.value("tag", "") == tag && !e.value("own", false))
      if (const int pid = start_of(e); pid > 0 && pid != platform::current_pid()) out.push_back(pid);
  return out;
}

bool StationManager::session_running() {
  const std::string tag = held().holder.tag();
  ix::HttpClient http;
  for (const json& e : stations()) {
    if (e.value("tag", "") != tag || e.value("own", false) || e.value("state", "") != "running") continue;
    const auto ask = http.createRequest();
    ask->connectTimeout = 1;
    ask->transferTimeout = 2;
    // a station from before this answers no count: it has none to wait for
    const auto answer = http.get("http://127.0.0.1:" + std::to_string(e.value("port", 0)) + "/paperboat/running", ask);
    const json said = json::parse(answer->body, nullptr, /*allow_exceptions=*/false);
    if (said.is_object() && said.value("runs", 0) > 0) return true;
  }
  return false;
}

std::string StationManager::status_json(std::string_view filter) {
  const auto matches = [&](std::string_view name, int port) {
    return filter.empty() || filter == name || filter == std::to_string(port);
  };
  json list = json::array();
  const auto running = list_running_stations();
  const int64_t now = now_ms();
  for (const auto& b : list_starting_stations()) {
    if (!matches(b.name, b.port)) continue;
    json one = {{"name", b.name},
                {"state", b.state},
                {"stage", b.stage},
                {"port", b.port},
                {"pid", b.pid},
                {"dir", b.dir.string()},
                {"elapsed", std::round(static_cast<double>(now - b.started_at_ms) / 100.0) / 10.0}};
    // how long it has been at this stage: a station's file that is long in loading (#607)
    if (b.state == "starting")
      one["stage_elapsed"] = std::round(static_cast<double>(now - b.updated_at_ms) / 100.0) / 10.0;
    if (!b.error.empty()) one["error"] = b.error;
    if (b.error == kStationWaits) one["waits"] = true;
    if (!b.missing.empty()) one["missing"] = b.missing;
    if (b.port_taken) one["port_taken"] = true;
    list.push_back(std::move(one));
  }
  const int64_t now_s = now / 1000;
  for (const auto& r : running) {
    const std::string name = r.domain.empty() ? r.engine : r.domain;
    // Asked for by the name its start used (its folder), or by its own.
    if (!matches(name, r.port) && !matches(r.station_dir.filename().string(), r.port)) continue;
    json one = {{"name", name},
                {"state", "running"},
                {"port", r.port},
                {"pid", r.pid},
                {"url", r.ws_url.empty() ? ws_url(r.port) : r.ws_url}};
    if (r.started_at > 0) one["elapsed"] = static_cast<double>(now_s - r.started_at);
    list.push_back(std::move(one));
  }
  return json{{"stations", list}}.dump();
}

}  // namespace paperboat::core
