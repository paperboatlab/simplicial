// StationManager, finding a station, its kind and manifest; running, stopping and restarting it.

#include "common.hpp"

#include <atomic>

namespace paperboat::core {

using namespace station_manager_detail;

namespace {

// A station's JSON line that a headless run writing its results file still prints: how the run ended, and a warning
// or an error of its own. Every other message (each sample, each state) is in the file.
bool is_attention(std::string_view line) {
  const auto m = nlohmann::json::parse(line, nullptr, false);
  if (!m.is_object()) return true;  // not a message: said as it is
  const std::string type = m.value("type", "");
  if (type == "run.finished") return true;
  if (type != "log") return false;
  const std::string level = m.value("level", "");
  return level == "warn" || level == "error";
}

// An error of the run itself: a script reading the headless run's stdout gets what the run did there, and the error on
// stderr.
bool is_run_error(std::string_view line) {
  const auto m = nlohmann::json::parse(line, nullptr, false);
  return m.is_object() && m.value("type", "") == "log" && m.value("level", "") == "error";
}

bool same_digest(std::string_view a, std::string_view b) {
  return !a.empty() && a.size() == b.size() &&
         std::equal(a.begin(), a.end(), b.begin(),
                    [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

// The digest the page server's start pinned this one to: read once, and not handed on to what this start runs.
std::string take_package_pin() {
  std::string selected;
  if (const char* pinned = std::getenv("PAPERBOAT_START_PACKAGE_SHA256"); pinned && *pinned) selected = pinned;
#if defined(_WIN32)
  _putenv_s("PAPERBOAT_START_PACKAGE_SHA256", "");
#else
  unsetenv("PAPERBOAT_START_PACKAGE_SHA256");
#endif
  return selected;
}

}  // namespace

StationKind StationManager::detect_station_kind(const fs::path& path) {
  if (fs::is_regular_file(path)) {
    if (path.filename() == "server.py") return StationKind::Python;
    if (path.filename() == "CMakeLists.txt") return StationKind::Cpp;
  }
  if (fs::is_directory(path)) {
    if (fs::is_regular_file(path / "server.py")) return StationKind::Python;
    if (fs::is_regular_file(path / "server.jl")) return StationKind::Julia;
    if (fs::is_regular_file(path / "CMakeLists.txt")) return StationKind::Cpp;

    const auto btoml = path / "station.toml";
    if (fs::is_regular_file(btoml)) {
      try {
        auto tbl = toml::parse_file(btoml.string());
        std::string lang = tbl["station"]["language"].value_or(tbl["language"].value_or(""));
        if (lang == "python") return StationKind::Python;
        if (lang == "cpp") return StationKind::Cpp;
        if (lang == "julia") return StationKind::Julia;
        std::string eng = tbl["station"]["engine"].value_or(tbl["engine"].value_or(""));
        if (eng.find("python") != std::string::npos) return StationKind::Python;
        if (eng.find("cpp") != std::string::npos) return StationKind::Cpp;
      } catch (...) {
      }
    }
  }
  return StationKind::Unknown;
}

fs::path StationManager::user_stations_dir() {
  if (const fs::path home = platform::home_dir(); !home.empty()) {
    return home / ".paperboat" / "stations";
  }
  return fs::temp_directory_path() / "paperboat" / "stations";
}

namespace {
// `path` whole and ending in the folder's name, which is what the station is called while it starts: `lab/` and `lab/.`
// (a flow's station beside it) end in none, and `..` says another.
fs::path ending_in_its_name(const fs::path& path) {
  fs::path at = fs::absolute(path);
  while ((at.filename().empty() || at.filename() == ".") && at.has_relative_path()) at = at.parent_path();
  return at.filename() == ".." ? fs::weakly_canonical(at) : at;
}
}  // namespace

fs::path StationManager::resolve_station_dir(const fs::path& path_or_domain) {
  auto is_valid_station_dir = [](const fs::path& p) {
    return fs::is_directory(p) &&
           (fs::is_regular_file(p / "descriptor.toml") || fs::is_regular_file(p / "station.toml") ||
            fs::is_regular_file(p / "server.py") || fs::is_regular_file(p / "CMakeLists.txt"));
  };

  if (path_or_domain.empty() || path_or_domain == ".") {
    return fs::current_path();
  }

  const fs::path p_check = fix_pkk_typo(path_or_domain);

  // Absolute: callers run tools from other folders (the packer runs in the repo root).
  if (fs::exists(p_check)) {
    if (is_valid_station_dir(p_check) || fs::is_regular_file(p_check)) return ending_in_its_name(p_check);
  }

  // The user's installed stations, a sibling folder, an installed toolkit's examples. Paperboat's examples are
  // paths: `paperboat example open` opens one where it is, `example copy` into the user's folder (paperboat#75).
  const fs::path root = toolkit::find_repo_root();
  const std::string name = p_check.string();
  const fs::path ub_dir = user_stations_dir();

  if (name == "scratchpad") {
    if (!root.empty() && fs::is_directory(root / "engine" / "scratchpad")) {
      return root / "engine" / "scratchpad";
    }
    if (const fs::path wb = scratchpad_binary(root); !wb.empty()) {
      return wb;
    }
  }

  // The user's installed stations by their station's name (of several, hubs::take_installed's), else the folder so
  // called.
  if (const fs::path at = hubs::take_installed(name); !at.empty()) return at;
  for (const fs::path& c : {ub_dir / name, fs::current_path().parent_path() / name}) {
    if (is_valid_station_dir(c)) return c;
  }
  // One whose station.toml is refused has no name to be found by: a folder <name>-<version> still is, so that what
  // runs it says why.
  std::error_code ec;
  for (const auto& entry : fs::directory_iterator(ub_dir, ec)) {
    const std::string folder = entry.path().filename().string();
    if (folder.starts_with(name + "-") && folder.size() > name.size() + 1 &&
        folder.find_first_not_of("0123456789.", name.size() + 1) == std::string::npos &&
        is_valid_station_dir(entry.path()))
      return entry.path();
  }

  // An installed toolkit's examples (toolkit_examples): `ocv-01`, `ocv-1` and the full name find the same folder.
  std::string prefix = name;
  if (const auto dash = prefix.rfind('-'); dash != std::string::npos && dash + 2 == prefix.size() &&
                                           std::isdigit(static_cast<unsigned char>(prefix.back()))) {
    prefix.insert(dash + 1, "0");
  }
  for (const auto& dir : toolkit_examples(root)) {
    const std::string fn = dir.filename().string();
    if ((fn == prefix || fn.starts_with(prefix + "-") ||
         (fn.find(prefix) != std::string::npos && fn.find('-') != std::string::npos)) &&
        is_valid_station_dir(dir)) {
      return dir;
    }
  }

  return p_check;
}

std::vector<fs::path> StationManager::toolkit_examples(const fs::path& repo_root) {
  const fs::path root = repo_root.empty() ? toolkit::find_repo_root() : repo_root;
  std::vector<fs::path> out;
  if (root.empty()) return out;
  std::error_code ec;
  const auto add = [&](const fs::path& examples) {
    if (!fs::is_directory(examples, ec)) return;
    for (const auto& e : fs::directory_iterator(examples, ec)) {
      if (e.is_directory(ec) &&
          (fs::is_regular_file(e.path() / "station.toml", ec) || fs::is_regular_file(e.path() / "descriptor.toml", ec)))
        out.push_back(e.path());
    }
  };
  for (const auto& t : fs::directory_iterator(toolkit::toolkits_dir(root), ec)) add(t.path() / "examples");
  for (const auto& repo : fs::directory_iterator(root.parent_path(), ec)) {
    const std::string n = repo.path().filename().string();
    if (n.starts_with("simplicial-toolkit-") || n.starts_with("paperboat-toolkit-"))
      add(repo.path() / "examples");  // the old name: checkouts made before the rename
  }
  std::ranges::sort(out);
  return out;
}

int StationManager::run_station(const fs::path& path_or_domain, const StationRunOptions& opts) {
  fs::path target = fix_pkk_typo(path_or_domain.empty() ? fs::current_path() : path_or_domain);

  // If target does not exist as-is, check if matching archive (.pst / .paperboat-pkg) exists locally
  if (!fs::exists(target)) {
    std::string stem = target.filename().string();
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(fs::current_path(), ec)) {
      if (entry.is_regular_file()) {
        std::string fn = entry.path().filename().string();
        if ((fn == stem + ".pst" || fn == stem + ".paperboat-pkg" || fn.starts_with(stem + "-")) &&
            (fn.ends_with(".pst") || fn.ends_with(".paperboat-pkg"))) {
          target = entry.path();
          break;
        }
      }
    }
  }

  // Refused before its start record (below) is written: on a port asked for (the page server's start, a page waiting
  // on it), a failed record says why, kept a minute as any failed start's, so the page shows it instead of "retrying"
  // (QA B3). Then as any refusal: `error: …` on stderr, 1.
  const auto refused = [&](const std::string& message) {
    std::cerr << "error: " << message << '\n';
    if (opts.port > 0) {
      // a folder (an unpacked package's too, `lab-0.1.0`) is named whole; a file without its ending
      std::error_code de;
      const fs::path named = fs::is_directory(target, de) ? target.filename() : target.stem();
      StartingStation r{.name = named.string(),
                        .dir = target,
                        .port = opts.port,
                        .pid = platform::current_pid(),
                        .state = "failed",
                        .stage = "prepare",
                        .started_at_ms = 0,
                        .updated_at_ms = 0,
                        .error = message};
      write_start_record(r);
    }
    return 1;
  };

  // If target is an archive (.pst or .paperboat-pkg or .pkk), unpack it first to user_stations_dir
  const fs::path from_package = is_package(target) ? fs::absolute(target) : fs::path{};
  const std::string selected_sha256 = from_package.empty() ? std::string{} : take_package_pin();
  const std::string package_stem = from_package.empty() ? std::string{} : target.stem().string();
  // Every package of one file name shares `unpack-<stem>.lock` while choosing and unpacking its folder until its
  // station serves (#655). When another export already uses `udir/<stem>`, this export unpacks into its own
  // `udir/<stem>-<sha12>` folder so a running host never has its files replaced underneath it (#657).
  std::optional<RuntimeLock> folder, chosen_lock;
  std::string package_sha256;
  if (!from_package.empty()) {
    folder.emplace("unpack-" + package_stem + ".lock");
    const auto packages = hubs::stations({target});
    const std::string archive_sha256 = packages.size() == 1 ? packages.front().sha256 : std::string{};
    if (!selected_sha256.empty() && !archive_sha256.empty() && !same_digest(selected_sha256, archive_sha256))
      return refused("the selected package changed before it started; choose the current package again");
    fs::path udir = user_stations_dir();
    std::error_code ec;
    fs::create_directories(udir, ec);
    const fs::path base = udir / package_stem;
    const fs::path by_digest =
        archive_sha256.size() >= 12 ? udir / (package_stem + "-" + archive_sha256.substr(0, 12)) : fs::path{};
    const std::string base_sha = unpacked_digest(base);
    const std::string digest_sha = by_digest.empty() ? std::string{} : unpacked_digest(by_digest);
    fs::path dest = base;
    if (!by_digest.empty() && same_digest(digest_sha, archive_sha256)) {
      dest = by_digest;
    } else if (!by_digest.empty() && !base_sha.empty() && !same_digest(base_sha, archive_sha256) && in_use(base)) {
      dest = by_digest;
    }
    if (dest != base) chosen_lock.emplace("unpack-" + dest.filename().string() + ".lock");
    const std::string chosen_sha = dest == base ? base_sha : digest_sha;
    const bool keep_running = !archive_sha256.empty() && same_digest(chosen_sha, archive_sha256) && in_use(dest);
    if (keep_running) {
      if (const auto why = fmu_refusal(dest, from_package); !why.empty()) return refused(why);
      const auto check_res = check_station(dest, /*fast=*/true);
      if (!check_res.ok) {
        std::string why;
        for (std::size_t i = 0; i < check_res.errors.size(); ++i) why += (i ? "; " : "") + check_res.errors[i];
        return refused(why);
      }
      target = dest;
    } else {
      std::cout << "==> Unpacking package " << target.filename().string() << " to " << dest.string() << "…\n";
      auto unpack_res = unpack_station(
          target, dest, /*verify=*/true,
          [](int files, int total, uint64_t bytes) {
            std::cout << "\r    " << files << "/" << total << " files, " << bytes / (1 << 20) << " MiB"
                      << (files == total ? "\n" : "") << std::flush;
          },
          /*own=*/true);
      if (!unpack_res.ok && unpack_res.errors.size() == 1 && unpack_res.errors.front().starts_with("It runs an FMU"))
        return refused(unpack_res.errors.front());  // fmu_refusal, naming the package
      if (!unpack_res.ok) {
        // what the check found says it all: the package itself unpacked
        std::string why = unpack_res.unverified ? "" : "failed to unpack package: ";
        for (std::size_t i = 0; i < unpack_res.errors.size(); ++i) why += (i ? "; " : "") + unpack_res.errors[i];
        return refused(why);
      }
      target = unpack_res.destination_dir;
    }
    package_sha256 = unpacked_digest(target);
    if (package_sha256.empty()) return refused("could not verify the extracted package digest");
    if (!selected_sha256.empty() && !same_digest(selected_sha256, package_sha256))
      return refused("the selected package changed before it started; choose the current package again");
    // the versions before this one that an earlier start unpacked and nothing uses go (#858); a .pst brings one back
    for (const fs::path& old : remove_older_versions(target))
      std::cout << "==> Removed an older version that no station runs: " << old.string() << std::endl;
  }

  const fs::path dir = resolve_station_dir(target);
  // a start by the folder, or the name, of an unpacked package has that export's host too (#656)
  if (from_package.empty()) package_sha256 = unpacked_digest(dir);
  if (fs::is_directory(dir)) platform::keep_tools_out_of(dir);
  if (!from_package.empty()) platform::keep_tools_out_of_hub_at(from_package.parent_path());
  const fs::path wb_bin = scratchpad_binary(toolkit::find_repo_root(dir));
  std::error_code wb_ec;
  const bool is_prebuilt_wb = !wb_bin.empty() && fs::is_regular_file(dir, wb_ec) && fs::equivalent(dir, wb_bin, wb_ec);
  if (!is_prebuilt_wb && !fs::is_directory(dir)) return refused("directory not found: " + path_or_domain.string());

  const StationKind kind = is_prebuilt_wb ? StationKind::Cpp : detect_station_kind(dir);
  if (kind == StationKind::Unknown)
    return refused("cannot detect station type (neither CMakeLists.txt nor server.py found) in " + dir.string());

  if (!opts.record.empty()) {
    std::error_code ec;
    std::filesystem::create_directories(opts.record, ec);
    if (ec) {
      std::cerr << "error: cannot create record directory " << opts.record << ": " << ec.message() << '\n';
      return 1;
    }
  }

  // Determine port
  int port = opts.port;
  std::string manifest_error;
  StationManifest manifest = is_prebuilt_wb ? StationManifest{} : load_manifest(dir, &manifest_error);
  if (manifest.unknown_entry) return refused(manifest_error);
  if (port <= 0) {
    if (manifest.has_manifest && manifest.port > 0) {
      port = manifest.port;
    } else if (!is_prebuilt_wb) {
      const auto desc = dir / "descriptor.toml";
      if (fs::is_regular_file(desc)) {
        try {
          auto tbl = toml::parse_file(desc.string());
          if (auto p = tbl["port"].value<int>()) port = *p;
        } catch (...) {
        }
      }
    }
    if (port <= 0) port = 51301;
  }

  // Nobody asked for this start (a flow was opened): refused, before anything is stopped or built, unless the station
  // is one that starts by itself (by_itself.cpp). One a person asked for is remembered as it is now, before its build.
  // Asked again right before anything of the station's runs: it may have been edited since.
  const auto may_run = [&] { return !opts.by_itself || is_prebuilt_wb || starts_by_itself(dir); };
  if (!may_run()) return refused(kStationWaits);
  if (!is_prebuilt_wb && !opts.by_itself) remember_start(dir);

  // The port is freed if it is taken (below). A headless run listens on none, and leaves what is on it, a window's
  // scratchpad too (#618). Not a Python or Julia station's: a paperboatd before 0.15 has one runtime for a folder, so
  // the run would get the modules the station there imported, as they were before an edit, and share their state
  // (paperboat#917).
  const bool takes_port = !opts.run || kind == StationKind::Python || kind == StationKind::Julia;
  const bool port_in_use = (takes_port || opts.port > 0) && is_port_listening(port);
  const std::string domain_name =
      is_prebuilt_wb ? "scratchpad" : (!package_stem.empty() ? package_stem : dir.filename().string());
  // Flushed per line: when stdout is a pipe (the console, a log file) lines still come live.
  std::string last_error;  // the station's last `error: …` line: why it stopped, for the window waiting on it
  // A headless run that writes its results file (`run <flow.psf> --results`) has every sample and message in it: the
  // station's JSON lines are not echoed (only a warning or an error of the run's), so stdout says what ran and where
  // the file is, not one line per sample; --verbose prints them all.
  const bool results_file = opts.run && !opts.results.empty() && !opts.verbose;
  auto log_cb = [domain_name, results_file, &last_error](std::string_view stream, std::string_view line) {
    const bool json_line = results_file && stream != "stderr" && line.starts_with('{');
    if (json_line && !is_attention(line)) return;
    (stream == "stderr" || (json_line && is_run_error(line)) ? std::cerr : std::cout)
        << "[" << domain_name << "] " << line << std::endl;
    if (line.starts_with("error: ")) last_error = line.substr(7);
  };
  // The headless run is over: where its results are, when it wrote them, whether it ended well or failed (a failed
  // run's file, with its log and what made it, is the one worth finding). A file from an earlier run, left as it was,
  // is not this run's: the file's time says.
  const auto results_time = [&]() -> std::optional<fs::file_time_type> {
    std::error_code ec;
    if (!fs::is_regular_file(opts.results, ec)) return std::nullopt;
    const auto time = fs::last_write_time(opts.results, ec);
    return ec ? std::nullopt : std::optional(time);
  };
  const auto results_before = results_file ? results_time() : std::nullopt;
  const auto say_results = [&] {
    if (!results_file) return;
    const auto now = results_time();
    std::error_code ec;
    if (now && now != results_before)
      std::cout << "results: " << fs::absolute(opts.results, ec).lexically_normal().string() << std::endl;
  };
  const auto ended = [&](int code) {
    say_results();
    return code;
  };

  // Where this start is, for `paperboat status` (pb#332): each stage as it begins, gone when this
  // process ends (the station has registered as running long before), a failure kept a minute.
  const bool building = kind == StationKind::Cpp && opts.build;
  StartingStation start{.name = domain_name,
                        .dir = dir,
                        // a headless run listens on no port: leave another station's port records alone, unless
                        // --port named a free port of its own
                        .port = takes_port || (opts.port > 0 && !port_in_use) ? port : 0,
                        .pid = platform::current_pid(),
                        .state = building ? "building" : "starting",
                        .stage = "prepare",
                        .started_at_ms = 0,
                        .updated_at_ms = 0,
                        .error = {},
                        .package_path = from_package,
                        .package_sha256 = package_sha256};
  write_start_record(start);
  struct Forget {
    int pid;
    bool keep = false;
    ~Forget() {
      if (!keep) remove_start_record(pid);
    }
  } forget{start.pid};
  const auto now_at = [&](std::string_view state, std::string_view stage) {
    start.state = state;
    start.stage = stage;
    write_start_record(start);
  };
  // `said`: it is printed already (a station's own line by log_cb, with its name before it): not a second time
  const auto failed = [&](const std::string& message, bool said = false) {
    if (!said && !message.starts_with("build failed"))
      std::cerr << "error: " << message << '\n';  // a build failure printed its whole output already
    start.state = "failed";
    start.error = message;
    write_start_record(start);
    forget.keep = true;
    return 1;
  };

  // Free port if already listening. Not for a window's start: it was given its port as a free one, so what listens there
  // by now is somebody else's and stays, and the window starts again on another (port_taken).
  const bool windows = std::getenv(kWindowStartEnv) != nullptr;
  const std::string taken = "port " + std::to_string(port) + " is in use by another program";
  if (takes_port && port_in_use) {
    if (!windows) std::cout << "[notice] port " << port << " is in use, stopping the station on it…\n";
    if (windows || !free_port(port, 2000)) {
      std::cerr << "error: " << taken << (windows ? "\n" : ": choose another with --port\n");
      start.port_taken = windows;
      return failed(taken, true);  // the window waiting on it says so
    }
  }

  // One run of the station's process, and whether it came up in it: a thread looks for it listening on its port, which
  // was free before. A station that came up and later exits non-zero didn't fail to start, whatever `error:` line it
  // printed on the way (#101).
  bool came_up = false;
  const auto run_once = [&](const std::vector<std::string>& args, const fs::path& cwd,
                            const std::vector<std::pair<std::string, std::string>>& env) {
    last_error.clear();
    std::atomic<bool> up = false, over = false;
    std::stop_source stop;
    std::thread watch([&] {
      while (!over && !up) {
        if (start.port > 0 && is_port_listening(start.port)) {
          up = true;
          chosen_lock.reset();
          folder.reset();
        } else {
          std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
      }
      // It holds its own entry in the list of what runs (serve.cpp). A station host built with an older Simplicial
      // doesn't: once it has had a moment to, this process says it for it, under the name the station would give.
      for (int i = 0; up && !over && i < 40 && recorded_pid(start.port) == 0; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
      if (up && !over && recorded_pid(start.port) == 0) {
        RunningStation host;
        host.port = start.port;
        host.pid = find_pid_by_port(start.port);
        host.engine = manifest.name.empty() ? domain_name : manifest.name;
        host.domain = domain_name;
        host.cwd = host.station_dir = dir;
        host.ws_url = ws_url(start.port);
        register_running_station(host);
      } else if (up && !over) {
        unregister_running_station(start.port);  // the station's own entry stands; ours is not said again
      }
      // A package's station that a newer export took the place of, or a window's folder station that a start after a
      // change did: ended when no window is on it any more (#657). A run from the command line has none, and ends by
      // itself; a person's own `start` of a folder stays.
      auto used = std::chrono::steady_clock::now(), next = used + opts.unused / 12;
      while (!over && !opts.run && (!start.package_path.empty() || windows)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        const auto now = std::chrono::steady_clock::now();
        if (now < next) continue;
        next = now + opts.unused / 12;
        if (!superseded(start) || has_clients(port)) used = now;
        if (now - used < opts.unused) continue;
        const fs::path what = start.package_path.empty() ? start.dir : start.package_path;
        std::cout << "a newer " << what.filename().string() << " is running: stopping this one" << std::endl;
        stop.request_stop();
        return;
      }
    });
    auto with_start = env;
    if (start.port > 0) with_start.push_back(told_to_station(start));
    const int code = ProcessRunner::run_stream(args, cwd, with_start, log_cb, stop.get_token());
    over = true;
    watch.join();
    came_up = up;
    return code;
  };
  // The station ended: failed when it said why, else by its exit code. A window's that never came up and finds its port
  // no longer free lost it between the search and the start: failed, and said to be that (port_taken). One that says so
  // never came up, whatever listens there.
  const auto stopped = [&](int code) {
    if (code == 0 || (came_up && last_error != taken)) return ended(code);
    start.port_taken = windows && !port_free(port);
    if (last_error.empty() && !start.port_taken) return ended(code);
    say_results();
    return start.port_taken ? failed(taken, last_error == taken) : failed(last_error, true);
  };

  // A station that runs an FMU (Articula's FMU path) has no module, and no other way to run (articula#186)
  if (kind == StationKind::Cpp && !is_prebuilt_wb)
    if (const auto why = fmu_refusal(dir, from_package); !why.empty()) return failed(why);

  // The optional toolkits it declares (toolkit_requirements.toml, its descriptor's imports): one not installed
  // fails here, named, before a build fails on it in CMake's output, and the page offers to install it. A C++ station
  // whose module links them from Paperboat's build image (paperboat#392) needs none installed: it starts from its module.
  std::string native_why;  // why a C++ station runs natively, not from its module (native_reason): its page says so
  if (!is_prebuilt_wb) {
    fs::path root = toolkit::find_repo_root(dir);
    if (root.empty()) root = toolkit::find_repo_root();
    for (const auto& t : toolkit::list_toolkits(root, dir)) {
      if (t.required && !t.installed) start.missing.push_back(t.name);
    }
    if (kind == StationKind::Cpp) native_why = native_reason(dir, manifest);
    const bool from_image = kind == StationKind::Cpp && native_why.empty() && dir.filename() != "scratchpad";
    if (from_image) start.missing.clear();
    if (!start.missing.empty()) {
      std::string names, commands;
      for (const auto& n : start.missing) {
        names += (names.empty() ? "" : n == start.missing.back() ? " and " : ", ") + n;
        commands += (commands.empty() ? "" : "; ") + ("simplicial toolkit install " + n);
      }
      return failed("needs the " + names + " toolkit" + (start.missing.size() > 1 ? "s" : "") + ", not installed (" +
                    commands + ")");
    }
  }

  if (kind == StationKind::Cpp) {
    // A C++ station runs in Paperboat's station host from its module (paperboat#301): nothing is compiled here, and
    // only a missing or stale module needs the build image, which links the optional toolkits it needs (paperboat#392).
    // The engine's own scratchpad (a checkout's) stays native, and so does a station with a reason (native_reason): an
    // optional toolkit the build image doesn't carry. It gets that reason (kNativeEnv), says it in its hello, and the
    // run notch shows it.
    const bool native = is_prebuilt_wb || dir.filename() == "scratchpad" || !native_why.empty();
    std::vector<std::string> args;
    fs::path run_cwd = dir;
    std::string shown;
    const auto in_host = [&]() -> std::optional<std::string> {
      now_at("building", "module");
      if (!may_run()) return kStationWaits;  // the station's sources are about to be compiled
      auto host = host_command(dir, manifest, opts.build, [&](std::string_view line) { log_cb("stderr", line); });
      if (!host.error.empty()) return host.error;
      args = std::move(host.command);
      return std::nullopt;
    };
    if (native) {
      if (opts.build && !is_prebuilt_wb) {
        std::string err;
        double elapsed = 0.0;
        if (!ensure_built(dir, opts.clean, opts.verbose, &err, &elapsed,
                          [&](std::string_view stage) { now_at("building", stage); })) {
          std::cerr << "error: build failed: " << err << '\n';
          return failed("build failed: " + headline(err));
        }
        if (opts.time_metrics) {
          std::cout << "[timing] build completed in " << elapsed << " s\n";
        }
      }
      // Locate binary in the build folder (or use installed prebuilt scratchpad executable directly). --no-build with
      // nothing built here runs what the station folder's own build/ holds.
      fs::path build = is_prebuilt_wb ? fs::path{} : examples::build_dir(dir);
      if (!is_prebuilt_wb && !opts.build && !fs::exists(build / "CMakeCache.txt")) build = dir / "build";
      const fs::path named = manifest.run.empty() ? fs::path{} : run_path(dir, build, manifest.run);
      fs::path bin = is_prebuilt_wb ? wb_bin
                                    : (manifest.has_manifest && !manifest.run.empty() && fs::is_regular_file(named)
                                           ? named
                                           : built_binary(build));
      if (bin.empty() && dir.filename() == "scratchpad") {
        const fs::path root = toolkit::find_repo_root(dir);
        if (!root.empty()) bin = scratchpad_binary(root);
      }
      if (bin.empty())
        return failed("compiled binary not found in " + (is_prebuilt_wb ? dir / "build" : build).string());
      run_cwd = is_prebuilt_wb ? dir.parent_path() : dir;
      args = {bin.string()};
      shown = bin.filename().string();
    } else {
      if (const auto why = in_host()) return failed(*why);
      shown = "paperboat-station";
    }
    const auto with_options = [&] {
      args.insert(args.end(), {"--port", std::to_string(port)});
      if (opts.run) args.emplace_back("--run");
      if (!opts.psf_file.empty()) {
        args.emplace_back("--psf");
        args.emplace_back(opts.psf_file);
      }
      append_vars(args, opts);
    };
    with_options();

    std::cout << "simplicial running " << shown << " on " << ws_url(port) << std::endl;
    // Say we supervise: the station asks to be started again when it is rebuilt, instead of
    // spawning a replacement that our kill-on-close job would take down with us.
    std::vector<std::pair<std::string, std::string>> env = run_env(manifest, opts);
    env.emplace_back(core::kSupervisedEnv, "1");
    // who it is, the same through every start of this loop: a restart asked for keeps it, so its pages carry on (#395)
    env.emplace_back(core::kServerIdEnv, core::fresh_server_id());
    if (native && !native_why.empty()) {
      env.emplace_back(core::kNativeEnv, native_why);
      std::cout << native_why << std::endl;
    }
    now_at("starting", "waiting");
    for (;;) {
      if (!may_run()) return failed(kStationWaits);
      const int code = run_once(args, run_cwd, env);
      if (code != core::kRestartExit) return stopped(code);
      std::cout << "restarting " << shown << "…" << std::endl;
      if (!native) {  // its module again: built now if it went stale meanwhile
        remember_start(dir);  // a restart is a person's own
        if (const auto why = in_host()) return failed(*why);
        with_options();
        now_at("starting", "waiting");
      }
    }
  } else {
    // A Julia or Python station: the engine serves it, the domain code runs in a runtime from
    // paperboatd (remote.cpp). `run` names the domain file, loaded there.
    if (manifest.run.empty() || !fs::is_regular_file(dir / manifest.run))
      return failed("the domain file (station.toml `run`) is missing in " + dir.string());
    std::vector<std::string> args = remote_command(dir);
    args.insert(args.end(), {"--port", std::to_string(port)});
    if (opts.run) args.emplace_back("--run");
    if (!opts.psf_file.empty()) {
      args.emplace_back("--psf");
      args.emplace_back(opts.psf_file);
    }
    append_vars(args, opts);
    std::vector<std::pair<std::string, std::string>> env = run_env(manifest, opts);
    env.emplace_back(core::kSupervisedEnv, "1");
    env.emplace_back(core::kServerIdEnv, core::fresh_server_id());  // the same through its restarts, as above
    env.emplace_back(core::kStartEnv, opts.by_itself ? "by-itself" : "asked");  // remote.cpp, as it loads the code
    std::cout << "simplicial running " << manifest.run << " (" << manifest.language << ") on " << ws_url(port)
              << std::endl;
    now_at("starting", "runtime:" + manifest.language);
    for (;;) {
      if (!may_run()) return failed(kStationWaits);
      const int code = run_once(args, dir, env);
      // a runtime paperboatd can't give (no backend, a broken podman): said, not waited on forever (a stop says nothing)
      if (code != core::kRestartExit) return stopped(code);
      std::cout << "restarting " << manifest.run << "…" << std::endl;
      remember_start(dir);
    }
  }
}

bool StationManager::stop_station(const std::string& target, bool all) {
  auto list = list_running_stations();
  // A port something listens on is said for what it is, with no station listed too.
  if (list.empty() && (all || !is_port_listening(std::atoi(target.c_str())))) {
    std::cout << "No stations running.\n";
    return true;
  }

  bool any_stopped = false, held = false;
  for (const auto& b : list) {
    bool match = all;
    if (!all) {
      if (std::to_string(b.port) == target) match = true;
      else if (b.domain == target || b.engine == target || b.executable.find(target) != std::string::npos) match = true;
    }

    if (match) {
      std::cout << "Stopping station on port " << b.port << " (PID " << b.pid << ")…\n";
      if (!free_port(b.port, 2000)) {
        std::cerr << "error: port " << b.port << " is held by another program, not this station: left alone\n";
        held = true;
      }
      unregister_running_station(b.port);
      any_stopped = true;
    }
  }

  if (!all && !any_stopped) {
    // Try stopping as port directly even if not listed in registry
    try {
      int p = std::stoi(target);
      if (p > 0 && is_port_listening(p)) {
        std::cout << "Stopping process on port " << p << "…\n";
        if (free_port(p, 2000)) return true;
        std::cerr << "error: port " << p << " is held by another program, not a station of Paperboat's\n";
        return false;
      }
    } catch (...) {
    }
    std::cerr << "error: no running station matched \"" << target << "\"\n";
    return false;
  }

  return !held;
}

bool StationManager::restart_station(const std::string& target, const StationRunOptions& opts) {
  auto list = list_running_stations();
  RunningStation match;
  bool found = false;

  for (const auto& b : list) {
    if (std::to_string(b.port) == target || b.domain == target || b.executable.find(target) != std::string::npos) {
      match = b;
      found = true;
      break;
    }
  }

  fs::path station_dir;
  int port = 0;
  if (found) {
    station_dir = match.station_dir.empty()
                      ? (match.domain == "scratchpad" ? resolve_station_dir("scratchpad") : match.cwd)
                      : match.station_dir;
    port = match.port;
    std::cout << "Stopping station on port " << match.port << "…\n";
    free_port(match.port, 2000);
    unregister_running_station(match.port);
  } else {
    station_dir = resolve_station_dir(target);
    try {
      port = std::stoi(target);
    } catch (...) {
    }
  }

  std::error_code ec;
  const fs::path wb_bin = scratchpad_binary(toolkit::find_repo_root());
  const bool is_prebuilt_wb =
      !wb_bin.empty() && fs::is_regular_file(station_dir, ec) && fs::equivalent(station_dir, wb_bin, ec);
  if (!is_prebuilt_wb && !fs::is_directory(station_dir)) {
    std::cerr << "error: cannot locate station to restart for \"" << target << "\"\n";
    return false;
  }

  StationRunOptions run_opts = opts;
  if (port > 0 && run_opts.port <= 0) run_opts.port = port;
  return run_station(station_dir, run_opts) == 0;
}

namespace {

// What a station.toml has (docs/reference/station-files.md), each entry with the kind of its value.
using Entries = std::map<std::string, std::string_view, std::less<>>;
const std::map<std::string, Entries, std::less<>> kManifest = {
    {"station",
     {{"format", "a whole number"},
      {"name", "text"},
      {"version", "text"},
      {"engine", "text"},
      {"language", "text"},
      {"run", "text"},
      {"port", "a whole number"},
      {"descriptor", "text"},
      {"toolkits", "a name or a list of names"},
      {"toolkit", "a name or a list of names"},
      {"solver", "text"},
      {"native", "text"}}},  // read no more: packages that Articula 0.2 and 0.3 wrote have it
    {"run",
     {{"solver", "text"},
      {"solver_options", "a table"},
      {"duration", "a number"},
      {"dt", "a number"},
      {"speed", "a number"},
      {"emit_every", "a whole number"},
      {"mode", "text"}}},
    {"test", {{"golden", "text"}}},
    {"view",
     {{"mode", "text"},
      {"grid", "true or false"},
      {"floor", "a number"},
      {"camera", "a table"},
      {"center", "a list"},
      {"height", "a number"}}},
};

bool is_kind(const toml::node& v, std::string_view kind) {
  if (kind == "text") return v.is_string();
  if (kind == "a whole number") return v.is_integer();
  if (kind == "a number") return v.is_number();
  if (kind == "true or false") return v.is_boolean();
  if (kind == "a table") return v.is_table();
  return v.is_array() || (kind != "a list" && v.is_string());
}

std::string near_name(std::string_view name, const auto& known) {
  std::vector<std::string> names;
  for (const auto& [n, _] : known) names.push_back(n);
  const std::string near = toolkit::nearest_name(name, names);
  return near.empty() ? "" : " (" + near + "?)";
}

// The first entry of a station.toml that would do nothing: one it doesn't have, or a value of another kind, with its
// line. Empty when there is none.
std::string unknown_entry(const toml::table& doc) {
  const bool cpp = doc["station"]["language"].value_or(std::string{}) == "cpp";
  std::pair<toml::source_index, std::string> first;
  const auto say = [&](const toml::key& key, const std::string& what) {
    const auto line = key.source().begin.line;
    if (first.second.empty() || line < first.first)
      first = {line, "station.toml, line " + std::to_string(line) + ": " + what};
  };
  for (const auto& [table, node] : doc) {
    const std::string at = "[" + std::string(table.str()) + "]";
    const auto known = kManifest.find(table.str());
    if (known == kManifest.end()) {
      say(table, "unknown table " + at + near_name(table.str(), kManifest));
      continue;
    }
    if (!node.is_table()) {
      say(table, std::string(table.str()) + " is a table: " + at);
      continue;
    }
    for (const auto& [key, value] : *node.as_table()) {
      const std::string name(key.str());
      const auto entry = known->second.find(name);
      if (entry == known->second.end()) say(key, at + " has no \"" + name + "\"" + near_name(name, known->second));
      else if (!is_kind(value, entry->second)) say(key, at + " " + name + " is " + std::string(entry->second));
      else if (cpp && (known->first == "view" || (known->first == "run" && !name.starts_with("solver"))))
        say(key, at + " " + name + " is a Python or Julia station's: a C++ station sets it in its code");
    }
  }
  return first.second;
}

}  // namespace

StationManifest StationManager::load_manifest(const fs::path& station_dir, std::string* error_msg) {
  StationManifest m;
  const fs::path manifest_path = station_dir / "station.toml";
  if (!fs::is_regular_file(manifest_path)) {
    if (error_msg) *error_msg = "station.toml missing in " + station_dir.string();
    return m;
  }

  try {
    auto doc = toml::parse_file(manifest_path.string());

    auto station_tbl = doc["station"].as_table();
    if (!station_tbl) {
      if (error_msg) *error_msg = "missing [station] table in " + manifest_path.string();
      return m;
    }

    if (!doc["station"]["format"].is_integer()) {
      if (error_msg) *error_msg = "missing or invalid [station].format in " + manifest_path.string();
      return m;
    }
    m.format = static_cast<int>(doc["station"]["format"].value_or(-1));
    if (m.format != 0) {
      if (error_msg)
        *error_msg = "unsupported station.toml format version " + std::to_string(m.format) + " (expected 0)";
      return m;
    }

    m.name = doc["station"]["name"].value_or(std::string{});
    m.version = doc["station"]["version"].value_or("0.1.0");
    m.engine = doc["station"]["engine"].value_or(">=0.1");
    m.language = doc["station"]["language"].value_or(std::string{});
    m.run = doc["station"]["run"].value_or(std::string{});
#ifdef _WIN32
    // A C++ station's run names the program without .exe, the same on every platform.
    if (m.language == "cpp" && !m.run.empty() && fs::path(m.run).extension().empty()) m.run += ".exe";
#endif
    m.port = static_cast<int>(doc["station"]["port"].value_or(51301));
    m.descriptor = doc["station"]["descriptor"].value_or("descriptor.toml");

    auto parse_toolkit_node = [&](const toml::node* node) {
      if (!node) return;
      if (const auto* arr = node->as_array()) {
        for (const auto& el : *arr) {
          if (auto s = el.value<std::string>()) add_unique(m.toolkits, *s);
        }
      } else if (auto s = node->value<std::string>()) {
        add_unique(m.toolkits, *s);
      }
    };
    parse_toolkit_node(doc["station"]["toolkits"].node());
    parse_toolkit_node(doc["station"]["toolkit"].node());

    if (doc["test"].is_table()) {
      m.golden = doc["test"]["golden"].value_or(std::string{});
    }

    if (const std::string unknown = unknown_entry(doc); !unknown.empty()) {
      m.unknown_entry = true;
      if (error_msg) *error_msg = unknown;
      return m;
    }
    if (const std::string mode = doc["run"]["mode"].value_or(std::string("clock")); mode != "clock" && mode != "once") {
      if (error_msg) *error_msg = "station.toml [run]: mode is \"clock\" or \"once\", not \"" + mode + "\"";
      return m;
    }

    if (doc["station"]["solver"].is_string()) {
      m.solver = doc["station"]["solver"].value<std::string>().value();
    } else if (doc["run"]["solver"].is_string()) {
      m.solver = doc["run"]["solver"].value<std::string>().value();
    }

    if (!m.solver.empty()) {
      const auto& valid_solvers = toolkit::solve::names();
      if (std::find(valid_solvers.begin(), valid_solvers.end(), m.solver) == valid_solvers.end()) {
        std::string list;
        for (const auto& s : valid_solvers) list += (list.empty() ? "" : ", ") + s;
        if (error_msg) *error_msg = "station.toml: invalid solver '" + m.solver + "' (expected one of: " + list + ")";
        return m;
      }
    }

    {
      json settings = json::object();
      if (!m.solver.empty()) settings["solver"] = m.solver;
      if (const auto* opts = doc["run"]["solver_options"].as_table()) {
        json o = json::object();
        for (const auto& [key, node] : *opts) {
          if (const auto i = node.value_exact<int64_t>()) o[std::string(key.str())] = *i;
          else if (const auto d = node.value_exact<double>()) o[std::string(key.str())] = *d;
          else o[std::string(key.str())] = nullptr;  // not a number: with_overrides says so
        }
        settings["solver_options"] = o;
      }
      if (!settings.empty()) {
        try {
          with_overrides(RunSettings{}, settings);
        } catch (const std::invalid_argument& err) {
          if (error_msg) *error_msg = std::string("station.toml [run]: ") + err.what();
          return m;
        }
        m.run_settings = settings.dump();
      }
    }

    if (m.name.empty()) {
      if (error_msg) *error_msg = "station.toml: missing required field 'name'";
      return m;
    }
    if (m.language != "cpp" && m.language != "python" && m.language != "julia") {
      if (error_msg) *error_msg = "station.toml: invalid or missing 'language' (must be 'cpp', 'python' or 'julia')";
      return m;
    }
    if (m.run.empty()) {
      if (error_msg) *error_msg = "station.toml: missing required field 'run'";
      return m;
    }
    if (m.descriptor.empty()) {
      if (error_msg) *error_msg = "station.toml: 'descriptor' cannot be empty";
      return m;
    }

    m.has_manifest = true;
  } catch (const toml::parse_error& err) {
    if (error_msg) {
      *error_msg = "station.toml parse error at line " + std::to_string(err.source().begin.line) + ":" +
                   std::to_string(err.source().begin.column) + ": " + std::string(err.description());
    }
    return m;
  } catch (const std::exception& err) {
    if (error_msg) *error_msg = err.what();
    return m;
  }

  return m;
}

}  // namespace paperboat::core
