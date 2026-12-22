#include "paperboat/core/shared_runs.hpp"

#include <algorithm>
#include <utility>

#include "paperboat/core/server.hpp"

namespace paperboat::core {

using Clock = std::chrono::steady_clock;

namespace {

// What those who watch a run hear of its starter: gone, in how long it stops unless their person is back; else back.
std::shared_ptr<const std::string> starter(const std::string& run, std::optional<Clock::time_point> until) {
  nlohmann::json out = {{"type", "run.starter"}, {"run", run}};
  if (until) out["stops_in"] = std::max(0.0, std::chrono::duration<double>(*until - Clock::now()).count());
  return std::make_shared<const std::string>(out.dump());
}

}  // namespace

SharedRuns::SharedRuns(std::chrono::milliseconds grace)
    : grace_(grace), timer_([this](std::stop_token stop) {
        std::unique_lock lock(mutex_);
        while (!stop.stop_requested()) {
          const auto next = due();
          if (!next) {
            changed_.wait(lock, stop, [this] { return due().has_value(); });
            continue;
          }
          changed_.wait_until(lock, stop, *next, [this, &next] { return due() != next; });
          std::vector<std::stop_source> over;
          for (auto& [id, run] : runs_)
            if (run.until && *run.until <= Clock::now()) {
              over.push_back(run.stop);
              run.until = Clock::time_point::max();  // once: it is on its way out
            }
          lock.unlock();
          for (auto& source : over) source.request_stop();
          lock.lock();
        }
      }) {}

std::optional<Clock::time_point> SharedRuns::due() const {
  std::optional<Clock::time_point> next;
  for (const auto& [id, run] : runs_)
    if (run.until && *run.until != Clock::time_point::max() && (!next || *run.until < *next)) next = run.until;
  return next;
}

// A run is held by the connection that started it, or by one of its person's that shows its flow (a reload's).
void SharedRuns::reckon() {
  for (auto& [id, run] : runs_) {
    const bool held = connections_.contains(run.connection) || std::ranges::any_of(connections_, [&](const auto& c) {
                        return c.second.person.key == run.person.key && c.second.flow == run.flow;
                      });
    if (held != run.until.has_value() || run.until == Clock::time_point::max()) continue;  // as it was, or ending
    if (held) run.until.reset();
    else run.until = Clock::now() + grace_;
    if (run.said) post(run, starter(id, run.until));
  }
  changed_.notify_all();
}

nlohmann::json SharedRuns::shown(const Person& person) const {
  nlohmann::json out = {{"person", people_.at(person.key)}};
  if (!person.name.empty()) out["name"] = person.name;
  if (person.color > 0) out["color"] = person.color;
  return out;
}

std::string SharedRuns::join(const std::string& connection, const Person& person, Post post) {
  std::lock_guard lock(mutex_);
  const auto [it, added] = people_.try_emplace(person.key, "p" + std::to_string(people_.size() + 1));
  connections_[connection] = {.person = person, .post = std::move(post), .flow = {}};
  return it->second;
}

void SharedRuns::watch(const std::string& connection, const std::string& flow) {
  std::lock_guard lock(mutex_);
  const auto it = connections_.find(connection);
  if (it == connections_.end()) return;
  it->second.flow = flow;
  for (const auto& [id, run] : runs_)
    if (run.flow == flow && run.connection != connection && run.said) {
      it->second.post(run.said);
      if (run.until && run.until != Clock::time_point::max()) it->second.post(starter(id, run.until));
    }
  reckon();
}

void SharedRuns::leave(const std::string& connection) {
  std::lock_guard lock(mutex_);
  if (connections_.erase(connection) > 0) reckon();
}

nlohmann::json SharedRuns::who(const std::string& connection) const {
  std::lock_guard lock(mutex_);
  const auto it = connections_.find(connection);
  return it == connections_.end() ? nlohmann::json() : shown(it->second.person);
}

std::string SharedRuns::next_run() {
  std::lock_guard lock(mutex_);
  return "run-" + std::to_string(++runs_made_);
}

bool SharedRuns::busy(const std::string& flow, const std::string& connection) const {
  std::lock_guard lock(mutex_);
  return std::ranges::any_of(runs_,
                             [&](const auto& r) { return r.second.flow == flow && r.second.connection != connection; });
}

bool SharedRuns::claim(const std::string& flow, const std::string& run, const std::string& connection,
                       std::stop_source stop, Controls controls) {
  std::lock_guard lock(mutex_);
  const auto starter = connections_.find(connection);
  if (starter == connections_.end() || std::ranges::any_of(runs_, [&](const auto& r) { return r.second.flow == flow; }))
    return false;
  runs_[run] = {.flow = flow,
                .connection = connection,
                .person = starter->second.person,
                .stop = std::move(stop),
                .controls = std::move(controls),
                .said = nullptr,
                .until = std::nullopt};
  return true;
}

void SharedRuns::post(const Run& run, const std::shared_ptr<const std::string>& text) const {
  for (const auto& [id, c] : connections_)
    if (c.flow == run.flow && id != run.connection) c.post(text);
}

void SharedRuns::send(const std::string& run, const std::shared_ptr<const std::string>& text) {
  std::lock_guard lock(mutex_);
  if (const auto it = runs_.find(run); it != runs_.end()) post(it->second, text);
}

void SharedRuns::announce(const std::string& run, const std::shared_ptr<const std::string>& text) {
  std::lock_guard lock(mutex_);
  const auto it = runs_.find(run);
  if (it == runs_.end()) return;
  it->second.said = text;
  post(it->second, text);
}

void SharedRuns::release(const std::string& run) {
  std::shared_ptr<Session> gone;  // let go of after the lock
  std::lock_guard lock(mutex_);
  const auto it = runs_.find(run);
  if (it == runs_.end()) return;
  const std::string connection = it->second.connection;
  runs_.erase(it);
  const bool more = std::ranges::any_of(runs_, [&](const auto& r) { return r.second.connection == connection; });
  if (const auto kept = kept_.find(connection); !more && kept != kept_.end()) {
    gone = std::move(kept->second);
    kept_.erase(kept);
  }
  changed_.notify_all();
}

void SharedRuns::rename(const std::string& run, const std::string& flow) {
  std::lock_guard lock(mutex_);
  const auto it = runs_.find(run);
  if (it == runs_.end()) return;
  it->second.flow = flow;
  for (auto& [id, c] : connections_)
    if (c.flow == flow && id != it->second.connection && it->second.said) c.post(it->second.said);
  reckon();
}

bool SharedRuns::stop(const std::string& run, const std::string& connection) {
  std::stop_source source(std::nostopstate);
  {
    std::lock_guard lock(mutex_);
    const auto it = runs_.find(run);
    const auto asker = connections_.find(connection);
    if (it == runs_.end() || asker == connections_.end()) return false;
    if (asker->second.flow != it->second.flow && asker->second.person.key != it->second.person.key) return false;
    it->second.stopper = shown(asker->second.person);
    source = it->second.stop;
  }
  source.request_stop();
  return true;
}

nlohmann::json SharedRuns::stopper(const std::string& run) const {
  std::lock_guard lock(mutex_);
  const auto it = runs_.find(run);
  return it == runs_.end() ? nlohmann::json() : it->second.stopper;
}

bool SharedRuns::control(const std::string& run, const std::string& connection,
                         const std::function<void(const Controls&)>& apply) {
  std::lock_guard lock(mutex_);  // held: the run, and so its session, stays while it is changed
  const auto it = runs_.find(run);
  const auto asker = connections_.find(connection);
  if (it == runs_.end() || asker == connections_.end() || asker->second.person.key != it->second.person.key)
    return false;
  apply(it->second.controls);
  return true;
}

void SharedRuns::keep(const std::string& connection, std::shared_ptr<Session> session) {
  std::lock_guard lock(mutex_);
  if (std::ranges::any_of(runs_, [&](const auto& r) { return r.second.connection == connection; }))
    kept_[connection] = std::move(session);
}  // `session`, not kept, is let go of after the lock

void SharedRuns::revoke(const std::string& key) {
  if (key.empty()) return;  // a station that isn't shared: nobody signs out of it
  std::vector<std::stop_source> over;
  {
    std::lock_guard lock(mutex_);
    for (const auto& [id, run] : runs_)
      if (run.person.key == key) over.push_back(run.stop);
  }
  for (auto& source : over) source.request_stop();
}

void SharedRuns::clear() {
  std::map<std::string, std::shared_ptr<Session>> left;
  std::lock_guard lock(mutex_);
  left.swap(kept_);
}

}  // namespace paperboat::core
