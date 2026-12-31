#include "page_server.hpp"

#include <unistd.h>  // mkdtemp, where macOS declares it

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include <toml++/toml.hpp>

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

// What a .pss needs (paperboat#259, P7, #282), for the kit's NeedsNotice: POST /__paperboat/package/check with the needs
// as its body (`paperboat package check --needs <json> --json`, a row per need: the CLI holds the one version rule), and
// POST /__paperboat/package/install?package=&version= (`paperboat package install <package>@<version>`, with `--hub` when
// the page works in a hub of yours; from the page only; PAPERBOAT_FROM, which bin/simplicial sets, tells the bell and the
// other apps it came from Simplicial). A refusal is the CLI's own words.
//
// An install goes on in the background, as a station's start does (review of #323): a build can take minutes, and a
// request held that long would hold one of the server's few threads. POST answers 202 {id} at once (the same id while
// that package@version is still being installed: one CLI, not two); GET /__paperboat/package/install?id= says how it
// goes, {state: working|done|failed, line (the CLI's latest), error (its words, when it failed)}, and the page waits on
// it. The last 32 are kept, and any that still works; one stops after 30 minutes, as before.
struct PackageJob {
  std::string package, version, state = "working", line, error;
  int installed = -1;  // how many add-ons it put in, from its --json answer (a made package's install); -1: not said
};

std::mutex package_jobs_lock;

std::map<int, PackageJob> package_jobs;

int package_jobs_next = 1;

// The folders this server's `package make` wrote (simplicial#343): Install it for me now and Save as .pbpkg… take only
// these, so the page installs or packs nothing but what it just made from its own files. Kept by their canonical path,
// so the same folder named another way (a symlink, `..`) still counts.
std::mutex made_folders_lock;

std::set<fs::path> made_folders;

json job_json(const PackageJob& j) {
  json out = {{"package", j.package}, {"version", j.version}, {"state", j.state}, {"line", j.line}, {"error", j.error}};
  if (j.installed >= 0)
    out["installed"] = j.installed;  // for the made toast: what it put in, never the dry run's count
  return out;
}

// The CLI's --json answer at the end of its stdout, on one line or pretty-printed over many (its first line at the margin,
// { or [). Discarded when there is none.
json json_at_end(const std::vector<std::string>& lines) {
  for (std::size_t i = lines.size(); i-- > 0;) {
    if (lines[i].empty() || (lines[i][0] != '{' && lines[i][0] != '[')) continue;
    std::string text;
    for (std::size_t k = i; k < lines.size(); ++k) text += lines[k] + "\n";
    if (json j = json::parse(text, nullptr, false); !j.is_discarded()) return j;
  }
  return json(json::value_t::discarded);
}

// Why the CLI refused, in its own words: with --json its answer on stdout, {"error": …}, and nothing on stderr; else what
// it wrote on stderr.
std::string why_refused(const std::string& cli, const json& answer, const std::string& stderr_text) {
  if (answer.is_object() && answer.contains("error") && answer["error"].is_string()) return answer["error"];
  return stderr_text.empty() ? "can't run " + cli : stderr_text;
}

// Whether `package install <name> --hub <hub>` installs for you and lists the package in the hub: Paperboat 0.19.1 and
// newer (before, --hub asked for one of the hub's own packages, and the install was refused).
bool lists_in_hubs(const std::string& version) {
  int major = 0, minor = 0, patch = 0;
  return std::sscanf(version.c_str(), "%d.%d.%d", &major, &minor, &patch) == 3 &&
         std::tuple(major, minor, patch) >= std::tuple(0, 19, 1);
}

