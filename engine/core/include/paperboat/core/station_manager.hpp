#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace paperboat::toolkit {
class Registry;
}

namespace paperboat::core {

struct RunningStation {
  int port = 0;
  int pid = 0;
  std::string engine;
  std::string domain;
  std::filesystem::path cwd;
  std::filesystem::path station_dir;
  // Started from a .pst: the archive it was unpacked from and that archive's digest (the start record of the process
  // that started it, list_running_stations). station_dir is one folder for every export of that file name.
  std::filesystem::path package_path;
  std::string package_sha256;
  std::string executable;
  std::string ws_url;
  int64_t started_at = 0;
  // A scratchpad's: the page server it was started for, whose station list alone has it. 0: nobody's.
  int page_port = 0;
};

// Why a start nobody asked for is refused: the station waits for a person (by_itself.cpp). A start record with it
// says `waits`, so the page shows a station that waits, not one that failed.
inline constexpr const char* kStationWaits = "This station waits for you to start it.";

// A station on its way up (pb#332), from `paperboat start/run` until it serves: what a wait screen
// shows instead of scraping logs. The stage words are the contract.
struct StartingStation {
  std::string name;
  std::filesystem::path dir;
  int port = 0;
  int pid = 0;  // the paperboat process starting it
  std::string state;  // "building", "starting" or "failed"
  std::string
      stage;  // setup/build stages, "waiting", or "podman", "runtime:<id>" and "connecting" for Python/Julia starts
  int64_t started_at_ms = 0;
  int64_t updated_at_ms = 0;
  std::string error;  // when failed
  std::vector<std::string> missing =
      {};  // failed: the optional toolkits it needs that aren't installed (the page offers them)
  // From a .pst: its path and digest, as unpacked. Written before the host starts, so a running host is never seen
  // without them; the host's own record names only the unpacked folder.
  std::filesystem::path package_path = {};
  std::string package_sha256 = {};
  // failed: another program had the port by the time the station of a window's start wanted it, so the window starts
  // it again, on another
  bool port_taken = false;
};

// A lock on <runtime dir>/<name>, held by one at a time on this computer (#655), gone with the process if it dies:
// ports.lock while a start takes its port and a package its host, unpack-<name>.lock while a package's folder, which
// every package of that file name shares, is unpacked and read. Waited for `wait` at most, then gone without: a station
// that hangs as it loads must not keep every later package of its name from starting. None on Windows.
class RuntimeLock {
 public:
  explicit RuntimeLock(const std::string& name, std::chrono::seconds wait = std::chrono::seconds(120));
  ~RuntimeLock();
  RuntimeLock(const RuntimeLock&) = delete;
  RuntimeLock& operator=(const RuntimeLock&) = delete;
  // Whether the lock is this one's: false when another held it for the whole of `wait`.
  bool held() const { return held_; }

