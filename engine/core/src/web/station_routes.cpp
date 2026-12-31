#include "page_server.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/core/examples.hpp"
#include "paperboat/core/hubs.hpp"
#include "paperboat/core/process.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/core/subsystems.hpp"
#include "paperboat/core/workspace.hpp"

namespace paperboat::core::web {

namespace {

// Where the page server writes the log of a station it started (`station/start`), by its port.
fs::path start_log(int port) {
  return platform::runtime_dir() / ("simplicial-station-" + std::to_string(port) + ".log");
}

// The first and the last port a station this server starts may get. A port is taken only once its station listens on it,
// and one on its way is known by its start record: another page server, with records of its own, could choose the same.
// So the tests, whose page servers run side by side, give each its own ports (PAPERBOAT_STATION_PORTS=20079-20098).
std::pair<int, int> station_ports() {
  int first = 0, last = 0;
  char dash = 0;
  if (const char* own = std::getenv("PAPERBOAT_STATION_PORTS"); own && std::istringstream(own) >> first >> dash >> last)
    if (dash == '-' && first > 0 && first <= last && last <= 65535) return {first, last};
  return {51301, 51399};
}

bool sha256_text(const std::string& value) {
  return value.size() == 64 && std::ranges::all_of(value, [](unsigned char c) { return std::isxdigit(c); });
}

bool same_sha256(const std::string& a, const std::string& b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](unsigned char x, unsigned char y) {
           return std::tolower(x) == std::tolower(y);
         });
}

// The port of the host that runs the station at `target` already (a live host, or one starting), else 0: a station runs
// once. A folder is its station. A package is its path and `sha256` (hubs::found matches a host to a package the same
// way): one exported again is another station, and the old one ends when no window is on it (#657).
int running_host(const fs::path& target, const std::string& sha256) {
  std::error_code ec;
  const fs::path wanted = fs::weakly_canonical(target, ec);
  if (ec) return 0;
  const auto here = [&](const fs::path& at) {
    std::error_code each;
    return !at.empty() && fs::weakly_canonical(at, each) == wanted && !each;
  };
  const bool package = !sha256.empty();
  // a folder started again after a change has the one before it too: one that is starting, else the newest that runs
  int port = 0;
  std::int64_t newest = 0;
  for (const auto& host : StationManager::list_running_stations())
    if ((package ? same_sha256(host.package_sha256, sha256) && here(host.package_path)
                 : host.package_path.empty() && here(host.station_dir)) &&
        host.started_at >= newest) {
      port = host.port;
      newest = host.started_at;
    }
  // one that is starting: said from the moment it is asked for, until the station's own takes its place
  for (const auto& start : StationManager::list_starting_stations()) {
    if (start.state == "failed" || start.port <= 0) continue;
    if (package ? same_sha256(start.package_sha256, sha256) && here(start.package_path)
                : start.package_path.empty() && here(start.dir))
      port = start.port;
  }
  return port;
}

// The record of the `start` just launched as `pid`: its port, and a package's path and digest, are taken from now on,
// while it unpacks and builds (#655).
void claim(StartingStation start, int pid) {
  start.pid = pid;
  start.state = "starting";
  start.stage = "prepare";
  start.started_at_ms = 0;
  start.error.clear();
  start.missing.clear();
  start.port_taken = false;
  StationManager::claim_start_record(start);
}

}  // namespace