// One install in the background: `name`@`version` from where packages are found, or a made package's folder (`name`
// the folder, no version: `package install --from <folder>`, with `--hub` when it was made in the hub). With `reopen`,
// passes `--reopen` so Paperboat closes this app, updates it and the package together, and opens again where it was.
int start_package_install(const std::string& cli, const std::string& name, const std::string& version,
                          const std::string& hub = "", bool reopen = false) {
  std::vector<std::string> argv = {cli, "package", "install"};
  if (version.empty()) argv.insert(argv.end(), {"--from", name});
  else argv.push_back(name + "@" + version);
  if (!hub.empty()) argv.insert(argv.end(), {"--hub", hub});
  if (reopen) argv.push_back("--reopen");
  if (version.empty()) argv.push_back("--json");  // a made package's: its answer says what it put in
  std::lock_guard lock(package_jobs_lock);
  for (const auto& [id, j] : package_jobs)
    if (j.package == name && j.version == version && j.state == "working") return id;
  const int id = package_jobs_next++;
  package_jobs[id] = PackageJob{name, version, "working", "", ""};
  for (auto it = package_jobs.begin(); package_jobs.size() > 32 && it != package_jobs.end();)
    it = it->second.state == "working" ? std::next(it) : package_jobs.erase(it);
  std::thread([argv, id]() {
    const std::string& program = argv.front();
    const auto set = [&](auto&& change) {
      std::lock_guard l(package_jobs_lock);
      if (const auto it = package_jobs.find(id); it != package_jobs.end()) change(it->second);
    };
    std::string said;  // its stderr
    std::vector<std::string> out;  // its stdout: with --json, its answer at the end
    // nothing it throws may leave the thread: that ends the page server
    try {
      std::stop_source stop;
      std::jthread watch([&stop](std::stop_token done) {  // the 30 minutes run_sync gave it
        std::mutex m;
        std::condition_variable_any cv;
        std::unique_lock l(m);
        if (!cv.wait_for(l, done, std::chrono::minutes(30), [] { return false; }) && !done.stop_requested())
          stop.request_stop();
      });
      const int code = ProcessRunner::run_stream(
          argv, {}, {},
          [&](std::string_view stream, std::string_view text) {
            std::string t(text);
            while (!t.empty() && (t.back() == '\r' || t.back() == '\n' || t.back() == ' ')) t.pop_back();
            if (t.empty()) return;
            if (stream == "stderr" && said.size() < 16384) said += t + "\n";
            if (stream == "stdout" && out.size() < 4096)
              for (std::size_t at = 0, nl; at <= t.size(); at = nl + 1) {  // a chunk may hold several lines
                nl = t.find('\n', at);
                if (nl == std::string::npos) nl = t.size();
                out.push_back(t.substr(at, nl - at));
              }
            // its --json answer is read whole at the end, never shown as its latest line
            if (stream == "stdout" &&
                (t.front() == '{' || t.front() == '}' || t.front() == '[' || t.front() == ']' || t.front() == ' '))
              return;
            set([&](PackageJob& j) { j.line = t; });
          },
          stop.get_token(), /*background=*/true);
      const bool late = stop.stop_requested();
      watch.request_stop();
      const json answer = json_at_end(out);
      set([&](PackageJob& j) {
        if (answer.is_object() && answer.contains("installed") && answer["installed"].is_array())
          j.installed = static_cast<int>(answer["installed"].size());
        if (code == 0 && !late) return void(j.state = "done");
        j.state = "failed";
        j.error = late ? "paperboat package install: no answer in 30 minutes" : why_refused(program, answer, said);
      });
    } catch (const std::exception& e) {
      set([&](PackageJob& j) { j.state = "failed", j.error = std::string("the install stopped: ") + e.what(); });
    }
  }).detach();
  return id;
}

// What the .pss files among these need: each toolkit they name, at the range they were saved with, once, with the files
// that name it.
json needs_of(const std::vector<std::string>& files) {
  json out = json::array();
  for (const std::string& file : files) {
    if (!file.ends_with(".pss")) continue;
    std::ifstream in(file, std::ios::binary);
    const json doc = json::parse(in, nullptr, /*allow_exceptions=*/false);
    if (!doc.is_object() || !doc.contains("toolkits") || !doc["toolkits"].is_array()) continue;
    for (const json& toolkit : doc["toolkits"]) {
      if (!toolkit.is_object() || !toolkit.contains("name") || !toolkit["name"].is_string()) continue;
      json need = {{"kind", "toolkit"}, {"name", toolkit["name"]}, {"range", ""}, {"files", json::array()}};
      if (toolkit.contains("version") && toolkit["version"].is_string()) need["range"] = toolkit["version"];
      const auto same = std::find_if(out.begin(), out.end(), [&](const json& n) {
        return n["name"] == need["name"] && n["range"] == need["range"];
      });
      json& row = same == out.end() ? out.emplace_back(std::move(need)) : *same;
      if (row["files"].empty() || row["files"].back() != file) row["files"].push_back(file);
    }
  }
  return out;
}

