#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <memory>
#include <optional>
#include <set>
#include <shared_mutex>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>

#include "paperboat/core/guest_list.hpp"
#include "paperboat/core/module_sources.hpp"
#include "paperboat/core/process.hpp"
#include "paperboat/core/said.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/station.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/core/cache.hpp"
#include "paperboat/core/boards.hpp"
#include "paperboat/core/record.hpp"
#include "paperboat/core/results.hpp"
#include "paperboat/core/series_file.hpp"
#include "mesh_files.hpp"
#include "web/page_server.hpp"

#include <paperboat/toolkit/control.hpp>
#include <paperboat/toolkit/installer.hpp>
#include <paperboat/toolkit/output.hpp>
#include <paperboat/toolkit/platform.hpp>
#include <paperboat/toolkit/plugin.hpp>
#include <paperboat/toolkit/self.hpp>
#include <paperboat/toolkit/target.hpp>
#include <paperboat/toolkit/variables.hpp>
#include <paperboat/toolkit/wasm_plugin.hpp>

#ifndef PAPERBOAT_VERSION  // set by engine/core/CMakeLists.txt from the project version
#define PAPERBOAT_VERSION "0.0.0-dev"
#endif

namespace paperboat::core {

namespace {
// A shared station is a dedicated process. Keep its page sessions isolated
// but give their runs one FIFO. A disconnected page stops its jthread, so a
// waiting request cannot outlive its session or run after a reconnect.
class SharedTurn {
  static inline std::mutex mutex_;
  static inline std::condition_variable_any ready_;
  static inline std::deque<const SharedTurn*> line_;

 public:
  const json by;  // whose run waits here, as others see them; null: nobody to name
  json after;     // whose is right before it, when it has to wait
  bool queued;
  explicit SharedTurn(json who) : by(std::move(who)) {
    std::lock_guard lock(mutex_);
    queued = !line_.empty();
    if (queued) after = line_.back()->by;
    line_.push_back(this);
  }
  SharedTurn(const SharedTurn&) = delete;
  SharedTurn& operator=(const SharedTurn&) = delete;
  ~SharedTurn() {
    {
      std::lock_guard lock(mutex_);
      std::erase(line_, this);
    }
    ready_.notify_all();
  }
  bool wait(std::stop_token stop) const {
    std::unique_lock lock(mutex_);
    return ready_.wait(lock, stop, [this] { return line_.front() == this; }) && !stop.stop_requested();
  }
};

// A flow's run while its thread holds this: gone, however the thread ends, the flow is free for another.
struct Claimed {
  SharedRuns& runs;
  std::string run;
  Claimed(SharedRuns& r, std::string id) : runs(r), run(std::move(id)) {}
  Claimed(const Claimed&) = delete;
  Claimed& operator=(const Claimed&) = delete;
  ~Claimed() { runs.release(run); }
};

// The answer to a tune.measure that no run gives.
json not_measured(const json& asked, const std::string& why) {
  return {{"type", "tune.measured"}, {"id", asked.value("id", "")}, {"pid", asked.value("pid", "")}, {"error", why}};
}

// set_schema_keys's: read on every emit, so a flag first and the map only when one was given
std::atomic<bool> g_schema_keys_set{false};
std::mutex g_schema_keys_mutex;
std::shared_ptr<const SchemaKeys>& g_schema_keys() {
  static std::shared_ptr<const SchemaKeys> keys;
  return keys;
}
std::shared_ptr<const SchemaKeys> schema_keys() {
  if (!g_schema_keys_set.load(std::memory_order_acquire)) return nullptr;
  std::lock_guard lock(g_schema_keys_mutex);
  return g_schema_keys();
}
// An object with only the keys `name` accepts (all of them when it isn't listed); `type` always stays
void keep_accepted(json& object, const SchemaKeys& keys, const std::string& name) {
  const auto accepted = keys.find(name);
  if (!object.is_object() || accepted == keys.end() || accepted->second.empty()) return;
  for (auto it = object.begin(); it != object.end();) {
    if (it.key() != "type" && std::ranges::find(accepted->second, it.key()) == accepted->second.end())
      it = object.erase(it);
    else ++it;
  }
}
// A message as the engine the host serves for accepts it: its own keys by its `type`, each of its `toolkits` by
// ToolkitStatus (a hello's and a toolkits.status's)
json fit_to_schema(json msg, const SchemaKeys& keys) {
  if (!msg.is_object()) return msg;
  keep_accepted(msg, keys, msg.value("type", ""));
  if (const auto t = msg.find("toolkits"); t != msg.end() && t->is_array())
    for (auto& entry : *t) keep_accepted(entry, keys, "ToolkitStatus");
  return msg;
}
// A station a hub is shared with admits only the gateway's connections (station_access): each is a person of the hub,
// not the host, whatever they send.
bool shared_station() { return std::getenv("PAPERBOAT_STATION_TOKEN") != nullptr; }
// The hub a shared station is of: `paperboat share` starts it there. "" for a station that isn't shared.
std::filesystem::path shared_hub() {
  std::error_code ec;
  return shared_station() ? std::filesystem::current_path(ec) : std::filesystem::path();
}
// What a block's output_file asks on a shared station: it writes only where the hub's people may save.
void save_as_guests_do(const std::filesystem::path& file) {
  if (!web::guest_file_allowed(web::shared_folder(), file))
    throw std::runtime_error("a shared hub does not save there; choose another folder of the hub");
}
// What this shared station's people may be told the host has. Asked for by the first who needs it, and again when a
// package came or went (`again`); nobody waits for that one.
std::shared_ptr<const GuestList> guest_list(bool again = false) {
  static std::mutex mutex;
  static std::shared_ptr<const GuestList> kept;
  const auto ask = [] {
    return std::make_shared<const GuestList>(GuestList::ask(StationManager::paperboat_cli().string(), shared_hub()));
  };
  const auto fresh = again ? ask() : nullptr;
  std::lock_guard lock(mutex);
  if (fresh) kept = fresh;
  else if (!kept) kept = ask();
  return kept;
}
// The engine's news as a guest hears it: which engine or runtime, and how it is going. Why it failed, the folder it
// ran for and what the host added to it are the host's, and so is a runtime that isn't Paperboat's or the hub's.
std::optional<json> for_guest(const json& event) {
  const std::string runtime = event.value("runtime", "");
  if (event.value("event", "") == "packages.native_only") return std::nullopt;
  if (!runtime.empty() && !guest_list()->runtime(runtime)) return std::nullopt;
  json out = json::object();
  for (const char* key : {"event", "engine", "runtime", "backend", "emulated"})
    if (event.contains(key)) out[key] = event[key];
  return out;
}

// A station that takes a toolkit just installed starts again by itself, once no run of it goes.
std::mutex g_due_mutex;
// guarded by it:
std::optional<std::filesystem::path> g_due;  // a start that waits for the runs: whose program is built first ("": none)
bool g_starting = false;  // a start is under way, by itself or asked for
bool g_asked = false;  // somebody asked for it: it waits for no run
// Shared while a program is being sent to a board: a restart, asked for or not, waits for the send's end.
std::shared_mutex g_sending;
void restart_if_due();

// What makes a session's boards, when the program gave one (set_boards).
MakeBoards& boards_maker() {
  static MakeBoards make;
  return make;
}

// The number of a connection's run that is going, else 0. All of a station's are counted: a restart would end each.
class RunNumber {
 public:
  RunNumber() = default;
  RunNumber(const RunNumber&) = delete;
  RunNumber& operator=(const RunNumber&) = delete;
  ~RunNumber() { set(0); }
  operator int() const { return number_; }
  void set(int number) { count(number_.exchange(number), number); }
  void end(int number) {  // not if a newer run has started meanwhile
    int mine = number;
    if (number_.compare_exchange_strong(mine, 0)) count(number, 0);
  }
  static bool any() { return going_ > 0; }