 private:
  int fd_ = -1;
  bool held_ = false;
};

struct StationRunOptions {
  int port = 0;  // 0: default for station or 51301
  bool build = true;
  bool clean = false;
  bool time_metrics = false;
  bool verbose = false;
  std::vector<std::pair<std::string, std::string>> vars;
  std::string psf_file = "";
  bool run = false;
  std::string record = "";  // --record <dir>: keep a run record there (#277)
  std::string results = "";  // --results <file>: a headless run's results file there (simplicial#465)
  std::string command = "";  // the command line, as the record names it
  bool by_itself = false;  // nobody asked for this start (a flow was opened): see starts_by_itself
  // A station that a newer one has taken the place of (superseded) ends once nothing has been connected to it for this
  // long: more than a page takes to load again, and than a run goes on with nobody there (SharedRuns)
  std::chrono::milliseconds unused = std::chrono::minutes(1);
};

enum class StationKind { Cpp, Python, Julia, Unknown };

struct StationManifest {
  int format = 0;
  std::string name;
  std::string version = "0.1.0";
  std::string engine = ">=0.1";
  std::string language;  // "cpp" or "python"
  std::string run;  // path to binary or script relative to station root
  int port = 51301;
  std::string descriptor = "descriptor.toml";
  std::vector<std::string> toolkits;
  std::string golden;  // from [test].golden
  std::string solver;  // default solver: "rk4", "rk45", "rk2", "euler", "discrete", "cvode", "ida"
  // [run] solver and [run.solver_options] as graph.run settings JSON ("" if neither); the
  // station gets it as PAPERBOAT_RUN and announces it in hello.run.
  std::string run_settings;
  bool has_manifest = false;
  bool unknown_entry = false;  // an entry that station.toml doesn't have, or of another kind: the error names it
};

struct CheckStep {
  std::string name;  // "manifest", "catalog", "smoke", "golden"
  bool ok = false;
  bool skipped = false;
  std::string message;
  double duration_seconds = 0.0;
};

struct CheckResult {
  bool ok = false;
  std::string name;
  std::string version = "0.1.0";
  std::string language;
  std::string domain;
  std::string engine;
  std::string solver;
  std::vector<std::string> errors;
  std::vector<std::string> warnings;
  std::vector<std::string> imported_packages;
  std::vector<std::string> missing_toolkits;
  int block_count = 0;
  int object_count = 0;
  bool has_starter_graph = false;
  bool has_starter_station = false;
  std::vector<CheckStep> steps;
  bool manifest_ok = false;
  bool catalog_ok = false;
  bool smoke_ok = false;
  bool golden_ok = false;
};

// Called when a check stage starts (`done` false) and when it ends (`done` true).
using CheckProgress = std::function<void(const CheckStep& step, bool done)>;
// Called per file packed or extracted: files done, files in all, bytes so far.
using PackProgress = std::function<void(int files, int total, uint64_t bytes)>;
// A line the packer says as it goes that isn't a progress count: what `paperboat module build` says while pack builds a
// C++ station's module (pulling the build image the first time, then building), for the user to see as it comes
using PackMessage = std::function<void(const std::string& line)>;

struct PackResult {
  bool ok = false;
  std::filesystem::path package_path;
  std::string name;
  std::string version;
  int file_count = 0;
  uint64_t total_bytes = 0;
  std::string sha256;
  // The dependencies: "" (none declared) or "lockfile" (the lockfile only).
  std::string deps;
  // Why it was packed with no module (native_reason), as the start runs it natively: "" when it carries its module
  std::string native;
  std::vector<std::string> errors;
};

struct UnpackResult {
  bool ok = false;
  std::filesystem::path destination_dir;
  std::string name;
  std::string version;
  int file_count = 0;
  std::vector<std::string> errors;
  bool unverified = false;  // it unpacked, and the check of what came out failed: `errors` are the check's
};

class StationManager {
 public:
  // Port inspection & cleanup
  static bool is_port_listening(int port);
  static int find_pid_by_port(int port);
  // Whether a page or a program is connected to what listens on `port`; true where that can't be told (Windows).
  static bool has_clients(int port);
  static bool free_port(int port, int timeout_ms = 2000);
  /** Stops a user unit only when its main process is `ours` (a record of ours names it); false otherwise. */
  static bool stop_user_service(const std::string& unit_name, int ours);

  // What runs (paperboat/docs/control.md, "What runs"): the stations are entries of paperboatd's list, of its runtime
  // dir (platform::runtime_dir()), so a Paperboat with a runtime dir of its own sees only its stations. Each is held by
  // a process that lives as long as what it names, so it goes with it, however that ends: nothing is written to disk.
  static std::filesystem::path runtime_dir();
  static void register_running_station(const RunningStation& station);
  // Only what this process said: what a station does as it ends, also one that never got its port
  static void unregister_running_station(int port);
  static std::vector<RunningStation> list_running_stations();
  // Stations being started, and ones that failed a moment ago; one entry for a port, a later start's.
  static void write_start_record(StartingStation& station);  // stamps updated_at_ms
  // The record of a start just launched as `station.pid`, so its port and package are taken before that process has
  // said anything: it is nothing once that process has said its own.
  static void claim_start_record(StartingStation& station);
  // A Python or Julia host reports its runtime lifecycle through the same status record the page polls.
  static bool update_start_stage(int port, std::string_view stage, int pid);
  static void remove_start_record(int pid);
  static std::vector<StartingStation> list_starting_stations();
  // Whether the station on `port` was started after `ms` (a start's started_at_ms).
  static bool started_after(int port, int64_t ms);
  // Why the Paperboat here can't keep what runs (an older one), or "" (also where there is none): nothing is started
  // that couldn't be ended.
  static std::string cant_hold();
  // This page server's session in the list, held while it lives. `idle`: its last window left a while ago and it is one
  // a person started, which stays; called on the list's thread.
  static void hold_session(int port, const std::filesystem::path& folder, std::function<void()> idle);
  static void session_windows(int count);
  // The processes of the stations this session started.
  static std::vector<int> session_processes();
  // Whether one of those stations has a run going, as each is asked (its GET /paperboat/running).
  static bool session_running();
  // Whether the station of a later start is up from another export at the same path: every window that opens the package
  // is given that one, never this one again (#657).
  static bool superseded(const StartingStation& start);
  // `paperboat status --json` and the web host's /__paperboat/status: every station starting or
  // running, `{ "stations": [{ name, state, stage?, elapsed, port, url?, error? }] }`. `filter`: a
  // name or port; empty, all.
  static std::string status_json(std::string_view filter = {});