// `paperboat package make …`, told what the files need, which it writes into the package. `guest_of`: the shared hub's
// folder when a guest makes it, so that no package only the host has is named.
ProcessResult make_package(const std::vector<std::string>& argv, const json& needs, const std::string& guest_of = "") {
  const auto run = [](const std::vector<std::string>& args) {
    return ProcessRunner::run_sync(args, {}, {}, std::chrono::seconds(60));
  };
  if (needs.empty()) return run(argv);
  json asked = json::array();
  for (const json& n : needs) asked.push_back({{"kind", n["kind"]}, {"name", n["name"]}, {"range", n["range"]}});
  std::vector<std::string> told = argv;
  told.insert(told.end(), {"--needs", asked.dump()});
  if (!guest_of.empty()) told.insert(told.end(), {"--guest", guest_of});
  ProcessResult r = run(told);
  // a Paperboat before 0.17.0 doesn't take --needs: say what to do about it, not which flag it lacks
  const json said = json::parse(r.stdout_text, nullptr, /*allow_exceptions=*/false);
  if (said.is_object() && said.value("msg", json()) == "paperboat.msg.unknown-flag")
    r.stdout_text = json{{"error",
                          "this Paperboat is too old to make a package of subsystem files: install Paperboat 0.17.0 or "
                          "newer"}}
                        .dump();
  return r;
}

// Whether this person may run code, as the share says on each of their requests. An older Paperboat says it once, of
// every guest (`paperboat share --run-code`). Told nothing, they may not.
bool may_run_code(const GatewayContext& person) {
  if (!person.may.empty()) return person.may == "run";
  const char* v = std::getenv("PAPERBOAT_SHARE_RUN_CODE");
  return v && std::string_view(v) == "1";
}

// What a guest may package without that: subsystem files, which are data. Every other kind is something the host's
// install would run or load.
bool data_only(const std::string& file) { return file.ends_with(".pss"); }

// A made package's folder holds subsystem files and its manifest, and no link: looked at here, never taken from the page.
bool data_only_package(const fs::path& folder) {
  std::error_code ec;
  for (auto it = fs::recursive_directory_iterator(folder, ec); !ec && it != fs::recursive_directory_iterator();
       it.increment(ec)) {
    if (it->is_symlink(ec)) return false;
    if (it->is_directory(ec) || it->path() == folder / "paperboat-package.toml") continue;
    if (!data_only(it->path().filename().string())) return false;
  }
  return !ec;
}

}  // namespace