 private:
  static void count(int was, int now) {
    if ((going_ += (now != 0 ? 1 : 0) - (was != 0 ? 1 : 0)) == 0) restart_if_due();
  }
  std::atomic<int> number_{0};
  static inline std::atomic<int> going_{0};
};

// The station's process started again, its program built first (`dir` "": only relaunched). A start by itself waits for
// a run that began meanwhile; one somebody asked for doesn't, whichever of the two was under way first.
void start_again(std::filesystem::path dir, std::chrono::milliseconds wait) {
  std::thread([dir = std::move(dir), wait] {
    std::this_thread::sleep_for(wait);
    if (!dir.empty() && std::filesystem::is_regular_file(dir / "CMakeLists.txt")) {
      std::string err;
      StationManager::ensure_built(dir, false, false, &err);
    }
    if (std::unique_lock lock(g_due_mutex); !g_asked && RunNumber::any()) {  // at that run's end, then
      g_due = dir;
      g_starting = false;
      lock.unlock();
      return restart_if_due();  // it may be over already
    }
    static std::mutex once;
    std::lock_guard going(once);
    std::unique_lock no_send(g_sending);  // half a program on a board is none
    {
      std::lock_guard lock(g_due_mutex);
      g_starting = g_asked = false;  // nothing is built twice any more: the process goes now
    }
    restart_process();
  }).detach();
}

void restart_if_due() {
  std::filesystem::path dir;
  {
    std::lock_guard lock(g_due_mutex);
    if (!g_due || g_starting || RunNumber::any()) return;
    g_starting = true;
    dir = std::move(*g_due);
    g_due.reset();
  }
  // after what says so has gone to the pages
  start_again(std::move(dir), std::chrono::milliseconds(500));
}
}  // namespace

void Session::packages_changed() {
  if (shared_station()) guest_list(/*again=*/true);
}

void set_boards(MakeBoards make) { boards_maker() = std::move(make); }

void set_schema_keys(SchemaKeys keys) {
  std::lock_guard lock(g_schema_keys_mutex);
  const bool any = !keys.empty();
  g_schema_keys() = any ? std::make_shared<const SchemaKeys>(std::move(keys)) : nullptr;
  g_schema_keys_set.store(any, std::memory_order_release);
}

struct Session::State {
  State(std::unique_ptr<Page> p, Send s, Session::Remote r, Session::Live l, SharedRuns::Member m)
      : page(std::move(p)),
        info(page->info()),
        send(std::move(s)),
        remote(std::move(r)),
        live(std::move(l)),
        member(std::move(m)),
        meshes(member.meshes ? member.meshes : std::make_shared<MeshFiles>(info.dir)),
        // Always the station's starter, what a flow file's overrides are against: a file it was started
        // with (--psf) goes to the page whole in psf.load, which applies it as File › Open does (#261).
        station(info.station),
        variables(info.variables) {}

  std::unique_ptr<Page> page;  // what computes: the station's code here, or its module in a station host (page.hpp)
  const PageInfo& info;
  Send send;
  Session::Remote remote;  // variables.set from a live client (Julix): the server shares them
  Session::Live live;  // what the live client last sent, as the server keeps it
  SharedRuns::Member member;  // its place among those who see each other's runs
  const std::shared_ptr<MeshFiles> meshes;  // the files the station's meshes are in (file.get)
  // Read and written on the socket's thread, as `moved` says to the run's:
  std::optional<std::string> shown;  // the flow the page shows (flow.watch); none from a page that doesn't say
  RunHold shown_run;  // the run the page shows, when it says one (flow.watch): of this station before it restarted
  std::string run_flow;  // the flow of this connection's last run (graph.run's flow_file)
  std::string run_id;  // and that run
  std::atomic<bool> moved{false};  // the page shows another flow than its run's: that run takes nothing from it
  // The flow's variables and, under the names it doesn't use, the live client's (never while holding `mutex`:
  // the server's lock is taken).
  json with_live(const json& own) const { return toolkit::with_live(own, live ? live() : json::array()); }
  // The folder the station's WebAssembly plugins read (PageInfo::opened_folder): the page's, "" for none; nullopt for
  // a station that gives them its own.
  std::optional<std::filesystem::path> opened() {
    if (!info.opened_folder) return std::nullopt;
    std::lock_guard lock(mutex);
    return folder;
  }
  // Only the graph sent to the engine needs this context. Keep the saved graph portable.
  json graph_with_flow_folder(const json& msg) const {
    json graph = msg.value("graph", json::object());
    std::filesystem::path file = msg.value("flow_file", page->initial_flow.string());
    // a shared hub's people name their flow by its path in the hub: where that is on the host is not theirs to know
    if (!hub.empty() && !file.empty() && file.is_relative()) file = hub / file;
    if (file.is_absolute() && graph.is_object()) graph["flow_dir"] = file.parent_path().generic_string();
    return graph;
  }
  std::mutex mutex;  // guards keys, station and variables: the socket thread writes, the run thread reads
  toolkit::KeySet keys;
  toolkit::KeySet elsewhere;  // those of `keys` that another window of the starter's holds: let go as the run ends
  toolkit::KeySet pressed;  // pressed since the run last read the keys: a short tap still shows for one pass
  json station;
  json variables;  // the list (#36): the station's defaults until the UI sets its own
  // A shared scratchpad reads its hub, whatever folder a person names (their `workspace` is refused); "" elsewhere.
  const std::filesystem::path hub = info.opened_folder ? shared_hub() : std::filesystem::path();
  std::filesystem::path folder = hub;  // the folder the page has open (`workspace`), "" for none: read by opened()
  std::optional<json> tuned;  // the list the UI sent during a run (#75), until the run takes it
  std::optional<double> speed;  // the speed the UI asked for during a run (run.speed, #219), until the run takes it
  std::optional<json> measure;  // a tune.measure, or for tune.stop null or {stop}, until the run takes it
  json measuring = json::object();  // the tune.measure that the run has no answer to yet: its id and pid
  std::shared_ptr<RunResults> results;  // the run's results (simplicial#465), told when something live feeds it
  // What a run's results start from, whoever computes it; its settings and whether it is guaranteed are the caller's.
  ResultsStart results_start(const json& msg, const std::string& id, const json& station_now,
                             const json& variables_now) {
    ResultsStart start{.run = id,
                       .engine = info.engine,
                       .station_dir = info.dir,
                       .graph = msg.value("graph", json::object()),
                       .station = station_now,
                       .variables = variables_now,
                       .toolkit_root = repo_root(),
                       .module = station_module_path()};
    try {
      start.toolkits = current_toolkits();
      start.uses = toolkits_used(loaded, start.graph, start.station);
    } catch (...) {
      // its results are still worth keeping without the toolkits
    }
    if (const json graph = graph_with_flow_folder(msg); graph.is_object() && graph.contains("flow_dir"))
      start.flow_dir = graph.value("flow_dir", "");
    return start;
  }
  int runs = 0;
  std::string next_run_id() { return member.runs ? member.runs->next_run() : "run-" + std::to_string(runs + 1); }
  RunNumber live_run;
  // The page shows a flow whose run is another connection's: that run has the 3D scene.
  bool watching() const { return member.runs && shown && member.runs->busy(*shown, member.connection); }
  // A key or switch of the run's, held or let go.
  void press(const std::string& key, bool down) {
    std::lock_guard lock(mutex);
    if (results && live_run != 0) results->key_held();
    if (down) {
      keys.insert(key);
      pressed.insert(key);
    } else {
      keys.erase(key);
    }
  }
  // A Slider or a Knob of the run's, set to `value`: the run takes it at its next step.
  void set(const std::string& node, double value) {
    std::lock_guard lock(mutex);
    if (results && live_run != 0) results->key_held();
    toolkit::set_control(keys, node, value);
  }
  // Others' runs, as they come to this connection (SharedRuns::Post): queued, and sent on a thread of their own, so
  // a run never waits for somebody watching it. A slow one has only so much waiting (SharedRuns::unsent).
  std::mutex inbox_mutex;
  std::condition_variable_any inbox_wake;
  std::deque<SharedRuns::Outgoing> inbox;
  std::size_t waiting = 0;  // bytes of the messages in it and in flight
  bool missed = false;  // one was not taken: to be said once all that waits has gone
  std::jthread poster;  // started with the first message, under `inbox_mutex`
  bool post(SharedRuns::Outgoing given) {
    std::lock_guard lock(inbox_mutex);
    if (given.text) {
      if (waiting > member.runs->unsent()) {
        missed = true;
        return false;
      }
      waiting += given.text->size();
    }
    inbox.push_back(std::move(given));
    if (!poster.joinable())
      poster = std::jthread([this](std::stop_token stop) {
        std::unique_lock held(inbox_mutex);
        while (inbox_wake.wait(held, stop, [this] { return !inbox.empty(); }) && !stop.stop_requested()) {
          const auto next = std::move(inbox.front());
          inbox.pop_front();
          held.unlock();
          if (!next.text) replay(next, stop);
          else if (!closed) send(*next.text);
          held.lock();
          if (next.text) waiting -= next.text->size();
          if (inbox.empty() && missed) {
            missed = false;
            held.unlock();
            member.runs->caught_up(member.connection);
            held.lock();
          }
        }
      });
    inbox_wake.notify_all();
    return true;
  }
  /** All that is kept of a run, its samples in `signals` batches as they came. */
  void replay(const SharedRuns::Outgoing& all, const std::stop_token& stop) {
    json list = json::array();
    const auto samples = [&] {
      if (list.empty()) return;
      if (!closed) send(json{{"type", "signals"}, {"list", std::move(list)}, {"run", all.run}}.dump());
      list = json::array();
    };
    for (const auto& m : all.messages) {
      if (stop.stop_requested() || closed) return;
      if (m->value("type", "") == "signal") {
        list.push_back(*m);
        if (list.size() == 1000) samples();
      } else {
        samples();
        send(m->dump());
      }
    }
    samples();
  }
  std::atomic<bool> closed{false};  // the socket closed: sends are dropped
  std::mutex toolkit_mutex;
  toolkit::TargetCache target_files;
  std::string busy_toolkit;
  std::string busy_action;
  std::jthread toolkit_task;
  std::jthread machine_task;  // `engine.machine`: Podman's machine being made
  bool making_machine = false;  // guarded by toolkit_mutex
  std::jthread versions_task;  // `toolkit.versions`: asking what there is takes the network
  bool listing_versions = false;  // guarded by toolkit_mutex

