#pragma once

// A run's results (simplicial#465, the results format's stage 10): every run spools them as it goes, a results file
// (paperboat::pbr, Paperboat's docs/pbr/results.md) in the folder form among Simplicial's kept runs, the last kKeptRuns
// kept; `paperboat run <flow> --results <file>` and `open --run --results` also get it zipped at <file>.
//
// Paperboat's results service writes it when it runs (docs/pbr/api.md 2.3), and so tells who watches the kept runs of
// it; else this process does, with the same library, in the same folder: the same bytes.
//
//   RunResults results(start);                        // the folder .<name>.writing/ in results_spool_dir()
//   page.run(..., emit_and(results.add), results.records(), ...);
//   // run.finished: the folder complete, renamed to <name>, and zipped to start.target when one is given
//
// What it holds: a table per time base from the run's samples (the Records sink: series sampled together share a
// table, as JulixBase's save_results groups a flow run's, every sample as it came, nothing thinned), events.csv (the
// stop, a block's state), parameters.csv (the flow's variables, its blocks' params, the station's props, the run's
// settings), log.csv (the run's messages), [[seed]] (run.seeds), [[component]] (the toolkits and the station's module,
// with versions and hashes), [environment], and sources/ (the .psf and the station's text files, the module by its
// hash only). A To series block's samples are the signal it names (run.recorded), and its `file`, when set, is written
// with that signal alone once the run ends.

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "paperboat/core/sample.hpp"

namespace paperboat::core {

struct RunDataSource;

inline constexpr std::size_t kKeptRuns = 3;  // the runs a cache keeps: older ones go as a new one starts (RunHold)

// A shared hub's own folder in Paperboat's cache (PAPERBOAT_SHARE_HOME, from paperboat share); empty outside one.
std::filesystem::path share_home();
// The app whose kept runs these are, as Paperboat's results service names it: simplicial, and in a shared hub
// simplicial-<the name of its folder>, so its runs are apart from the host's and counted apart. `paperboat share` removes
// them when it ends.
std::string results_spool();
// Where they are, the service's own folder: <PAPERBOAT_HOME>/cache/pbr/spool/<results_spool()>.
std::filesystem::path results_spool_dir();
// The folder there of the run whose results have this name (run.finished's results.run); none for what is no name.
std::optional<std::filesystem::path> kept_run(std::string_view name);

// A run's folder, held: no program clears it while this lives. Whoever writes, shows or reads the run holds it, any
// number at once, in any program; a program that ends or crashes lets go. Its folder may be renamed meanwhile.
class RunHold {
 public:
  RunHold() = default;  // holds none
  explicit RunHold(const std::filesystem::path& folder);
  RunHold(RunHold&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
  RunHold& operator=(RunHold&& other) noexcept {
    std::swap(fd_, other.fd_);
    return *this;
  }
  ~RunHold();

 private:
  int fd_ = -1;
};

// PAPERBOAT_RESULTS, the file `--results` asks for (absolute), when the CLI gave one.
std::optional<std::filesystem::path> results_target_from_env();
// The station's module, as a run reports it in [[component]]: the --module this process was started with (Paperboat's
// station host), else this program (a station's own process).
std::filesystem::path station_module_path();

// The types of a catalog's blocks and objects ({blocks, objects}, as the page's hello has it), by their toolkit.
using ToolkitTypes = std::map<std::string, std::set<std::string>, std::less<>>;
ToolkitTypes toolkit_types(const json& catalog);
// The toolkits that a run of `graph` on `station` takes a block or an object of.
std::set<std::string> toolkits_used(const ToolkitTypes& types, const json& graph, const json& station);

// What a run's results start from: what the run was given, and what made it.
struct ResultsStart {
  std::string run = {};                    // its id, run-1
  std::string engine = {};                 // the station's name (hello's engine)
  std::filesystem::path station_dir = {};  // its folder (the descriptor's); "": none known
  std::filesystem::path flow = {};         // the .psf it came from; "": none (a flow from the page)
  std::filesystem::path flow_dir = {};     // a flow from the page: its saved file's folder, its data named from it
  json graph = json::object();        // the flow, as graph.run gives it
  json station = nullptr;             // the station's objects
  json variables = json::array();     // the variables it runs with
  json settings = json::object();     // its settings, the defaults written out (settings_json)
  json toolkits = json::array();      // toolkits_json's list, as hello's toolkits; [] when not listed
  std::set<std::string> uses = {};    // those of them its blocks and objects come from (toolkits_used)
  std::filesystem::path toolkit_root = {};  // the repository root the toolkits are under (toolkit::toolkit_dir)
  std::filesystem::path module = {};        // the station's module, hashed in [[component]]; "": none
  bool guaranteed = false;  // computed by a station module, nothing live fed it: the bit-identity guarantee
  std::filesystem::path target = {};  // --results: the .pbr written at the end too; "": none
  std::filesystem::path spool = {};  // a folder to spool in, by this process alone (tests); "": among the kept runs
};

// One run's results, as it goes. Takes every message the run emits (add) and its samples (records()); a run that sends
// its samples as `signal` messages instead (a page given no sink) is read from those. Never throws past its
// constructor: a write that fails is said once (error()) and the run goes on without results.
class RunResults {
 public:
  explicit RunResults(ResultsStart start);  // throws when the spool can't be started
  ~RunResults();  // not finished: the folder stays as it is, as a crash leaves it
  RunResults(const RunResults&) = delete;
  RunResults& operator=(const RunResults&) = delete;

  Records records();  // the run's samples
  void add(const json& message);  // a message of the run's; run.finished ends the results
  void add_source(const RunDataSource& source);  // the file, byte count and hash of the bytes the host consumed
  void live_input();  // something live fed the run (a tuned or live variable): not guaranteed
  void key_held();    // as it went: not guaranteed either, unless run.finished says that no block looked at the keys

  bool finished() const;
  // Once finished: each To series `file` that was not written, with its block and why. The results are kept.
  std::vector<std::string> warnings() const;
  // Once finished, what run.finished tells the page of them (Save results…, simplicial#466): {spool (results_spool()),
  // run (its name there), guaranteed, tables, signals}.
  json summary() const;
  const std::filesystem::path& folder() const;  // the spool's folder (its .writing name until finished)
  const std::string& error() const;  // why the results stopped, "" when they didn't

 private:
  struct State;
  std::unique_ptr<State> state_;
};

// The results of a run that is computed elsewhere and only said, as one on a board is: started at its run.started, fed
// its `signal` messages, and named by its run.finished, for Save results…. What was never said is not in them: a signal
// that didn't come is no row at its time. Never guaranteed.
class MessageResults {
 public:
  // `emit` takes every message on; `warn` hears why a run's results aren't kept.
  MessageResults(std::function<void(const json&)> emit, std::function<void(const std::string&)> warn);

  // What the next such run's results start from: the one whose run.started names start.run.
  void next(ResultsStart start);
  // The settings that run is computed with, in place of those it was asked with. Before its run.started.
  void written(const std::string& run, json settings);
  // A message of what computes. Those of a run come from one thread, the others from any.
  void says(const json& message);

 private:
  const std::function<void(const json&)> emit_;
  const std::function<void(const std::string&)> warn_;
  std::mutex mutex_;
  std::optional<ResultsStart> next_;  // under `mutex_`
  std::shared_ptr<RunResults> going_;  // the run's, until its end
  std::shared_ptr<RunResults> last_;  // held on after it, so its folder stays while the page may save it
};

}  // namespace paperboat::core
