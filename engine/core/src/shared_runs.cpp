#include "paperboat/core/shared_runs.hpp"

#include <algorithm>
#include <utility>

#include "paperboat/core/server.hpp"

namespace paperboat::core {

using Clock = std::chrono::steady_clock;

namespace {

// What those who watch a run hear of its starter: gone, in how long it stops unless their person is back; else back.
nlohmann::json starter(const std::string& run, std::optional<Clock::time_point> until) {
  nlohmann::json out = {{"type", "run.starter"}, {"run", run}};
  if (until) out["stops_in"] = std::max(0.0, std::chrono::duration<double>(*until - Clock::now()).count());
  return out;
}

// A run's end, to one who came to the flow after it: it says `past`, the run being no news to it.
void past(std::vector<RunLog::Message>& messages) {
  for (auto& m : messages)
    if (m->value("type", "") == "run.finished") {
      nlohmann::json said = *m;
      said["past"] = true;
      m = std::make_shared<const nlohmann::json>(std::move(said));
    }
}

}  // namespace

SharedRuns::SharedRuns(std::chrono::milliseconds grace, std::size_t unsent, std::size_t kept)
    : grace_(grace), unsent_(unsent), kept_bytes_(kept), timer_([this](std::stop_token stop) {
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
    post(id, run, std::make_shared<const std::string>(starter(id, run.until).dump()), run.log.said());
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
  if (it == connections_.end() || it->second.flow == flow) return;
  it->second.flow = flow;
  behind_.erase(connection);
  replay(connection, it->second, {}, true);
  reckon();
}

// Its flow's run so far, or else the flow's last run, unless the connection started it: it has that already. One that
// fell behind on that very run gets it from where it did.
void SharedRuns::replay(const std::string& connection, const Connection& to, const Missed& missed, bool came) const {
  for (const auto& [id, run] : runs_) {
    if (run.flow != to.flow) continue;
    if (run.connection == connection) return;
    const bool resumed = id == missed.run;
    auto messages = run.log.messages(resumed ? missed.after : 0);
    // whether the starter is there; one that fell behind may have missed either word of it
    if (run.until != Clock::time_point::max() && (run.until || resumed))
      messages.push_back(std::make_shared<const nlohmann::json>(starter(id, run.until)));
    to.post({.run = id, .messages = std::move(messages)});
    return;
  }
  if (const auto it = last_.find(to.flow); it != last_.end() && it->second.connection != connection) {
    const Last& last = it->second;
    auto messages = last.log.messages(last.run == missed.run ? missed.after : 0);
    if (came) past(messages);
    to.post({.run = last.run, .messages = std::move(messages)});
  }
}

void SharedRuns::caught_up(const std::string& connection) {
  std::lock_guard lock(mutex_);
  const auto missed = behind_.extract(connection);
  const auto it = connections_.find(connection);
  if (!missed.empty() && it != connections_.end()) replay(connection, it->second, missed.mapped());
}

void SharedRuns::leave(const std::string& connection) {
  std::lock_guard lock(mutex_);
  behind_.erase(connection);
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

std::size_t SharedRuns::running() const {
  std::lock_guard lock(mutex_);
  return runs_.size();
}

bool SharedRuns::claim(const std::string& flow, const std::string& run, const std::string& connection,
                       std::stop_source stop, Controls controls) {
  std::lock_guard lock(mutex_);
  const auto starter = connections_.find(connection);
  if (starter == connections_.end() || std::ranges::any_of(runs_, [&](const auto& r) { return r.second.flow == flow; }))
    return false;
  last_.erase(flow);
  runs_[run] = {.flow = flow,
                .connection = connection,
                .person = starter->second.person,
                .stop = std::move(stop),
                .controls = std::move(controls),
                .log = {},
                .until = std::nullopt};
  return true;
}

void SharedRuns::post(const std::string& id, const Run& run, const std::shared_ptr<const std::string>& text,
                      std::uint64_t after) {
  for (const auto& [connection, c] : connections_)
    if (c.flow == run.flow && connection != run.connection && !behind_.contains(connection) && !c.post({.text = text}))
      behind_[connection] = {.run = id, .after = after};
}

void SharedRuns::send(const std::string& run, const nlohmann::json& message,
                      const std::shared_ptr<const std::string>& text) {
  std::lock_guard lock(mutex_);
  const auto it = runs_.find(run);
  if (it == runs_.end()) return;
  const std::uint64_t after = it->second.log.said();  // where one that does not take it goes on from
  it->second.log.add(message);
  if (const auto results = message.find("results"); results != message.end() && results->is_object())
    if (const auto kept = kept_run(results->value("run", ""))) it->second.results = RunHold(*kept);
  post(run, it->second, text, after);
}

void SharedRuns::release(const std::string& run) {
  std::shared_ptr<Session> gone;  // let go of after the lock
  std::lock_guard lock(mutex_);
  const auto it = runs_.find(run);
  if (it == runs_.end()) return;
  const std::string connection = it->second.connection;
  last_[it->second.flow] = {.run = run,
                            .connection = connection,
                            .log = std::move(it->second.log),
                            .at = ++ended_,
                            .results = std::move(it->second.results)};
  runs_.erase(it);
  std::size_t bytes = 0;
  for (const auto& [flow, last] : last_) bytes += last.log.bytes();
  while (bytes > kept_bytes_ && !last_.empty()) {
    const auto oldest = std::ranges::min_element(last_, {}, [](const auto& l) { return l.second.at; });
    bytes -= oldest->second.log.bytes();
    last_.erase(oldest);
  }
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
  if (it == runs_.end()) {  // it has ended: its flow's last run goes with the flow
    const auto was = std::ranges::find_if(last_, [&](const auto& l) { return l.second.run == run; });
    if (was == last_.end() || was->first == flow) return;
    auto moved = last_.extract(was);
    moved.key() = flow;
    last_.erase(flow);
    last_.insert(std::move(moved));
    return;
  }
  it->second.flow = flow;
  last_.erase(flow);
  for (const auto& [id, c] : connections_)
    if (c.flow == flow && id != it->second.connection) {
      behind_.erase(id);  // it gets all of this one
      replay(id, c, {});
    }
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
  last_.clear();
}

}  // namespace paperboat::core
