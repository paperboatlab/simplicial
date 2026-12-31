#pragma once

// The runs that more than one connection sees (a shared hub's people, or one person's windows): which flow each
// connection shows, the one run such a flow has, who else hears it, who may stop or change it, how long it outlives the
// connection that started it, and what is kept of it for whoever comes late, falls behind, or looks after its end. It
// knows no socket: a connection is a function that queues a message for it.

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "paperboat/core/results.hpp"
#include "paperboat/core/run_log.hpp"

namespace paperboat::core {

class MeshFiles;
class Session;

// Who a connection is: the session the gateway says it is of (paperboat#777). A station that isn't shared has one
// person, with no key and no name.
struct Person {
  std::string key;
  std::string name;
  int color = 0;
};

class SharedRuns {
 public:
  // What a connection is to send: a message as it is, or (no `text`) what is kept of the run `run`, all of it or what
  // the connection missed.
  struct Outgoing {
    std::shared_ptr<const std::string> text{};
    std::string run{};
    std::vector<RunLog::Message> messages{};
  };
  // Queues it for a connection, never sends it here: whoever runs does not wait for whoever watches. False for a `text`
  // it did not take, the connection having `unsent()` bytes waiting: it says caught_up() once it has sent them.
  using Post = std::function<bool(Outgoing out)>;
  // What only its starter changes in a run as it goes.
  struct Controls {
    std::function<void(double speed)> speed;
    std::function<void(const std::string& key, bool down)> input;
    std::function<void(const std::string& node, double value)> set;  // one of its Board's controls
  };

  // A connection's place among those who see each other's runs; `runs` null: nobody else sees its. `meshes`: what the
  // station's pages read its meshes from, the same for all of them; null: the connection has its own.
  struct Member {
    SharedRuns* runs = nullptr;
    std::string connection;
    Person person;
    std::shared_ptr<MeshFiles> meshes = nullptr;
  };

  // `grace`: how long a run goes on after the connection that started it has gone, unless its person comes back.
  // `unsent`: the bytes a connection may have waiting before it gets no more until it has sent them. `kept`: what the
  // flows' finished runs may take, all of them.
  explicit SharedRuns(std::chrono::milliseconds grace = std::chrono::seconds(30), std::size_t unsent = 4 * 1024 * 1024,
                      std::size_t kept = 256 * 1024 * 1024);
  ~SharedRuns() = default;
  SharedRuns(const SharedRuns&) = delete;
  SharedRuns& operator=(const SharedRuns&) = delete;

  /** A connection is here. Returns who it is to the others (`hello.person`): one person's connections are one. */
  std::string join(const std::string& connection, const Person& person, Post post);
  /** The flow the connection shows now ("": none that is saved): it gets what that flow's run said so far, or its
   *  last one said, and hears the rest, if the run is another connection's. */
  void watch(const std::string& connection, const std::string& flow);
  void leave(const std::string& connection);
  /** The connection as others see it: {person, name?, color?}; null when it has left. */
  nlohmann::json who(const std::string& connection) const;

  /** A run's id, this station's own count: no two runs of its connections share one. */
  std::string next_run();
  /** Whether `flow` has a run another connection started. */
  bool busy(const std::string& flow, const std::string& connection) const;
  /** How many runs are going: a connection that leaves doesn't end its own. */
  std::size_t running() const;
  /** `flow`'s run is `run`, started by `connection`, until release(). False when it has one already. */
  bool claim(const std::string& flow, const std::string& run, const std::string& connection, std::stop_source stop,
             Controls controls);
  /** A message of the run, `text` as `message` goes out: kept, and to everyone who shows its flow, but the connection
   *  that started it, which sends its own. */
  void send(const std::string& run, const nlohmann::json& message, const std::shared_ptr<const std::string>& text);
  /** The run has ended: what it said is its flow's last run, until the flow runs again. */
  void release(const std::string& run);
  std::size_t unsent() const { return unsent_; }
  /** The connection has sent all that waited: it gets what it was not given meanwhile, as it is kept, from where it
   *  fell behind; all that is kept, when that run is no longer its flow's. */
  void caught_up(const std::string& connection);
  /** The run's flow is saved under another name: it is that flow's run now. */
  void rename(const std::string& run, const std::string& flow);

  /** `connection` asks to stop `run`: anyone who shows its flow may, and its starter's person. */
  bool stop(const std::string& run, const std::string& connection);
  /** Who stopped it, as who() says them; null: nobody did. */
  nlohmann::json stopper(const std::string& run) const;
  /** `apply` to the run's controls, if `connection` is of the person who started it. */
  bool control(const std::string& run, const std::string& connection,
               const std::function<void(const Controls&)>& apply);

  /** The connection has closed: its session is kept while a run it started goes on, else let go. The session's
   *  deleter must not delete it on the calling thread: release() lets go of it from the run's own. */
  void keep(const std::string& connection, std::shared_ptr<Session> session);
  /** A person signed out: their runs stop now. */
  void revoke(const std::string& key);
  /** Every kept session and run is let go (the server stops). */
  void clear();

 private:
  struct Connection {
    Person person;
    Post post;
    std::string flow;
  };
  struct Run {
    std::string flow;
    std::string connection;  // that started it
    Person person;           // and whose it is
    std::stop_source stop;
    Controls controls;
    RunLog log;
    nlohmann::json stopper = nullptr;
    std::optional<std::chrono::steady_clock::time_point> until;  // when it stops, its starter not being there
    RunHold results = {};  // from its end on, for those who show it when its starter doesn't
  };
  struct Missed {  // where a connection fell behind
    std::string run;
    std::uint64_t after = 0;  // the place in the run's log before the first it did not take
  };
  struct Last {  // a flow's run that has ended
    std::string run;
    std::string connection;  // that started it, and has it already
    RunLog log;
    std::uint64_t at = 0;  // the oldest goes first
    RunHold results = {};
  };

  mutable std::mutex mutex_;  // never held while sending or waiting
  std::chrono::milliseconds grace_;
  std::size_t unsent_;
  std::size_t kept_bytes_;
  std::uint64_t ended_ = 0;
  int runs_made_ = 0;
  std::map<std::string, std::string> people_;  // key → the person as others know them: "p1"
  std::map<std::string, Connection> connections_;
  std::map<std::string, Run> runs_;  // by run id
  std::map<std::string, Last> last_;  // by flow
  std::map<std::string, Missed> behind_;  // connections that get nothing until they have caught up
  std::map<std::string, std::shared_ptr<Session>> kept_;  // by connection
  std::condition_variable_any changed_;

  nlohmann::json shown(const Person& person) const;  // with `mutex_` held, as the four below
  void post(const std::string& id, const Run& run, const std::shared_ptr<const std::string>& text, std::uint64_t after);
  // `came`: the connection has just come to the flow, so a run that is over by then is past to it.
  void replay(const std::string& connection, const Connection& to, const Missed& missed, bool came = false) const;
  void reckon();
  std::optional<std::chrono::steady_clock::time_point> due() const;

  std::jthread timer_;  // declared last: stopped before what it reads goes
};

}  // namespace paperboat::core