  // Incremental build for C++ stations
  static bool needs_rebuild(const std::filesystem::path& station_dir, const std::filesystem::path& build_dir = {});
  static bool ensure_built(const std::filesystem::path& station_dir, bool clean = false, bool verbose = false,
                           std::string* error_msg = nullptr, double* elapsed_seconds = nullptr,
                           const std::function<void(std::string_view stage)>& on_stage = {});
  // A checkout's built scratchpad (engine/build/scratchpad/paperboat-scratchpad, or under Release/ etc.
  // with a multi-config generator, .exe on Windows), or the sibling prebuilt binary next to the
  // running executable in an installed prefix; empty when neither exists.
  static std::filesystem::path scratchpad_binary(const std::filesystem::path& root);
  struct Scratchpad {
    int port = 0;
    int pid = 0;
  };
  // Starts the scratchpad, on `port` or, where that is 0, on a free one, and waits until it listens. A page server's
  // (`page_port`) takes the port its last one had while that is free, so that an address holding it stays good across a
  // restart. {} when none was started: PAPERBOAT_NO_SCRATCHPAD, no scratchpad here, or `port` is taken.
  static Scratchpad start_scratchpad(int port, int page_port = 0);
  // Ends it, and takes its record away.
  static void stop_scratchpad(const Scratchpad& pad);
  // This process serves the page of `port`: another page server's scratchpad is none of its stations.
  static void serving_page(int port);

  // Paperboat's station host (paperboat#301), which runs a C++ station from its module: $PAPERBOAT_STATION, else
  // paperboat-station on the PATH, else beside the paperboat CLI ($PAPERBOAT_BIN); empty when there is none.
  static std::filesystem::path station_host();
  // How a C++ station starts in the station host: {host, --module, <its module>, --descriptor, <its descriptor>}, to
  // which a start adds the station's own options. Its module is the current one (built from its main.cpp and domain/
  // as they are now, its bytes as built, station ABI 2): taken as it is, so it needs no podman or docker. A missing or
  // stale one is built once with `paperboat module build` when `build` (Paperboat's build image: podman or docker).
  // What the build says as it goes goes to `said`. `error`: why it can't start (no host, no module, a failed build).
  struct HostCommand {
    std::vector<std::string> command;
    std::string error;
    bool built = false;  // its module was built now
  };
  static HostCommand host_command(const std::filesystem::path& dir, const StationManifest& manifest, bool build,
                                  const std::function<void(std::string_view line)>& said = {});

  // Why a C++ station runs natively, not from its module in the station host (paperboat#392), or "" when it runs from
  // its module: an optional toolkit it needs that Paperboat's build
  // image doesn't carry (`paperboat module toolkits --json`'s `missing`; all of them with a Paperboat whose image links
  // none). The start passes it to the station (kNativeEnv), whose hello says it, and the run notch shows it.
  static std::string native_reason(const std::filesystem::path& dir, const StationManifest& manifest);
  // The paperboat CLI's version ($PAPERBOAT_BIN, else on the PATH: `paperboat --version`), or empty without one
  static std::string paperboat_version();
  // The paperboat CLI ($PAPERBOAT_BIN, else on the PATH), or empty without one
  static std::filesystem::path paperboat_cli();
  // The FMU a C++ station runs, named for a person (fmu/<name>.fmu, or the one its sources load from
  // PAPERBOAT_FMU_DIR), or empty
  static std::string fmu_of(const std::filesystem::path& dir);
  // Why a station that runs an FMU (Articula's FMU path, gone in articula#186) doesn't start, check or pack, naming
  // the command that exports it again on the equations path from `pst`, the package it came from (else "<its .pst>"),
  // or "" for any other station. An FMU is native code, which a station's WebAssembly module can't load.
  static std::string fmu_refusal(const std::filesystem::path& dir, const std::filesystem::path& pst = {});

  // Python environment resolution & C++ binding builder
  struct PythonEnv {
    std::filesystem::path python_bin;
    std::vector<std::pair<std::string, std::string>> env;
  };
  // The interpreter is the station's .venv, $PAPERBOAT_PYTHON, the checkout's .venv, else python3.
  static PythonEnv prepare_python_env(const std::filesystem::path& repo_root = {},
                                      const std::filesystem::path& station_dir = {});
  // Where a check looks for the Python it runs the protocol tests with: the PATH, Apple's stub (on a Mac: /usr/bin/python3,
  // a file with no Python behind it until the command line tools are installed; empty elsewhere), and the program that
  // says whether the tools are there. Tests put stand-ins for them.
  struct PythonSearch {
    std::string path;
    std::filesystem::path apple_stub;
    std::string xcode_select = "xcode-select";
    static PythonSearch here();
  };
  // Why the Python for a check isn't there, else "" (the check's own message: it says how to get one).
  static std::string python_missing(const std::filesystem::path& python,
                                    const PythonSearch& where = PythonSearch::here());
  // A Julia station's environment: its own project, depot and load path, whatever the host sets (#322).
  static std::vector<std::pair<std::string, std::string>> julia_env(const std::filesystem::path& dir);
  // The folder that holds the `paperboat` Python package, put on PYTHONPATH (pb#223): a checkout's
  // python/, else an installed package's <prefix>/lib/paperboat/python; empty if neither.
  static std::filesystem::path python_package_dir(const std::filesystem::path& root);