// A guest's Make a package from these… and Save as .pbpkg…, in a shared hub: the desktop's routes, on the hub's own
// files, into a new folder of its packages/ and a .pbpkg at its top. No answer names a path of this computer's, and what
// Paperboat says, which does, stays in this server's log. Install is the host's.
ix::HttpResponsePtr shared_package_route(const Ask& a) {
  if (a.request->method != "POST" || !from_page(a.request))
    return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
  const fs::path root = shared_root(a.gateway);
  if (root.empty() || examples::inside(root)) return refuse(403, say("simplicial.msg.not-this-folder"));
  const json b = json::parse(a.request->body, nullptr, false);
  if (!b.is_object()) return refuse(400, say("simplicial.msg.request", {{"why", "a JSON object"}}));
  const bool run = may_run_code(a.gateway);
  std::error_code ec;
  const auto failed = [&](const char* what, const ProcessResult& r) {
    std::cerr << "simplicial: a guest's package " << what << " failed: " << r.stdout_text << r.stderr_text << std::endl;
    return refuse(502, say("simplicial.msg.package-failed", {{"what", what}}));
  };

  if (a.path == "/__paperboat/package/pack") {  // {folder: as make answered it, to: "." (the hub's top)}
    const std::string folder = b.value("folder", "");
    if (b.value("to", "") != ".") return refuse(403, say("simplicial.msg.not-this-folder"));
    const fs::path from = canonical_or_normal(root / folder);
    bool made = false;
    {
      std::lock_guard lock(made_folders_lock);
      made = folder.starts_with("packages/") && from.parent_path() == root / "packages" && made_folders.contains(from);
    }
    if (!made || !fs::is_regular_file(from / "paperboat-package.toml", ec))
      return refuse(400, say("simplicial.msg.not-made-here"));
    std::string name, version;
    try {
      const toml::table manifest = toml::parse_file((from / "paperboat-package.toml").string());
      name = manifest["package"]["name"].value_or(std::string());
      version = manifest["package"]["version"].value_or(std::string());
    } catch (const toml::parse_error&) {
    }
    static const std::regex kWord("[A-Za-z0-9][A-Za-z0-9.+_-]{0,127}");
    if (!std::regex_match(name, kWord) || !std::regex_match(version, kWord))
      return refuse(400, say("simplicial.msg.not-made-here"));
    if (!run && !data_only_package(from)) return refuse(403, say("simplicial.msg.pack-needs-permission"));
    // never over a file that is there: the next free name, as a copy gets
    const std::string stem = name + "-" + version;
    std::string file = stem + ".pbpkg";
    for (int n = 2; fs::symlink_status(root / file, ec).type() != fs::file_type::not_found; ++n)
      file = stem + "-" + std::to_string(n) + ".pbpkg";
    if (!guest_path_allowed(root, file, true)) return refuse(403, say("simplicial.msg.not-this-folder"));
    // packed aside, in a new folder only this user opens, then copied into the hub only where nothing is
    std::string pattern = (fs::temp_directory_path() / "simplicial-pack-XXXXXX").string();
    if (!::mkdtemp(pattern.data())) {
      std::cerr << "simplicial: no temporary folder to pack in: " << std::strerror(errno) << std::endl;
      return refuse(500, say("simplicial.msg.package-failed", {{"what", "pack"}}));
    }
    const fs::path aside = pattern;
    const auto r = ProcessRunner::run_sync({a.cli, "package", "pack", from.string(), "--to", aside.string(), "--json"},
                                           {}, {}, std::chrono::seconds(120));
    bool kept = false;
    if (r.ok()) {
      kept = fs::copy_file(aside / (stem + ".pbpkg"), root / file, ec);
      if (!kept) std::cerr << "simplicial: a guest's package was not put in the hub: " << ec.message() << std::endl;
    }
    fs::remove_all(aside, ec);
    if (!kept) return failed("pack", r);
    return respond(200, "application/json",
                   json{{"file", file}, {"line", "packed " + name + " " + version + " → " + file}}.dump());
  }

  // {name, files: [paths in the hub], dry?, license?}: the desktop's, but never a folder of the guest's naming
  const std::string name = b.value("name", ""), license = b.value("license", "");
  const bool dry = b.value("dry", false);
  static const std::regex kName("[a-z0-9][a-z0-9-]{0,63}"), kLicense("[A-Za-z0-9(][A-Za-z0-9.+() -]{0,127}");
  if (!std::regex_match(name, kName)) return refuse(400, say("simplicial.msg.package-name"));
  if (!license.empty() && !std::regex_match(license, kLicense)) return refuse(400, say("simplicial.msg.licence"));
  if (!b.value("to", "").empty()) return refuse(403, say("simplicial.msg.not-this-folder"));
  const json files = b.value("files", json::array());
  if (!files.is_array() || files.empty() || files.size() > 500)
    return refuse(400, say("simplicial.msg.request", {{"why", "which files of the folder?"}}));
  std::string hub_name = a.gateway.hub_name;
  if (hub_name.empty()) {
    std::lock_guard lock(workspace_lock);
    hub_name = current_workspace.value("name", "");
  }
  // the page knows the hub by its name, and its files as paths under it
  const auto shown = [&](const std::string& rel) { return hub_name + "/" + rel; };
  std::vector<std::string> argv = {a.cli, "package", "make", name};
  std::map<std::string, std::string> sent;  // what the CLI is given, by the path in the hub it was asked for
  std::vector<std::string> held;  // what needs the permission to run code
  std::set<std::string> named;  // the subsystem files' names: a package takes one of each
  for (const auto& f : files) {
    const std::string rel = f.is_string() ? f.get<std::string>() : "";
    const fs::path at = (root / rel).lexically_normal();
    if (!guest_path_allowed(root, rel, false) || !fs::is_regular_file(at, ec))
      return refuse(400, say("simplicial.msg.not-in-folder", {{"path", rel.empty() ? f.dump() : rel}}));
    if (!run && !data_only(rel)) {
      held.push_back(rel);
      continue;
    }
    if (data_only(rel) && !named.insert(at.filename().string()).second)
      return refuse(400, say("simplicial.msg.named-twice", {{"file", at.filename().string()}}));
    argv.push_back(at.string());
    sent[at.string()] = rel;
  }
  if (!dry && !held.empty()) return refuse(403, say("simplicial.msg.make-needs-permission"));
  const std::string folder = "packages/" + name;
  const PackagePlace place = place_for_package(root, name);
  if (place == PackagePlace::refused) return refuse(403, say("simplicial.msg.not-this-folder"));
  if (!dry && place == PackagePlace::taken)
    return refuse(409, say("simplicial.msg.in-hub-already", {{"name", folder}}));

  json answer = {{"name", name},           {"folder", folder},       {"there", place == PackagePlace::taken},
                 {"installed", nullptr},  // what the host has installed is the host's
                 {"files", json::array()}, {"addons", json::array()}};
  if (!sent.empty()) {
    std::vector<std::string> chosen;
    for (const auto& [at, rel] : sent) chosen.push_back(at);
    json needs = needs_of(chosen);
    argv.insert(argv.end(), {"--hub", root.string()});
    if (dry) argv.push_back("--dry-run");
    else if (!license.empty()) argv.insert(argv.end(), {"--license", license});
    argv.push_back("--json");
    const auto r = make_package(argv, needs, root.string());
    const json out = r.ok() ? json::parse(r.stdout_text, nullptr, false) : json();
    if (!out.is_object()) return failed("make", r);
    if (!dry) {
      {
        std::lock_guard lock(made_folders_lock);
        made_folders.insert(canonical_or_normal(root / folder));
      }
      return respond(200, "application/json",
                     json{{"name", name},
                          {"version", out.value("version", "")},
                          {"folder", folder},
                          {"hub", hub_name},
                          {"unpackaged", out.value("unpackaged", json::array())}}
                         .dump());
    }
    // the CLI's rows, their files as the page knows them
    const auto as_shown = [&](const json& file) {
      const auto at = file.is_string() ? sent.find(file.get<std::string>()) : sent.end();
      return at == sent.end() ? std::string() : shown(at->second);
    };
    for (json row : out.value("files", json::array())) {
      row["file"] = as_shown(row.value("file", json()));
      answer["files"].push_back(std::move(row));
    }
    for (json row : out.value("addons", json::array())) {
      json shown_files = json::array();
      for (const auto& file : row.value("files", json::array())) shown_files.push_back(as_shown(file));
      row["files"] = std::move(shown_files);
      answer["addons"].push_back(std::move(row));
    }
    for (json& need : needs)
      for (json& file : need["files"]) file = as_shown(file);
    answer["needs"] = std::move(needs);
    answer["unpackaged"] = out.value("unpackaged", json::array());
  }
  for (const std::string& rel : held)
    answer["files"].push_back({{"file", shown(rel)},
                               {"kind", nullptr},
                               {"label", nullptr},
                               {"by", nullptr},
                               {"why", say("simplicial.msg.needs-permission").what()}});
  return respond(200, "application/json", answer.dump());
}