  // Samples go out in batches (pb, signals): one `signals` message per 30 ms holds every sample
  // taken in that time, instead of a message each (a run as fast as it can sent ~19,000 a second
  // and the page could not keep up). Slower samples go out one by one, as they come. What a pass
  // also sends as state rides along: the newest run.progress, and the scene.patch entities merged
  // by id, a patch per kFrame of *sim* time (each stamped with its run clock), so a run as fast as
  // it can still leaves the Station's motion for a replay. Anything else sends the batch first, so
  // the order holds. The flusher sends a batch that a pause left.
  //
  // What goes to the socket waits in `outbox`, in order: a send blocks for as long as the client takes to read, and a
  // run, and what the server says to every page, go on meanwhile.
  static constexpr auto kBatch = std::chrono::milliseconds(30);
  std::mutex out;  // the batch, and the order of what goes out
  std::vector<json> batch;
  std::optional<json> progress;  // the newest run.progress of the batch
  static constexpr double kFrame = 1.0 / 30;  // s of sim time a scene.patch merges
  json patched = json::array();  // the batch's scene.patch entities since patched_from, merged by id
  std::map<std::string, std::size_t> patched_at;
  std::optional<double> patched_from, patched_t;  // the run clock of the first and last patch merged
  std::vector<json> patches;  // the batch's earlier merged patches, in order
  std::string audience;  // the run the batch is of, when others may watch it
  std::chrono::steady_clock::time_point batch_since;

  static constexpr std::size_t kUnsent = 64 * 1024 * 1024;  // bytes waiting before a run waits for its client
  static constexpr std::size_t kPrompt = 1024 * 1024;  // up to these, an emit off the run sees its message sent
  static inline thread_local const std::stop_token* on_run = nullptr;  // a run's thread: what stops its run
  std::mutex outbox_mutex;  // taken after `out`, never before it
  std::condition_variable_any outbox_wake;
  std::deque<Frame> outbox;
  Frame* shared_waits = nullptr;  // the one in it that is the shared variables (variables.remote)
  std::size_t unsent = 0;  // bytes in it and in flight
  std::uint64_t taken = 0, gone = 0;  // messages taken into it (under `out` too), and gone from it
  bool writing = false;  // one thread sends at a time: the order
  /** The first that waits, to the socket (call with `lock` on `outbox_mutex` held, and nobody `writing`). */
  void write_next(std::unique_lock<std::mutex>& lock) {
    writing = true;
    if (shared_waits == &outbox.front()) shared_waits = nullptr;
    const Frame frame = std::move(outbox.front());
    outbox.pop_front();
    lock.unlock();
    if (!closed) send(frame);
    lock.lock();
    unsent -= frame.bytes.size();
    ++gone;
    writing = false;
    outbox_wake.notify_all();
  }
  // `shared`: the shared variables, whole. Newer ones take the place of those that still wait, so a client that reads
  // nothing has one list waiting, however often Julix sends.
  void queue(Frame frame, bool shared = false) {
    std::lock_guard lock(outbox_mutex);
    unsent += frame.bytes.size();
    if (shared && shared_waits) {
      unsent -= shared_waits->bytes.size();
      *shared_waits = std::move(frame);
      return;
    }
    ++taken;
    outbox.push_back(std::move(frame));
    if (shared) shared_waits = &outbox.back();
    outbox_wake.notify_all();
  }
  // After an emit, `out` let go. A run's thread sends nothing: it goes on while the flusher does, and waits only while
  // more than kUnsent waits, until its run is stopped. Another thread returns with its message sent, unless much waits:
  // then it goes on, so the socket's thread still hears run.cancel.
  void after_emit(std::uint64_t mine) {
    std::unique_lock lock(outbox_mutex);
    if (on_run) {
      outbox_wake.wait(lock, *on_run, [this] { return unsent <= kUnsent || closed; });
      return;
    }
    while (gone < mine && unsent <= kPrompt) {
      if (writing) outbox_wake.wait(lock);
      else write_next(lock);
    }
  }
  std::jthread flusher{[this](std::stop_token stop) {
    while (!stop.stop_requested()) {
      {
        std::unique_lock lock(outbox_mutex);
        outbox_wake.wait_for(lock, stop, kBatch, [this] { return !outbox.empty() && !writing; });
      }
      {
        std::lock_guard lock(out);
        if (pending() && std::chrono::steady_clock::now() - batch_since >= kBatch) flush();
      }
      std::unique_lock lock(outbox_mutex);
      while (!stop.stop_requested() && !writing && !outbox.empty()) write_next(lock);
    }
  }};
  struct Messages;  // the page's messages' handlers (on_message)

  // What the boards say goes through here: the results of a run on one. Before `board`, which says it to its end.
  MessageResults board_results{[this](const json& m) { emit(m); },
                               [this](const std::string& why) { log("warn", why); }};
  // The boards of target.* (boards.hpp), made for the first of them; none in a program that gave none (set_boards).
  std::unique_ptr<Boards> board;
  Boards* the_board();
  void no_board(const json& msg, const char* why, const char* text);  // a target.state that refuses `msg`

  std::jthread run;  // declared last: destroyed (stopped and joined) before the rest

  ~State() {
    // Nothing more is posted here. Then stop every thread that sends, and wait out a send still in flight on another
    // thread (a broadcast's), before the batch and its mutex go. The run first: it gives its place in the queue back.
    if (member.runs) member.runs->leave(member.connection);
    run = {};
    board.reset();
    toolkit_task = {};
    machine_task = {};
    versions_task = {};
    poster = {};
    flusher = {};
    std::lock_guard held(out);
    std::unique_lock lock(outbox_mutex);
    outbox_wake.wait(lock, [this] { return !writing; });
    while (!outbox.empty()) write_next(lock);  // what the threads stopped here left
  }