// A flow's station (plans/2026-11-26_12-55_psf_pst_rework.md), for this computer only:
// GET /__paperboat/station/find?hub=&path=<psf> (or &name=&version=): where it is (hubs::find);
// POST /__paperboat/station/start?hub=&path=<pst or station folder> (or ?name=&version=, an installed one), from
// the page: `paperboat start` it on a free port, in the background, and answer {port, url} (the page then waits on
// /__paperboat/status), or, for a .pst already running (its path and digest), that host's, or {waits} for a station
// that waits for a person (&asked=1: they asked); GET /__paperboat/station/
// log?port=: what a start the page asked for wrote.
ix::HttpResponsePtr station_route(const std::string& path, const ix::HttpRequestPtr& request, const std::string& cli) {
  const std::string id = query(request->uri, "hub"), rel = query(request->uri, "path");
  const std::string name = query(request->uri, "name"), version = query(request->uri, "version");
  std::error_code ec;
  const fs::path root = root_of(cli, request->uri);
  if ((!id.empty() || !query(request->uri, "folder").empty()) && (root.empty() || !fs::is_directory(root, ec)))
    return refuse(404, say("simplicial.msg.no-hub-or-folder"));
  if (path == "/__paperboat/station/find") {
    if (rel.empty() && name.empty())
      return refuse(400, say("simplicial.msg.request", {{"why", "a flow's path or a station's name"}}));
    return respond(200, "application/json", hubs::find(root, rel, name, version, hubs::elsewhere()).dump());
  }
  if (path == "/__paperboat/station/log") {
    const std::string port = query(request->uri, "port");
    if (port.empty() || port.find_first_not_of("0123456789") != std::string::npos || port.size() > 5)
      return refuse(400, say("simplicial.msg.request", {{"why", "a port"}}));
    std::ifstream in(start_log(std::stoi(port)), std::ios::binary);
    std::stringstream body;
    body << in.rdbuf();
    return respond(200, "text/plain; charset=utf-8", body.str());
  }
  // POST /__paperboat/station/install?port=: the start on that port failed for optional toolkits it needs (its
  // status' `missing`): install them as `simplicial toolkit install` does (each brings what it requires), then start
  // the station again on that port. Answered at once (202), as /start is (#136): the install (a clone and a build,
  // minutes on a slow machine) goes on in the background, and its start record says how it goes: state
  // `installing`, the toolkit at hand as its stage, a failure kept with its message. The page waits on
  // /__paperboat/status as for any start, and Show log reads the start's log, which gets the install's lines.
  if (path == "/__paperboat/station/install") {
    if (request->method != "POST" || !from_page(request))
      return refuse(405, say("simplicial.msg.post-from-page", {{"what", " installs a toolkit"}}));
    const std::string port = query(request->uri, "port");
    if (port.empty() || port.find_first_not_of("0123456789") != std::string::npos || port.size() > 5)
      return refuse(400, say("simplicial.msg.request", {{"why", "a port"}}));
    // one install at a time: two windows waiting on the same station would clone into the same stage folder; the
    // second then finds the install the first one began in place of the failure, and nothing to install
    static std::mutex taking;
    static std::atomic<bool> busy = false;
    const std::lock_guard one(taking);
    if (busy) return refuse(409, say("simplicial.msg.install-busy"));
    std::optional<StartingStation> failed;
    for (const auto& b : StationManager::list_starting_stations())
      if (b.port == std::stoi(port)) failed = b;  // the latest on the port
    if (!failed || failed->state != "failed" || failed->missing.empty())
      return refuse(404, say("simplicial.msg.no-missing-toolkit"));
    // the failure is answered: an install of this server's in its place (alive while this server is), now, so
    // nothing reads the failure in between
    StartingStation installing = *failed;
    installing.pid = platform::current_pid();
    installing.state = "installing";
    installing.stage = "installing " + failed->missing.front();
    installing.error.clear();
    installing.started_at_ms = 0;  // a new start on the port: the failure goes
    StationManager::write_start_record(installing);
    busy = true;
    std::thread([installing, was = failed->pid, port = std::stoi(port)]() mutable {
      // what it does goes to the start's log, which the wait screen's Show log reads; one an earlier install brought
      // with it (control brings optimization) is skipped, not built again
      std::ofstream log(start_log(port), std::ios::app);
      const auto line = [&](std::string_view level, std::string_view text) {
        log << "[" << level << "] " << text << std::endl;
      };
      const auto fail = [&](const std::string& why) {
        line("error", why);
        StationManager::remove_start_record(installing.pid);
        installing.pid =
            was;  // a failure needs no live process; the record of this server's pid is for its next install
        installing.state = "failed";
        installing.error = why;
        installing.missing.clear();  // installed or not, Install again would do the same: Show log says why
        StationManager::write_start_record(installing);
        busy = false;
      };
      // nothing it throws may leave the thread: that ends the page server (a toolkits folder it can't write, say)
      try {
        for (const auto& toolkit_name : installing.missing) {
          const auto all = toolkit::list_toolkits(toolkit::find_repo_root());
          if (std::ranges::any_of(
                  all, [&](const toolkit::ToolkitEntry& t) { return t.name == toolkit_name && t.installed; }))
            continue;
          installing.stage = "installing " + toolkit_name;
          StationManager::write_start_record(installing);
          if (const auto r = toolkit::install_toolkit(toolkit_name, {}, {}, {}, line); !r.ok)
            return fail(toolkit_name + ": " + r.message);
        }
        const int pid = ProcessRunner::run_detached(
            {platform::exe_path().string(), "start", installing.dir.string(), "--port", std::to_string(port)}, {},
            {{kWindowStartEnv, "1"}}, start_log(port));
        if (pid <= 0) return fail("can't start " + installing.name);
        claim(installing, pid);
        StationManager::remove_start_record(installing.pid);
        busy = false;
      } catch (const std::exception& err) {
        fail(std::string("the install stopped: ") + err.what());
      }
    }).detach();
    return respond(202, "application/json", json{{"port", std::stoi(port)}}.dump());
  }
  if (path != "/__paperboat/station/start") return refuse(404, say("simplicial.msg.not-found"));
  if (request->method != "POST" || !from_page(request))
    return refuse(405, say("simplicial.msg.post-from-page", {{"what", " starts a station"}}));
  fs::path target;
  std::string package_sha256;
  if (!root.empty()) {
    // "." is the folder itself: a station's folder opened as the window's folder, its flow in it
    const auto at = rel == "." ? std::optional(fs::weakly_canonical(root, ec)) : hubs::inside(root, rel);
    if (!at ||
        !(at->extension() == ".pst" ? fs::is_regular_file(*at, ec) : fs::is_regular_file(*at / "station.toml", ec)))
      return refuse(400, say("simplicial.msg.not-a-station"));
    target = *at;
    if (target.extension() == ".pst") {
      const auto packages = hubs::stations({target});
      if (packages.size() != 1 || !sha256_text(packages.front().sha256))
        return refuse(400, say("simplicial.msg.not-a-station"));
      package_sha256 = packages.front().sha256;
      const std::string requested_sha256 = query(request->uri, "sha256");
      if (!requested_sha256.empty() && !sha256_text(requested_sha256))
        return refuse(400, say("simplicial.msg.request", {{"why", "a SHA-256 package digest"}}));
      if (!requested_sha256.empty() && !same_sha256(requested_sha256, package_sha256))
        return refuse(409, say("simplicial.msg.package-changed"));
      workspace::remember("file", target, id);
    } else if (!query(request->uri, "sha256").empty()) {
      return refuse(400, say("simplicial.msg.request", {{"why", "a digest only for a .pst package"}}));
    }
  } else {
    const json f = hubs::find({}, "", name, version, hubs::elsewhere());
    if (!f.contains("found") || f["found"]["where"] != "installed")
      return refuse(404, say("simplicial.msg.no-installed-station", {{"name", name}}));
    target = f["found"].value("path", "");
  }
  // from here to the new start's record, one start at a time: two that arrive together never get one port, nor one
  // station two hosts
  static std::mutex starting;  // where there is no file lock (Windows)
  const std::lock_guard here{starting};
  const RuntimeLock ports("ports.lock");
  // the station opened again, from this window or another: its host is running, so it is that one, never another. A
  // folder changed since it was started is another station: it waits or starts as any changed one.
  const auto as_started = [&] {
    return !package_sha256.empty() ||
           (StationManager::changed_since_start(target).empty() && StationManager::link_leading_out(target).empty());
  };
  if (const int running = running_host(target, package_sha256); running > 0 && as_started())
    return respond(200, "application/json",
                   json{{"port", running}, {"url", "ws://localhost:" + std::to_string(running)}}.dump());
  // `asked=1`: a person pressed Start or Run. Without it a flow was opened, and a station written in code starts only
  // when it is what a person started here before; else the page is told that it waits (by_itself.cpp).
  const bool asked = query(request->uri, "asked") == "1";
  if (!asked && target.extension() != ".pst" && !StationManager::starts_by_itself(target)) {
    json waits{{"waits", true}, {"changed", StationManager::changed_since_start(target)}};
    if (const std::string out = StationManager::link_leading_out(target); !out.empty()) waits["out"] = out;
    return respond(200, "application/json", waits.dump());
  }
  const auto [first, last] = station_ports();
  const int port = StationManager::find_free_port(first, last);
  if (port <= 0) return refuse(503, say("simplicial.msg.no-station-port"));
  std::vector<std::pair<std::string, std::string>> env{{kWindowStartEnv, "1"}};
  if (!package_sha256.empty()) env.emplace_back("PAPERBOAT_START_PACKAGE_SHA256", package_sha256);
  std::vector<std::string> argv = {platform::exe_path().string(), "start", target.string(), "--port",
                                   std::to_string(port)};
  // A package that would be built on this computer waits too. An example doesn't, and only this server may know the
  // folder is one (`paperboat example open` started it there): `paperboat start` mustn't look again.
  if (!asked && !examples::shipped(target)) argv.emplace_back("--by-itself");
  const int pid = ProcessRunner::run_detached(argv, {}, env, start_log(port));
  if (pid <= 0) return refuse(500, say("simplicial.msg.cant-start", {{"name", target.filename().string()}}));
  std::error_code dir_ec;
  claim({.name = (fs::is_directory(target, dir_ec) ? target.filename() : target.stem()).string(),
         .dir = target,
         .port = port,
         .pid = pid,
         .state = {},
         .stage = {},
         .started_at_ms = 0,
         .updated_at_ms = 0,
         .error = {},
         .package_path = package_sha256.empty() ? fs::path{} : target,
         .package_sha256 = package_sha256},
        pid);
  return respond(200, "application/json",
                 json{{"port", port}, {"url", "ws://localhost:" + std::to_string(port)}}.dump());
}

}  // namespace paperboat::core::web