  // Station kind and directory resolution
  static StationKind detect_station_kind(const std::filesystem::path& path);
  static std::filesystem::path user_stations_dir();
  static std::filesystem::path resolve_station_dir(const std::filesystem::path& path_or_domain = {});

  // Which stations start with nobody asking (by_itself.cpp): a station folder does only when what decides what it
  // builds and runs is as it was at the last start a person asked for here, kept by remember_start.
  static bool starts_by_itself(const std::filesystem::path& dir);
  static void remember_start(const std::filesystem::path& dir);
  // The files of `dir` that differ from that start, by their paths in it; none when there was no such start.
  static std::vector<std::string> changed_since_start(const std::filesystem::path& dir);
  // A link of `dir` that leads out of it (its path in it), which alone makes its station wait every time; else "".
  static std::string link_leading_out(const std::filesystem::path& dir);
  static void drop_python_caches(const std::filesystem::path& dir);  // Python makes them again from the sources

  // Lifecycle execution
  static int run_station(const std::filesystem::path& path_or_domain = {}, const StationRunOptions& opts = {});
  static bool stop_station(const std::string& target, bool all = false);
  static bool restart_station(const std::string& target, const StationRunOptions& opts = {});

  // The examples an optional toolkit ships (ocv-01-…, opt-01-…: not Paperboat's examples, which `paperboat example`
  // lists, opens and copies): engine/toolkit/<name>/examples/*, and a sibling simplicial-toolkit-<name>/examples/*. Sorted.
  static std::vector<std::filesystem::path> toolkit_examples(const std::filesystem::path& repo_root = {});

  // Web application management
  static bool start_app(int port = 30471, const std::string& host = "127.0.0.1", bool daemon = false,
                        const std::filesystem::path& folder = {}, const std::filesystem::path& open = {});
  static bool stop_app(int port = 30471);
  static bool build_app();
  // A window on the flow `file` of the hub or folder `root`, in the Simplicial `paperboat app open` runs there (started
  // when none does, on `port` when given; none is stopped), at `?open=` the flow, as a file picked in the hub tree
  // opens. The window's address; empty with why in `error`.
  static std::string open_flow(const std::filesystem::path& root, const std::filesystem::path& file, int port,
                               std::string& error);

  // Verification & checking
  static StationManifest load_manifest(const std::filesystem::path& station_dir, std::string* error_msg = nullptr);
  static int find_free_port(int start_port = 18765, int end_port = 18999);
  // Nothing has `port` now: it can be bound and nothing listens on it.
  static bool port_free(int port);
  // A port of this computer the system gives, with nothing on it now; 0 when there is none.
  static int any_free_port();
  // Optional toolkit packages compiled into this binary (opencv, optimization): the CLI sets
  // this before check_station, so a descriptor that imports one is validated statically.
  static void set_registry_extension(std::function<void(toolkit::Registry&)> extension);
  static CheckResult check_station(const std::filesystem::path& path = {}, bool fast = false,
                                   const CheckProgress& progress = {});

  // Packaging & unpack
  static PackResult pack_station(const std::filesystem::path& path = {}, const std::filesystem::path& out_path = {},
                                 bool fast = true, const PackProgress& progress = {}, const PackMessage& message = {});
  // The digest of the export a folder in the user's stations was unpacked from, by the stamp unpack_station leaves; ""
  // for any other folder.
  static std::string unpacked_digest(const std::filesystem::path& dir);
  // `own`: for a start, into the user's stations. It replaces only a folder that an unpack made, and says in the folder
  // what it put there, by which remove_older_versions knows it.
  static UnpackResult unpack_station(const std::filesystem::path& archive_path,
                                     const std::filesystem::path& dest_dir = {}, bool verify = true,
                                     const PackProgress& progress = {}, bool own = false);
  // Removes from the user's stations the folders of older versions of the station in `dir`, just unpacked (#858): only
  // those that a start unpacked, that hold just what it put there and what running them makes, and that no station and
  // no process works in. The folders removed.
  static std::vector<std::filesystem::path> remove_older_versions(const std::filesystem::path& dir);
};

}  // namespace paperboat::core