  /** Send what the batch holds: one sample as itself, more as one `signals` (call with `out` held). */
  bool pending() const { return !batch.empty() || progress || !patched.empty() || !patches.empty(); }
  /** The merged patch into `patches`, stamped with the run clock of the last one in it. */
  void close_patch() {
    if (patched.empty()) return;
    json msg = {{"type", "scene.patch"}, {"entities", std::move(patched)}};
    if (patched_t) msg["t"] = *patched_t;
    patches.push_back(std::move(msg));
    patched = json::array();
    patched_at.clear();
    patched_from.reset();
    patched_t.reset();
  }
  /** To this connection, and, a message of a run others may watch (`of`, which it then names), to them. */
  void deliver(const json& msg, const std::string& of) {
    if (of.empty()) {
      if (!closed) queue(msg.dump(), msg.is_object() && msg.value("type", "") == "variables.remote");
      return;
    }
    json named = msg;
    named["run"] = of;
    const auto text = std::make_shared<const std::string>(named.dump());
    if (!closed) queue(*text);
    member.runs->send(of, named, text);
  }
  void flush() {
    if (batch.size() == 1) deliver(batch.front(), audience);
    else if (!batch.empty()) deliver(json{{"type", "signals"}, {"list", std::move(batch)}}, audience);
    batch.clear();
    close_patch();
    for (auto& p : patches) deliver(p, audience);
    patches.clear();
    if (progress) deliver(*progress, audience);
    progress.reset();
  }
  void emit(const json& given, const std::string& of = {}) {
    if (closed && of.empty()) return;  // a watched run goes on for the others
    after_emit(put(given, of));
  }
  /** What the server says to every page, from one thread: the flusher sends it, as a run's, so a page that reads
   *  nothing holds up neither the pages after it nor what is said next. */
  void tell(const json& news) {
    if (!closed) put(news, {});
  }
  /** `given` into the batch or the outbox; returns `taken` after it. */
  std::uint64_t put(const json& given, const std::string& of) {
    meshes->saw(given);
    std::optional<json> fitted;  // an older engine's schema, when the host gave one (set_schema_keys)
    if (const auto accepted = schema_keys()) fitted = fit_to_schema(given, *accepted);
    std::lock_guard lock(out);
    add(fitted ? *fitted : given, of);
    return taken;
  }
  /** `msg` into the batch, or, any other, after what the batch holds (call with `out` held). */
  void add(const json& msg, const std::string& of) {
    const std::string type = msg.is_object() ? msg.value("type", "") : "";
    if (type == "signal" || type == "run.progress" || type == "scene.patch") {
      const auto now = std::chrono::steady_clock::now();
      if (!pending()) batch_since = now;
      audience = of;  // only a run's messages are batched, and one run at a time has them
      if (type == "signal") {
        batch.push_back(msg);
      } else if (type == "run.progress") {
        progress = msg;
      } else {
        const std::optional<double> t =
            msg.contains("t") && msg["t"].is_number() ? std::optional(msg["t"].get<double>()) : std::nullopt;
        if (t && patched_from && *t - *patched_from >= kFrame) close_patch();
        if (t && !patched_from) patched_from = t;
        if (t) patched_t = t;
        for (const auto& entity : msg.value("entities", json::array())) {
          const std::string id = entity.value("id", "");
          if (auto at = patched_at.find(id); at != patched_at.end()) {
            patched[at->second].update(entity);  // later fields win
          } else {
            patched_at[id] = patched.size();
            patched.push_back(entity);
          }
        }
      }
      if (now - batch_since >= kBatch) flush();
      return;
    }
    flush();
    deliver(msg, of);
  }
  /** A piece of a file, after what the batch holds: the length of `head` as JSON in four bytes, the lowest first, that
   *  JSON, then `bytes`. */
  void emit_bytes(const json& head, const std::string& bytes) {
    const std::string text = head.dump();
    std::string frame;
    frame.reserve(4 + text.size() + bytes.size());
    for (int i = 0; i < 4; ++i) frame += static_cast<char>((text.size() >> (8 * i)) & 0xff);
    frame += text;
    frame += bytes;
    std::uint64_t mine;
    {
      std::lock_guard lock(out);
      flush();
      queue(Frame(std::move(frame), /*as_bytes=*/true));
      mine = taken;
    }
    after_emit(mine);
  }
  void log(const std::string& level, const std::string& text) {
    emit({{"type", "log"}, {"level", level}, {"text", text}});
  }
  // An error of the catalogue's (web/src/messages.ts): its words, and its id as `msg`, which the page toasts with
  // Learn more on its page
  void log(const Said& said) { emit({{"type", "log"}, {"level", "error"}, {"text", said.what()}, {"msg", said.id}}); }
  // The build this station runs from: the nearest folder above its executable with a CMakeCache.txt,
  // found at run time (no build-machine path is compiled in, pb#177).
  toolkit::HostBuild host_build() const {
    std::error_code ec;
    for (auto dir = platform::exe_path().parent_path(); !dir.empty(); dir = dir.parent_path()) {
      if (std::filesystem::is_regular_file(dir / "CMakeCache.txt", ec)) return {.source_dir = {}, .build_dir = dir};
      if (dir == dir.parent_path()) break;
    }
    return {};
  }
  std::filesystem::path repo_root() const { return toolkit::find_repo_root(info.dir); }
  ToolkitTypes loaded;  // the toolkits this station has: the groups its catalog's blocks and objects are in
  // Whether a shared station's people may hear of a toolkit: one the station has (its blocks are there to use), one of
  // Paperboat's or of the hub's own (GuestList), or one a file of the hub asks for.
  auto guests_toolkits() const {
    return [this, asked = std::optional<std::set<std::string>>()](const std::string& name) mutable {
      if (loaded.contains(name) || guest_list()->package(name)) return true;
      if (!asked) asked = packages_asked_for(shared_hub());
      return asked->contains(name);
    };
  }
  json current_toolkits(std::string_view busy_name = {}, std::string_view busy_state = {},
                        bool fetch_versions = false) {
    std::string bname(busy_name);
    std::string bstate(busy_state);
    if (bname.empty()) {
      std::lock_guard lock(toolkit_mutex);
      bname = busy_toolkit;
      bstate = busy_action;
    }
    const auto list = toolkit::list_toolkits(repo_root(), info.dir, fetch_versions);
    json all = json::parse(toolkit::toolkits_json(list, bname, bstate));
    if (!shared_station()) return all;
    json told = json::array();
    for (auto named = guests_toolkits(); auto& t : all)
      if (t.value("builtin", false) || t.value("required", false) || named(t.value("name", "")))
        told.push_back(std::move(t));
    return told;
  }
  // The targets a flow can be built for: those of the packages the station's computer has
  std::vector<toolkit::Target> installed_targets() {
    std::vector<std::filesystem::path> folders = toolkit::plugin_dirs();
    folders.push_back(toolkit::toolkits_dir(repo_root()));
    std::vector<std::string> broken;
    auto targets = target_files.read(folders, &broken);  // a watched board asks every second
    for (const auto& why : broken) log("warn", why);
    return targets;
  }
  json current_targets() {
    const auto targets = installed_targets();
    json all = json::array();
    auto named = guests_toolkits();
    for (const auto& t : targets)
      if (!shared_station() || named(t.id.substr(0, t.id.find('/')))) all.push_back(toolkit::target_json(t));
    return all;
  }
  void emit_toolkits(std::string_view busy_name = {}, std::string_view busy_state = {}, bool fetch_versions = false) {
    emit({{"type", "toolkits.status"}, {"toolkits", current_toolkits(busy_name, busy_state, fetch_versions)}});
  }
  // The station as it shows: its objects made with their references resolved. Throws PageError.
  // `report`: also send what the variables come to (variables.values), for the UI.
  void show(const json& with_station, const json& with_variables, bool report = false) {
    const bool theirs = watching();  // the scene is the watched run's: a change here doesn't paint over it
    for (const auto& m : page->show(with_station, with_live(with_variables), report))
      if (!theirs || m.value("type", "") != "scene") emit(m);
  }
};

Session::Session(const Station& station, Send send, Remote remote, Live live, SharedRuns::Member member)
    : Session(native_page(station), std::move(send), std::move(remote), std::move(live), std::move(member)) {}

Session::Session(std::unique_ptr<Page> page, Send send, Remote remote, Live live, SharedRuns::Member member)
    : state_(std::make_unique<State>(std::move(page), std::move(send), std::move(remote), std::move(live),
                                     std::move(member))) {
  auto& s = *state_;
  const PageHello parts = s.page->hello();
  json hello = {{"type", "hello"},
                {"protocol", "paperboat/0"},
                {"engine", s.info.engine},
                {"version", PAPERBOAT_VERSION},
                {"server", server_id()},  // who it is, new each start: a page on another start's stops (simplicial#395)
                {"station", parts.station_view},
                {"run", settings_json(s.info.run)},
                {"flows", parts.flows},  // the flow types a sheet may be (#9)
                {"files", true}};  // it answers file.get
  s.loaded = toolkit_types(parts.catalog);
  // without their releases: GitHub is asked for each toolkit's, and the page would wait for all of them. Toolkits… asks
  // when it opens (toolkit.versions)
  const json toolkits = s.current_toolkits();
  if (!toolkits.empty()) hello["toolkits"] = toolkits;
  if (const char* why = std::getenv(kNativeEnv); why && *why) hello["native"] = why;  // the run notch says it
  if (s.info.opened_folder) hello["workspace"] = true;  // the page says its folder (simplicial#412)
  if (s.member.runs)  // the page may watch runs (flow.watch): who it is among those who do
    hello["person"] = s.member.runs->join(s.member.connection, s.member.person,
                                          [&s](SharedRuns::Outgoing out) { return s.post(std::move(out)); });
  s.emit(hello);
  json catalog = parts.catalog;
  if (json targets = s.current_targets(); !targets.empty()) catalog["targets"] = std::move(targets);
  s.emit(catalog);
  try {
    s.show(s.station, s.variables, !s.variables.empty());  // checked at load: the starters resolve against the defaults
  } catch (const std::exception& err) {
    if (s.info.missing_imports.empty()) {
      s.log(say("simplicial.msg.show-station-failed", {{"why", err.what()}}));
    }
  }
  if (!s.variables.empty()) s.emit({{"type", "variables.load"}, {"variables", s.variables}});
  if (!s.station.is_null()) s.emit({{"type", "station.load"}, {"station", s.station}});
  // last: the starter is complete once it is here (the page opens a ?open= flow on it, #94)
  s.emit({{"type", "graph.load"}, {"graph", parts.graph}});
  if (!s.info.initial_psf.is_null() && s.info.initial_psf.is_object()) {
    s.emit({{"type", "psf.load"}, {"name", s.info.initial_psf_name}, {"psf", s.info.initial_psf}});
  }
}

std::string Session::restart_for(const PageInfo& info, const json& change) {
  const auto toolkits = [&](const char* key) {
    std::set<std::string> names;
    for (const auto& t : change.value(key, json::array()))
      if (t.value("kind", "toolkit") != "subsystem-library") names.insert(t.value("name", ""));
    return names;
  };
  const auto added = toolkits("added");
  if (added.empty()) return "";  // the blocks of one that only went stay until the station starts again
  bool takes = info.opened_folder;  // the scratchpad imports every toolkit there is
  const auto removed = toolkits("removed");
  for (const auto& name : toolkit::load_toolkit_requirements(info.dir)) {
    if (added.contains(name)) takes = true;
    else if (removed.contains(name)) return "";  // it couldn't start again without it
  }
  if (!takes) return "";
  {
    std::lock_guard lock(g_due_mutex);
    g_due = info.rebuilds ? info.dir : std::filesystem::path();
  }
  const bool busy = RunNumber::any();
  if (!busy) restart_if_due();
  return busy ? "after-runs" : "now";
}

void Session::toolkits_changed(const json& change) {
  json said = change;
  if (shared_station()) {
    auto named = state_->guests_toolkits();
    json kept = {{"added", json::array()}, {"removed", json::array()}};
    for (const char* key : {"added", "removed"})
      for (const auto& t : change.value(key, json::array()))
        if (named(t.value("name", ""))) kept[key].push_back(t);
    if (kept["added"].empty() && kept["removed"].empty()) return;
    said.update(kept);
    if (said["package"].is_object() && !named(said["package"].value("name", ""))) said["package"] = nullptr;
  }
  state_->tell({{"type", "toolkits.status"}, {"toolkits", state_->current_toolkits()}, {"changed", said}});
}

void Session::engine_event(const json& event) {
  if (const auto said = shared_station() ? for_guest(event) : std::optional(event))
    state_->tell({{"type", "engine.event"}, {"event", *said}});
}

void Session::send_message(const json& message) { state_->tell(message); }

void Session::close() {
  state_->closed = true;
  {
    std::lock_guard lock(state_->outbox_mutex);  // a run waiting for this client looks again
    state_->outbox_wake.notify_all();
  }
  if (state_->member.runs) state_->member.runs->leave(state_->member.connection);
}

Session::~Session() = default;

// The page's messages, one handler each: Session::on_message picks it by type. They run on the socket thread. A
// struct of their own, not State's members, so what a handler copies out of the state under its lock (`station`,
// `variables`) keeps its name.
struct Session::State::Messages {
  State& state;
  void graph_run(const json& msg);
  void unstarted(const json& request, const std::string& why);
  void station_set(const json& msg);
  void variables_set(const json& msg);
  void analysis_request(const json& msg);
  void workspace(const json& msg);
  void run_cancel(const json& msg);
  void run_speed(const json& msg);
  void tune_measure(const json& msg);
  void input(const json& msg);
  void station_restart(const json& msg);
  void toolkit_change(const json& msg);
  void toolkits_list(const json& msg);
  void toolkit_versions(const json& msg);
  void engine_machine(const json& msg);
  void flow_watch(const json& msg);
  void file_get(const json& msg);
  void target_watch(const json& msg);
  void target_job(const json& msg);
  void target_set(const json& msg);
  // A shared hub's board is its host's alone: says so, and false.
  bool boards_allowed(const json& msg);
};

// A run that is asked to measure and doesn't start says why, however it is left: a window waits for that answer.
void Session::State::Messages::unstarted(const json& request, const std::string& why) {
  if (const auto asked = request.find("measure"); asked != request.end() && asked->is_object())
    state.emit(not_measured(*asked, why));
}

// A message that isn't what it says (a field of the wrong type) is refused, never fatal: an exception
// that leaves this callback ends the station.
void Session::State::Messages::graph_run(const json& msg) try {
  auto& s = state;
  const std::string type = msg.value("type", "");
  const bool shared = shared_station();
  if (shared && s.live_run != 0) return unstarted(msg, "A run is in progress");  // the Run control is now Stop
  // Others watch the run of a saved flow that its page shows; such a flow has one run at a time.
  const std::string flow = msg.value("flow_file", "");
  const bool watched = s.member.runs && !flow.empty() && s.shown == flow;
  const std::string theirs = "Somebody else is running this flow";
  if (watched && s.member.runs->busy(flow, s.member.connection)) return unstarted(msg, theirs);
  if (!s.info.missing_imports.empty()) {
    std::string missing;
    for (const auto& m : s.info.missing_imports) missing += (missing.empty() ? "" : ", ") + m;
    const Said lacking = say("simplicial.msg.missing-toolkits", {{"toolkits", missing}});
    s.log(lacking);
    unstarted(msg, lacking.what());
    s.emit({{"type", "run.finished"}, {"run", s.next_run_id()}, {"status", "failed"}});
    return;
  }
  json run_station, run_variables;
  {
    std::lock_guard lock(s.mutex);
    if (msg.contains("station")) s.station = msg.at("station");
    if (msg.contains("variables")) s.variables = msg.at("variables");
    run_station = s.station;
    run_variables = s.variables;
    s.pressed.clear();  // presses from before this run don't count
    s.tuned.reset();  // nor changes to the variables from before it
    s.speed.reset();  // nor a speed asked of an earlier run
    s.measure.reset();
  }
  run_variables = s.with_live(run_variables);  // the run takes Julix's values as they are now
  const std::string id = s.next_run_id();
  const int number = ++s.runs;
  auto tune_now = [&s]() -> std::optional<json> {
    std::optional<json> tuned;
    {
      std::lock_guard lock(s.mutex);
      if (const auto ask = std::exchange(s.measure, std::nullopt)) return json{{"measure", *ask}};
      tuned = std::exchange(s.tuned, std::nullopt);
    }
    if (tuned) tuned = s.with_live(*tuned);
    return tuned;
  };
  auto speed_now = [&s]() -> std::optional<double> {
    std::lock_guard lock(s.mutex);
    return std::exchange(s.speed, std::nullopt);
  };
  s.live_run.set(number);
  auto keys_now = [&s] {
    std::lock_guard lock(s.mutex);
    auto down = s.keys;
    down.merge(s.pressed);
    s.pressed.clear();
    return down;
  };
  // one thing at a time: what a board does stops too, and has said its end
  if (s.board) s.board->stop();
  // Stop and join the previous run before starting this one. A new jthread starts as soon as it
  // is constructed, while the old one may still be emitting or pruning the cache.
  if (s.run.joinable()) {
    s.run.request_stop();
    s.run.join();
  }
  {  // the other windows' word went to the previous run alone, and so would their letting go
    std::lock_guard lock(s.mutex);
    for (const auto& key : std::exchange(s.elsewhere, {})) s.keys.erase(key);
    // and every control starts where its block says
    std::erase_if(s.keys, [](const auto& key) { return !toolkit::control_node(key).empty(); });
  }
  // What stops the run: its thread's own stop, or anyone who may (SharedRuns::stop).
  std::stop_source stopper;
  std::unique_ptr<Claimed> claimed;
  if (watched) {
    SharedRuns::Controls controls{.speed =
                                      [&s](double asked) {
                                        std::lock_guard lock(s.mutex);
                                        s.speed = asked;
                                      },
                                  .input =
                                      [&s](const std::string& key, bool down) {
                                        s.press(key, down);
                                        std::lock_guard lock(s.mutex);
                                        if (down) s.elsewhere.insert(key);
                                        else s.elsewhere.erase(key);
                                      },
                                  .set = [&s](const std::string& node, double value) { s.set(node, value); }};
    if (!s.member.runs->claim(flow, id, s.member.connection, stopper, std::move(controls))) {
      s.live_run.set(0);  // somebody else's got there first: this connection has no run
      return unstarted(msg, theirs);
    }
    claimed = std::make_unique<Claimed>(*s.member.runs, id);
  }
  const std::string others = watched ? id : std::string();  // the run's id in what it says, when others hear it
  s.run_id = id;
  s.run_flow = flow;
  s.moved = s.shown && *s.shown != flow;
  // A record of this run (#277), when the CLI asked for one.
  std::optional<RunRecord> record;
  if (auto meta = record_meta_from_env()) {
    json tools = json::array();
    try {
      tools = s.current_toolkits();
    } catch (...) {
      // the record is still worth keeping without the toolkit list
    }
    json request = {{"graph", msg.value("graph", json::object())},
                    {"variables", run_variables},
                    {"settings", msg.value("settings", json::object())}};
    if (!run_station.is_null()) request["station"] = run_station;
    try {  // what the run goes with: the station's defaults, and graph.run's overrides
      request["settings"] = settings_json(with_overrides(s.info.run, msg.value("settings", json())));
    } catch (...) {
      // an invalid setting fails the run; the record still says what was asked
    }
    record.emplace(std::move(*meta), s.info.engine, std::move(request), std::move(tools));
  }
  // Its results (simplicial#465): every run spools them in the engine's cache, the last few kept.
  std::shared_ptr<RunResults> run_results;
  try {
    ResultsStart start = s.results_start(msg, id, run_station, run_variables);
    // computed by a station's module (a page that never rebuilds: Paperboat's station host), with nothing from a live
    // client
    start.guaranteed = !s.info.rebuilds && (!s.live || s.live().empty());
    try {
      start.settings = settings_json(with_overrides(s.info.run, msg.value("settings", json())));
    } catch (...) {
      start.settings = msg.value("settings", json::object());  // an invalid setting fails the run, said by it
    }
    run_results = std::make_shared<RunResults>(std::move(start));
  } catch (const std::exception& err) {
    s.log("warn", std::string("this run's results are not kept: ") + err.what());
  }
  {
    std::lock_guard lock(s.mutex);
    s.results = run_results;
    s.shown_run = {};  // the page shows this one now
    if (run_results && !s.keys.empty()) run_results->key_held();  // still down from before
    if (msg.contains("measure")) {  // a run to measure a PID's plant: the swing comes where it would have ended
      s.measuring = msg.at("measure");
      s.measure = s.measuring;
      (*s.measure)["alone"] = true;
      if (run_results) run_results->live_input();  // and it isn't the flow's own
    }
  }
  const json by = s.member.runs ? s.member.runs->who(s.member.connection) : json();
  auto turn = shared ? std::make_unique<SharedTurn>(by) : nullptr;
  if (turn && turn->queued) {
    json queued = {{"type", "run.queued"}, {"run", id}};
    if (!turn->after.is_null()) queued["after"] = turn->after;
    if (watched) queued.update({{"flow", flow}, {"by", by}});
    s.emit(queued, others);
  }
  s.run = std::jthread([&s, id, number, turn = std::move(turn), graph = s.graph_with_flow_folder(msg),
                        station = run_station, variables = run_variables, keys_now, tune_now, speed_now,
                        settings = msg.value("settings", json()), record = std::move(record), results = run_results,
                        opened = s.opened(), flow, by, others, stopper,
                        claimed = std::move(claimed)](std::stop_token own) mutable {
    const std::stop_callback forwarded(own, [stopper]() mutable { stopper.request_stop(); });
    const std::stop_token stop = stopper.get_token();
    State::on_run = &stop;
    // A finished run as it is said: who stopped it, when someone did; then the flow is free.
    auto finish = [&s, &others, &claimed](json said) {
      json unanswered;
      {
        std::lock_guard lock(s.mutex);
        unanswered = std::exchange(s.measuring, json::object());
        s.measure.reset();
      }
      if (unanswered.contains("id"))  // asked as the run ended, or its station's module is from before 0.16.0
        s.emit(not_measured(unanswered, "The run ended before the plant was measured"));
      if (claimed) {
        if (const json who = s.member.runs->stopper(others); !who.is_null()) said["stopped_by"] = who;
      }
      s.emit(said, others);
      claimed.reset();
    };
    if (turn && !turn->wait(stop)) {
      s.live_run.end(number);
      finish({{"type", "run.finished"}, {"run", id}, {"status", "cancelled"}});
      return;
    }
    std::optional<toolkit::OpenedFolder> reads;  // its blocks' WebAssembly plugins read the page's folder, if any
    if (opened) reads.emplace(*opened);
    std::optional<HubOnly> inside;  // a shared hub's run takes its files from the hub alone
    if (!s.hub.empty()) inside.emplace(s.hub);
    std::optional<toolkit::OutputRule> writes;  // and its blocks write only where the hub's people may save
    if (shared_station()) writes.emplace(save_as_guests_do);
    bool results_said = false;
    auto emit = [&s, number, &record, &results, &results_said, &others, &flow, &by, &finish](const json& m) {
      // a block set variables (#166): later runs of this flow start from them
      if (m.value("type", "") == "variables.patch" && !s.moved) {
        std::lock_guard lock(s.mutex);
        for (json* list : {&s.variables, s.tuned ? &*s.tuned : nullptr}) {
          if (!list || !list->is_array()) continue;
          for (auto& v : *list)
            if (const auto it = m.at("values").find(v.value("name", std::string{}));
                it != m.at("values").end() && !v.contains("expr"))
              v["value"] = *it;
        }
      }
      if (record) {
        try {
          record->add(m);
        } catch (const std::exception& err) {
          s.log(say("simplicial.msg.run-record-failed", {{"why", err.what()}}));
          record.reset();  // one error, not one per message
        }
      }
      if (results) {
        results->add(m);
        if (!results->error().empty() && !results_said) {
          results_said = true;
          s.log("warn", "this run's results are not kept: " + results->error());
        }
      }
      if (m.value("type", "").starts_with("tune.")) {  // nobody else's who watches the run
        if (m.value("type", "") == "tune.measured") {
          std::lock_guard lock(s.mutex);
          if (s.measuring.value("id", "") == m.value("id", "")) s.measuring = json::object();
        }
        return s.emit(m);
      }
      if (m.value("type", "") == "run.finished") {  // before the UI hears it: its next edit is not a tuning
        s.live_run.end(number);
        if (results)
          for (const auto& warning : results->warnings()) s.log("warn", warning);
        json said = m;
        if (results && results->finished())  // where its results are kept, for Save results… (simplicial#466)
          said["results"] = results->summary();
        finish(std::move(said));
        return;
      }
      if (!others.empty() && m.value("type", "") == "run.started") {
        json said = m;
        said.update({{"flow", flow}, {"by", by}});
        s.emit(said, others);
        return;
      }
      s.emit(m, others);
    };
    // its samples to its results as they are, and to the page as `signal` messages
    const Records sink = results ? Records([sample = results->records(),
                                            as_messages = as_signal_messages(emit)](std::span<const Sample> samples) {
      sample(samples);
      as_messages(samples);
    })
                                 : Records(nullptr);
    const std::function<void(const RunDataSource&)> report =
        results ? std::function<void(const RunDataSource&)>(
                      [results](const RunDataSource& source) { results->add_source(source); })
                : nullptr;
    const LiveRun live{.keys = keys_now,
                       .tune = tune_now,
                       .speed = speed_now,
                       .paced = true,
                       .report_source = report,
                       .read_series = series_reader(report)};
    s.page->run(id, graph, station, variables, settings, emit, sink, live, stop);
    s.live_run.end(number);  // a page that said no end
  });
} catch (const std::exception& err) {
  unstarted(msg, std::string("The run didn't start: ") + err.what());
  throw;  // said as any message that is refused
}

void Session::State::Messages::station_set(const json& msg) {
  auto& s = state;
  // An edit on the Station page: check it, keep it, and show it.
  try {
    const json edited = msg.at("station");
    json kept;
    {
      std::lock_guard lock(s.mutex);
      kept = s.variables;
    }
    s.show(edited, kept);
    std::lock_guard lock(s.mutex);
    s.station = edited;
  } catch (const std::exception& err) {
    s.log(say("simplicial.msg.invalid-station", {{"why", err.what()}}));
  }
}

void Session::State::Messages::variables_set(const json& msg) {
  auto& s = state;
  const std::string type = msg.value("type", "");
  // Another client's live variables (Julix; Squero MX before it): share them through the server, not
  // this session's flow. They are read-only in the Variables card.
  if (const std::string source = msg.value("source", ""); !source.empty()) {
    // they go into every person's run, and the app that has them runs on the host's computer
    if (shared_station()) return s.log(say("simplicial.msg.host-only", {{"what", "share live variables"}}));
    if (s.remote) s.remote(msg.value("variables", json::array()), source);
    return;
  }
  // The variables changed (#36): check them, keep them, and show the station they shape.
  try {
    const json edited = msg.at("variables");
    // While a board runs the flow the page shows, its program takes the tunable ones' values.
    if (s.board && s.board->busy() && !s.moved) {
      s.emit({{"type", "variables.values"}, {"values", s.page->values(s.with_live(edited))}});
      {
        std::lock_guard lock(s.mutex);
        s.variables = edited;
      }
      s.board->variables(s.with_live(edited));
      return;
    }
    // During a run (#75), of the flow the page shows or of another's on it: the run owns the scene, so it isn't shown
    // again. Keep the list for the next run and, when the run is this one's and of this flow, hand it to it: it takes
    // the tunable variables' values. Another flow's variables are no run's but its own.
    const bool tunes = s.live_run != 0 && !s.moved;
    if (tunes || s.watching()) {
      s.emit({{"type", "variables.values"}, {"values", s.page->values(s.with_live(edited))}});
      std::lock_guard lock(s.mutex);
      s.variables = edited;
      if (tunes) s.tuned = edited;
      if (tunes && s.results) s.results->live_input();  // tuned during the run: its results aren't guaranteed
      return;
    }
    json kept;
    {
      std::lock_guard lock(s.mutex);
      kept = s.station;
    }
    s.show(kept, edited, true);
    std::lock_guard lock(s.mutex);
    s.variables = edited;
  } catch (const PageError& err) {
    if (err.kind == PageError::Kind::variables)
      s.emit({{"type", "variables.values"}, {"values", json::object()}, {"error", err.what()}, {"at", err.where}});
    s.log(say("simplicial.msg.invalid-variables", {{"why", err.what()}}));
  } catch (const std::exception& err) {
    s.log(say("simplicial.msg.invalid-variables", {{"why", err.what()}}));
  }
}

// tune.measure and tune.stop: this connection's run takes them between two steps, as it takes a changed variable.
// A tune.stop when the page shows another flow too: its window goes with its flow, and says Stop after the other's name.
void Session::State::Messages::tune_measure(const json& msg) {
  auto& s = state;
  const bool stops = msg.value("type", "") == "tune.stop";
  std::unique_lock lock(s.mutex);
  if (s.live_run == 0 || (s.moved && !stops)) {
    lock.unlock();
    if (!stops) s.emit(not_measured(msg, "Nothing runs that this PID is in: start the run first"));
    return;
  }
  // a run that was started to measure stays one, whatever is asked before it has taken that
  const bool alone = s.measure && s.measure->is_object() && s.measure->value("alone", false);
  s.measure = stops ? json() : msg;
  if (alone) {
    if (stops) *s.measure = {{"stop", true}};
    (*s.measure)["alone"] = true;
  }
  if (stops) return;
  s.measuring = msg;
  if (s.results) s.results->live_input();  // its PID was moved during the run: its results aren't guaranteed
}

void Session::State::Messages::analysis_request(const json& msg) {
  auto& s = state;
  // Linear algebra on a handful of blocks: answered here, between socket messages.
  // ponytail: on the socket thread; a worker per request if an analysis gets slow.
  json kept_station, kept_variables;
  {
    std::lock_guard lock(s.mutex);
    kept_station = s.station;
    kept_variables = s.variables;
  }
  std::optional<toolkit::OpenedFolder> reads;  // as a run's blocks do
  if (const auto opened = s.opened()) reads.emplace(*opened);
  json request = msg;
  request["graph"] = s.graph_with_flow_folder(msg);
  // a window sends the variables it has, the flow's: Julix's go under them, as in a run
  if (request.contains("variables")) request["variables"] = s.with_live(request["variables"]);
  json answer = s.page->analyse(request, kept_station, s.with_live(kept_variables));
  // tune.request comes here too. A station's module of before 0.16.0 takes it for an analysis it doesn't have.
  if (msg.value("type", "") == "tune.request" && answer.value("type", "") != "tune.result")
    answer = {{"type", "tune.result"},
              {"id", msg.value("id", "")},
              {"pid", msg.value("pid", "")},
              {"error", "This station was built with a Simplicial that can't tune a PID yet: build it again"}};
  s.emit(std::move(answer));
}

void Session::State::Messages::workspace(const json& msg) {
  auto& s = state;
  // The folder the page has open (simplicial#412): the next run's WebAssembly plugins read it, read-only, in the
  // scratchpad. None, or one that isn't a folder here: they read nothing.
  if (s.info.opened_folder) {
    const json named = msg.value("folder", json());
    const std::string given = named.is_string() ? named.get<std::string>() : std::string();
    std::error_code ec;
    const std::filesystem::path path = given;
    std::lock_guard lock(s.mutex);
    s.folder = path.is_absolute() && std::filesystem::is_directory(path, ec) ? path.lexically_normal()
                                                                             : std::filesystem::path();
  }
}

void Session::State::Messages::flow_watch(const json& msg) {
  auto& s = state;
  const std::string flow = msg.value("flow", "");
  // the same flow by another name (Save, Save as): this connection's run goes with it
  if (msg.value("renamed", false) && !s.moved) {
    s.run_flow = flow;
    if (s.member.runs) s.member.runs->rename(s.run_id, flow);
  }
  s.shown = flow;
  const auto kept = kept_run(msg.value("results", ""));
  s.shown_run = kept ? RunHold(*kept) : RunHold();
  s.moved = flow != s.run_flow;
  if (s.member.runs) s.member.runs->watch(s.member.connection, flow);
}

// `run`: the one to stop, this connection's own when it names none.
void Session::State::Messages::run_cancel(const json& msg) {
  auto& s = state;
  const std::string named = msg.value("run", "");
  // what a board is doing stops with the same message, and before its run has an id
  if (s.board && s.board->busy() && (named.empty() || named == s.board->run()) && s.board->cancel()) return;
  const bool own = named.empty() || named == s.run_id;
  // a run others watch: stopped through them, so its end says who
  if (s.member.runs && s.member.runs->stop(own ? s.run_id : named, s.member.connection)) return;
  if (own) s.run.request_stop();
}

void Session::State::Messages::run_speed(const json& msg) {
  auto& s = state;
  // The speed changed during a run (#219): the run takes it at its next frame and answers with
  // a run.speed of its own. Between runs there is nothing to change (the next graph.run brings
  // its speed): ignored, as a change that crossed the run's end on the wire.
  double asked = 0;
  try {
    asked = checked_speed(msg.contains("speed") ? msg.at("speed") : json());
  } catch (const std::invalid_argument& err) {
    s.log(say("simplicial.msg.request", {{"why", std::string("run.speed: ") + err.what()}}));
    return;
  }
  // another's run is its starter's to change, from any window of theirs
  if (const std::string named = msg.value("run", ""); !named.empty() && named != s.run_id) {
    if (s.member.runs)
      s.member.runs->control(named, s.member.connection, [asked](const auto& run_of) { run_of.speed(asked); });
    return;
  }
  if (s.live_run == 0) return;
  std::lock_guard lock(s.mutex);
  s.speed = asked;
}

Boards* Session::State::the_board() {
  if (board) return board.get();
  MakeBoards& make = boards_maker();
  if (!make) return nullptr;
  BoardsHost host;
  host.emit = [this](const json& m) { board_results.says(m); };
  host.written = [this](const std::string& id, json settings) { board_results.written(id, std::move(settings)); };
  host.log = [this](const std::string& level, const std::string& text) { log(level, text); };
  host.targets = [this] { return installed_targets(); };
  // A board's job counts as a run while it is under way, so that a station that starts again by itself waits for it
  // (#1001): the restart would end a run on the board, and cut a program that is being sent in half.
  host.counted = [] {
    auto job = std::make_shared<RunNumber>();
    job->set(1);
    return std::shared_ptr<void>(job);
  };
  host.sending = [] { return std::shared_ptr<void>(std::make_shared<std::shared_lock<std::shared_mutex>>(g_sending)); };
  board = make(std::move(host));
  return board.get();
}

void Session::State::no_board(const json& msg, const char* why, const char* text) {
  emit({{"type", "target.state"},
        {"on", msg.value("on", msg.value(json::json_pointer("/settings/on"), std::string()))},
        {"state", "ready"},
        {"plugged", false},
        {"refused", {{"why", why}, {"text", text}}}});
}

bool Session::State::Messages::boards_allowed(const json& msg) {
  if (!shared_station()) return true;
  state.no_board(msg, "host", "The board is plugged into the host's computer: only the host can run a flow on it.");
  return false;
}

void Session::State::Messages::target_watch(const json& msg) {
  if (!boards_allowed(msg)) return;
  const std::string on = msg.value("on", "");
  if (Boards* boards = state.the_board()) boards->watch(on, msg.value("port", ""));
  else if (!on.empty()) state.no_board(msg, "flow", "this station can't run a flow on a board");
}

// target.run, target.upload and target.end.
void Session::State::Messages::target_job(const json& msg) {
  auto& s = state;
  if (!boards_allowed(msg)) return;
  Boards* const boards = s.the_board();
  if (!boards) return s.no_board(msg, "flow", "this station can't run a flow on a board");  // nothing else stops
  const std::string type = msg.value("type", "");
  BoardJob job;
  job.kind = type == "target.run"      ? BoardJob::Kind::run
             : type == "target.upload" ? BoardJob::Kind::upload
                                       : BoardJob::Kind::end;
  if (job.kind == BoardJob::Kind::end) {
    job.on = msg.value("on", "");
    job.port = msg.value("port", "");
  } else {
    try {
      job.settings = with_overrides(s.info.run, msg.value("settings", json()));
    } catch (const std::invalid_argument& err) {
      return s.emit({{"type", "target.state"},
                     {"on", msg.value(json::json_pointer("/settings/on"), std::string())},
                     {"state", "ready"},
                     {"plugged", false},
                     {"refused", {{"why", "flow"}, {"text", err.what()}}}});
    }
    job.on = job.settings.on;
    job.port = job.settings.port;
    job.graph = s.graph_with_flow_folder(msg);
    {
      std::lock_guard lock(s.mutex);
      if (msg.contains("station")) s.station = msg.at("station");
      if (msg.contains("variables")) s.variables = msg.at("variables");
      job.station = s.station;
      job.variables = s.variables;
    }
    job.variables = s.with_live(job.variables);
    job.spec = s.page->station();
    if (job.kind == BoardJob::Kind::upload) job.confirmed = msg.value("controls", json());
    // from the flow's own path alone: what a flow file says of folders is nobody's to write beside
    const std::filesystem::path file = msg.value("flow_file", s.page->initial_flow.string());
    job.name = file.stem().string();
    if (file.is_absolute()) job.beside = file.parent_path();
    job.id = s.next_run_id();
    ++s.runs;
    s.run_flow = msg.value("flow_file", "");
    s.moved = s.shown && *s.shown != s.run_flow;
    if (job.kind == BoardJob::Kind::run) {
      try {
        ResultsStart start = s.results_start(msg, job.id, job.station, job.variables);
        start.settings = settings_json(job.settings);
        s.board_results.next(std::move(start));
      } catch (const std::exception& err) {
        s.log("warn", std::string("this run's results are not kept: ") + err.what());
      }
    }
  }
  if (s.run.joinable()) {  // one thing at a time: a simulation stops
    s.run.request_stop();
    s.run.join();
  }
  boards->start(std::move(job));
}

void Session::State::Messages::target_set(const json& msg) {
  auto& s = state;
  if (!boards_allowed(msg) || !s.board || s.moved) return;
  s.board->set(msg.value("node", ""), msg.value("setting", ""), msg.value("value", 0.0));
}

// read by Key and Switch blocks
void Session::State::Messages::input(const json& msg) {
  auto& s = state;
  const std::string key = msg.value("key", "");
  const bool down = msg.value("down", false);
  // a control's, which is set to a number instead of going down and up
  std::optional<double> value;
  if (const auto it = msg.find("value"); it != msg.end() && it->is_number()) value = it->get<double>();
  // a run on a board takes it too; on a shared station there is no board, so a guest reaches none
  if (s.board && !key.empty()) {
    if (value) s.board->control(key, *value);
    else s.board->key(key, down);
  }
  if (const std::string named = msg.value("run", ""); !named.empty() && named != s.run_id) {
    if (s.member.runs)
      s.member.runs->control(named, s.member.connection, [&](const auto& run_of) {
        if (value) run_of.set(key, *value);
        else run_of.input(key, down);
      });
    return;
  }
  if (value) s.set(key, *value);
  else s.press(key, down);
}

void Session::State::Messages::station_restart(const json& /*msg*/) {
  auto& s = state;
  if (RunNumber::any()) return s.log(say("simplicial.msg.restart-waits"));  // it would end it, whoever's it is
  s.log("info", "restarting station…");
  const auto dir = s.info.rebuilds ? s.info.dir : std::filesystem::path();  // a station host's page only relaunches
  if (const auto module = station_module_path(); !s.info.rebuilds && module_is_behind(module, s.info.dir))
    s.log(say("simplicial.msg.module-behind", {{"command", module_build_command(module, s.info.dir)}}));
  {
    std::lock_guard lock(g_due_mutex);
    g_asked = true;
    if (std::exchange(g_starting, true)) return;  // the one under way is it
  }
  start_again(dir, std::chrono::milliseconds(50));
}

void Session::State::Messages::toolkit_change(const json& msg) {
  auto& s = state;
  const std::string type = msg.value("type", "");
  const std::string name = msg.value("name", "");
  const std::string version = msg.value("version", "");
  if (name.empty()) {
    s.log(say("simplicial.msg.request", {{"why", type + ": toolkit name is required"}}));
    return;
  }
  const std::string busy = type == "toolkit.install" ? "installing" : "uninstalling";
  {
    std::lock_guard lock(s.toolkit_mutex);
    s.busy_toolkit = name;
    s.busy_action = busy;
  }
  s.toolkit_task = std::jthread([&s, type, name, version, busy]() {
    s.emit_toolkits();
    auto logger = [&s](std::string_view level, std::string_view line) { s.log(std::string(level), std::string(line)); };
    toolkit::ToolkitResult res;
    if (type == "toolkit.install") res = toolkit::install_toolkit(name, version, s.repo_root(), s.host_build(), logger);
    else res = toolkit::uninstall_toolkit(name, s.repo_root(), s.host_build(), logger);
    if (!res.ok) s.log(say("simplicial.msg.toolkit-failed", {{"why", res.message}}));
    {
      std::lock_guard lock(s.toolkit_mutex);
      s.busy_toolkit.clear();
      s.busy_action.clear();
    }
    s.emit_toolkits();
    if (type != "toolkit.install" || !res.ok) return;
    // told like one from anywhere else where the station starts again by itself for it
    const json toolkits = s.current_toolkits();
    std::string installed;
    for (const auto& t : toolkits)
      if (t.value("name", "") == name) installed = t.value("version", "");
    json change = {{"added", json::array({{{"kind", "toolkit"}, {"name", name}, {"version", installed}}})},
                   {"removed", json::array()},
                   {"package", nullptr},
                   {"from", "simplicial"}};
    if (const auto when = Session::restart_for(s.info, change); !when.empty()) {
      change["restart"] = when;
      s.emit({{"type", "toolkits.status"}, {"toolkits", toolkits}, {"changed", change}});
    }
  });
}

// `engine.machine`: Podman's virtual machine made, on the user's key (never otherwise): `paperboat runtime machine init`
// on a thread of its own, each line it prints sent back as a `machine.progress`, and at its end a `machine.done`.
void Session::State::Messages::engine_machine(const json& /*msg*/) {
  auto& s = state;
  const auto say_event = [&s](json event) { s.emit({{"type", "engine.event"}, {"event", std::move(event)}}); };
  {
    std::lock_guard lock(s.toolkit_mutex);
    if (s.machine_task.joinable() && s.making_machine) return;  // one at a time: its lines are coming
    s.making_machine = true;
  }
  s.machine_task = std::jthread([&s, say_event](std::stop_token stop) {
    const std::filesystem::path cli = StationManager::paperboat_cli();
    std::string last_error;
    int code = 127;
    if (!cli.empty()) {
      code = ProcessRunner::run_stream(
          {cli.string(), "runtime", "machine", "init"}, {}, {},
          [&](std::string_view, std::string_view line) {
            if (line.empty()) return;
            last_error = std::string(line);
            say_event({{"event", "machine.progress"}, {"line", std::string(line)}});
          },
          stop, /*background=*/true);
    }
    json done = {{"event", "machine.done"}, {"ok", code == 0}};
    if (code != 0)
      done["error"] = cli.empty()          ? "paperboat isn't installed, or isn't on the PATH (PAPERBOAT_BIN)"
                      : last_error.empty() ? "paperboat runtime machine init failed (exit " + std::to_string(code) + ")"
                                           : last_error;
    {
      std::lock_guard lock(s.toolkit_mutex);
      s.making_machine = false;
    }
    say_event(done);
  });
}

void Session::State::Messages::toolkits_list(const json& /*msg*/) { state.emit_toolkits(); }

void Session::State::Messages::toolkit_versions(const json& /*msg*/) {
  auto& s = state;
  {
    std::lock_guard lock(s.toolkit_mutex);
    if (s.listing_versions) return;  // one at a time: its answer is coming
    s.listing_versions = true;
  }
  s.versions_task = std::jthread([&s]() {
    s.emit_toolkits(/*busy_name=*/{}, /*busy_state=*/{}, /*fetch_versions=*/true);
    std::lock_guard lock(s.toolkit_mutex);
    s.listing_versions = false;
  });
}

void Session::State::Messages::file_get(const json& msg) {
  auto& s = state;
  const auto name = msg.at("name").get<std::string>();
  const auto at = msg.value("at", std::uint64_t{0});
  try {
    const auto piece = s.meshes->read(name, at);
    s.emit_bytes({{"type", "file"}, {"name", name}, {"at", at}, {"size", piece.size}}, piece.bytes);
  } catch (const std::runtime_error& err) {
    s.emit({{"type", "file"}, {"name", name}, {"error", err.what()}});
  }
}

void Session::on_message(const std::string& text) try {
  using Handler = void (State::Messages::*)(const json&);
  // As a web route's guest_allowed (answer, page_state.cpp): in a shared hub a message is the host's unless it says a
  // person of the hub may send it. `what` ends "Only the host can …"; none for one the page sends by itself.
  struct Message {
    Handler handle;
    bool guest_allowed = false;
    const char* what = nullptr;
  };
  static const std::unordered_map<std::string_view, Message> messages = {
      {"graph.run", {&State::Messages::graph_run, true}},
      {"station.set", {&State::Messages::station_set, true}},
      {"variables.set", {&State::Messages::variables_set, true}},  // with a `source` it is the host's
      {"analysis.request", {&State::Messages::analysis_request, true}},
      {"tune.request", {&State::Messages::analysis_request, true}},
      {"tune.measure", {&State::Messages::tune_measure, true}},
      {"tune.stop", {&State::Messages::tune_measure, true}},
      {"workspace", {&State::Messages::workspace}},  // names a folder of the host's computer for a run to read
      {"run.cancel", {&State::Messages::run_cancel, true}},
      {"run.speed", {&State::Messages::run_speed, true}},
      {"input", {&State::Messages::input, true}},
      {"flow.watch", {&State::Messages::flow_watch, true}},
      {"file.get", {&State::Messages::file_get, true}},  // only what the station's meshes are in (mesh_files.hpp)
      // guest_allowed: each answers a guest itself, with target.state's `refused`
      {"target.watch", {&State::Messages::target_watch, true}},
      {"target.run", {&State::Messages::target_job, true}},
      {"target.upload", {&State::Messages::target_job, true}},
      {"target.end", {&State::Messages::target_job, true}},
      {"target.set", {&State::Messages::target_set, true}},
      {"station.restart", {&State::Messages::station_restart, false, "restart the station"}},
      {"toolkit.install", {&State::Messages::toolkit_change, false, "install toolkits"}},
      {"toolkit.uninstall", {&State::Messages::toolkit_change, false, "remove toolkits"}},
      {"toolkits.list", {&State::Messages::toolkits_list, true}},
      {"toolkit.versions", {&State::Messages::toolkit_versions, true}},
      {"engine.machine", {&State::Messages::engine_machine, false, "set up Podman"}},
  };
  const json msg = json::parse(text, nullptr, /*allow_exceptions=*/false);
  const std::string type = msg.is_object() ? msg.value("type", "") : "";
  const auto it = messages.find(type);
  if (it == messages.end()) return state_->log("warn", "unknown message: " + type);
  const Message& message = it->second;
  if (!message.guest_allowed && shared_station()) {
    if (message.what) state_->log(say("simplicial.msg.host-only", {{"what", message.what}}));
    return;
  }
  std::optional<HubOnly> inside;  // what a message has made or checked here, too
  if (!state_->hub.empty()) inside.emplace(state_->hub);
  std::optional<toolkit::OutputRule> writes;
  if (shared_station()) writes.emplace(save_as_guests_do);
  (State::Messages{*state_}.*message.handle)(msg);
} catch (const std::exception& err) {
  state_->log(say("simplicial.msg.bad-message", {{"why", err.what()}}));
}

json load_json(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot open " + path.string());
  return json::parse(in);
}

}  // namespace paperboat::core