ix::HttpResponsePtr package_route(const std::string& path, const ix::HttpRequestPtr& request, const std::string& cli) {
  if (path == "/__paperboat/package/install" && request->method == "GET") {
    const std::string id = query(request->uri, "id");
    if (id.empty() || id.size() > 9 || id.find_first_not_of("0123456789") != std::string::npos)
      return refuse(400, say("simplicial.msg.request", {{"why", "which install? ?id="}}));
    std::lock_guard lock(package_jobs_lock);
    const auto it = package_jobs.find(std::stoi(id));
    if (it == package_jobs.end()) return refuse(404, say("simplicial.msg.request", {{"why", "no such install"}}));
    return respond(200, "application/json", job_json(it->second).dump());
  }
  if (request->method != "POST" || !from_page(request))
    return refuse(405, say("simplicial.msg.post-from-page", {{"what", ""}}));
  std::error_code ec;
  const auto workspace = [] {  // the folder or hub the page works in: {root, hub (its folder when it is a hub's)}
    std::lock_guard lock(workspace_lock);
    const json w = current_workspace;
    const std::string root = w.is_object() ? w.value("root", "") : "";
    return std::pair{fs::path(root), w.is_object() && w.value("kind", "") == "hub" ? root : std::string()};
  };
  // a made package's folder, or where a .pbpkg goes: typed by the user (~ is home), never an option
  const auto folder = [](const std::string& typed) -> std::optional<fs::path> {
    if (typed.empty() || typed.front() == '-' || typed.size() > 4096) return std::nullopt;
    const fs::path p = workspace::typed(typed);
    return p.is_absolute() ? std::optional(p.lexically_normal()) : std::nullopt;
  };
  // a folder this server's make wrote, still a package's: its canonical path, which the CLI is given; else none
  const auto made = [&](const std::optional<fs::path>& p) -> std::optional<fs::path> {
    if (!p) return std::nullopt;
    const fs::path key = canonical_or_normal(*p);
    std::lock_guard lock(made_folders_lock);
    return made_folders.contains(key) && fs::is_regular_file(key / "paperboat-package.toml", ec) ? std::optional(key)
                                                                                                 : std::nullopt;
  };
  const auto cli_said = [&](const ProcessResult& r) {
    return refuse(502, say("simplicial.msg.paperboat-said",
                           {{"why", why_refused(cli, json::parse(r.stdout_text, nullptr, false), r.stderr_text)}}));
  };
  if (path == "/__paperboat/package/make") {
    // {name, files: [paths in the folder or hub], dry?, to? (the folder it goes in; none in a hub: its packages/), license?}
    // A dry run also says `installed`: the package named so that you have already (`package list`'s row), or null. Both
    // say `needs`, the toolkits its .pss files name: [{kind, name, range, files}].
    const json b = json::parse(request->body, nullptr, false);
    if (!b.is_object()) return refuse(400, say("simplicial.msg.request", {{"why", "a JSON object"}}));
    const std::string name = b.value("name", ""), license = b.value("license", ""), to = b.value("to", "");
    const bool dry = b.value("dry", false);
    static const std::regex kName("[a-z0-9][a-z0-9-]{0,63}"), kLicense("[A-Za-z0-9(][A-Za-z0-9.+() -]{0,127}");
    if (!std::regex_match(name, kName)) return refuse(400, say("simplicial.msg.package-name"));
    if (!license.empty() && !std::regex_match(license, kLicense)) return refuse(400, say("simplicial.msg.licence"));
    const auto [root, hub] = workspace();
    const json files = b.value("files", json::array());
    if (root.empty() || !files.is_array() || files.empty() || files.size() > 500)
      return refuse(400, say("simplicial.msg.request", {{"why", "which files of the folder?"}}));
    std::vector<std::string> argv = {cli, "package", "make", name}, chosen;
    for (const auto& f : files) {
      const auto at = f.is_string() ? hubs::inside(root, f.get<std::string>()) : std::nullopt;
      if (!at || !fs::is_regular_file(*at, ec))
        return refuse(400,
                      say("simplicial.msg.not-in-folder", {{"path", f.is_string() ? f.get<std::string>() : f.dump()}}));
      argv.push_back(at->string());
      chosen.push_back(at->string());
    }
    if (dry) argv.push_back("--dry-run");
    if (!to.empty()) {
      const auto out = folder(to);
      if (!out) return refuse(400, say("simplicial.msg.request", {{"why", "where: a folder's full path"}}));
      argv.insert(argv.end(), {"--to", out->string()});
    } else if (!hub.empty()) {
      argv.insert(argv.end(), {"--hub", hub});
    } else if (!dry) {
      return refuse(400, say("simplicial.msg.request", {{"why", "where: the folder to make it in"}}));
    }
    if (!dry && !license.empty()) argv.insert(argv.end(), {"--license", license});
    argv.push_back("--json");
    json needs = needs_of(chosen);
    const auto r = make_package(argv, needs);
    json out = r.ok() ? json::parse(r.stdout_text, nullptr, false) : json();
    if (!out.is_object()) return cli_said(r);
    out["needs"] = std::move(needs);
    if (out.contains("folder") &&
        out["folder"].is_string()) {  // as the user would type it: no `./`, no trailing slash (#356)
      fs::path at = fs::path(out["folder"].get<std::string>()).lexically_normal();
      if (!at.has_filename() && at.has_parent_path()) at = at.parent_path();
      out["folder"] = at.string();
    }
    if (!dry && out.contains("folder") && out["folder"].is_string()) {
      std::lock_guard lock(made_folders_lock);
      made_folders.insert(canonical_or_normal(out["folder"].get<std::string>()));
    }
    return respond(200, "application/json", out.dump());
  }
  if (path == "/__paperboat/package/pack") {  // Save as .pbpkg…: {folder (the made package), to}
    const json b = json::parse(request->body, nullptr, false);
    const auto from = made(b.is_object() ? folder(b.value("folder", "")) : std::nullopt),
               to = b.is_object() ? folder(b.value("to", "")) : std::nullopt;
    if (!from || !to)
      return refuse(400, say("simplicial.msg.request", {{"why", "which package made here, and where to?"}}));
    const auto r = ProcessRunner::run_sync({cli, "package", "pack", from->string(), "--to", to->string()}, {}, {},
                                           std::chrono::seconds(120));
    return r.ok() ? respond(200, "text/plain", r.stdout_text) : cli_said(r);
  }
  if (path == "/__paperboat/package/install" &&
      !query(request->uri, "from").empty()) {  // a package just made: from its folder
    const auto from = made(folder(query(request->uri, "from")));
    if (!from) return refuse(400, say("simplicial.msg.not-made-here"));
    const auto [root, hub] = workspace();
    const bool in_hub =
        !hub.empty() && from->string().starts_with((canonical_or_normal(hub) / "packages").string() + "/");
    return respond(202, "application/json",
                   json{{"id", start_package_install(cli, from->string(), "", in_hub ? hub : "")}}.dump());
  }
  if (path == "/__paperboat/package/plan") {  // the offer to install an example's package: what it adds (paperboat#296)
    const json r = hubs::package_plan(cli, query(request->uri, "package"), query(request->uri, "version"),
                                      query(request->uri, "reopen") == "1");
    return r.contains("error")
               ? refuse(502, say("simplicial.msg.paperboat-said", {{"why", r["error"].get<std::string>()}}))
               : respond(200, "application/json", r.dump());
  }
  if (path == "/__paperboat/package/check") {
    const json needs = json::parse(request->body, nullptr, false);
    if (!needs.is_array()) return refuse(400, say("simplicial.msg.request", {{"why", "the needs: a JSON array"}}));
    const auto r = ProcessRunner::run_sync({cli, "package", "check", "--needs", needs.dump(), "--json"}, {}, {},
                                           std::chrono::seconds(60));
    const json rows = r.ok() ? json::parse(r.stdout_text, nullptr, false) : json();
    if (rows.is_array()) return respond(200, "application/json", rows.dump());
    return cli_said(r);
  }
  const std::string name = query(request->uri, "package"), version = query(request->uri, "version");
  const auto word = [](const std::string& w, const char* also) {
    return !w.empty() && w.front() != '-' && std::all_of(w.begin(), w.end(), [&](char c) {
      return std::isalnum(static_cast<unsigned char>(c)) || std::strchr(also, c);
    });
  };
  if (!word(name, "-_") || !word(version, ".-+"))
    return refuse(400, say("simplicial.msg.request", {{"why", "which package, at which version?"}}));
  // with a hub of yours open the package is listed in it too (an example's is never written)
  const auto [root, hub] = workspace();
  const bool lists = !hub.empty() && !examples::inside(root) && lists_in_hubs(StationManager::paperboat_version());
  const bool reopen = query(request->uri, "reopen") == "1";
  return respond(202, "application/json",
                 json{{"id", start_package_install(cli, name, version, lists ? hub : "", reopen)}}.dump());
}

}  // namespace paperboat::core::web
