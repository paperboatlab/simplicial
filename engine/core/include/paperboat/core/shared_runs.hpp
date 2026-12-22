#pragma once

// The runs that more than one connection sees (a shared hub's people, or one person's windows): which flow each
// connection shows, the one run such a flow has, who else hears it, who may stop or change it, and how long it outlives
// the connection that started it. It knows no socket: a connection is a function that queues a message for it.

#include <chrono>
#include <condition_variable>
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

namespace paperboat::core {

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
  // Queues a message for a connection, never sends it here: whoever runs does not wait for whoever watches.
  using Post = std::function<void(std::shared_ptr<const std::string> text)>;
  // What only its starter changes in a run as it goes.
  struct Controls {
    std::function<void(double speed)> speed;
    std::function<void(const std::string& key, bool down)> input;
  };

  // A connection's place among those who see each other's runs; `runs` null: nobody else sees its.
  struct Member {
    SharedRuns* runs = nullptr;
    std::string connection;
    Person person;
  };

  // `grace`: how long a run goes on after the connection that started it has gone, unless its person comes back.
  explicit SharedRuns(std::chrono::milliseconds grace = std::chrono::seconds(30));
  ~SharedRuns() = default;
  SharedRuns(const SharedRuns&) = delete;
  SharedRuns& operator=(const SharedRuns&) = delete;

  /** A connection is here. Returns who it is to the others (`hello.person`): one person's connections are one. */
  std::string join(const std::string& connection, const Person& person, Post post);
  /** The flow the connection shows now ("": none that is saved): it hears that flow's run, if another's. */
  void watch(const std::string& connection, const std::string& flow);
  void leave(const std::string& connection);
  /** The connection as others see it: {person, name?, color?}; null when it has left. */
  nlohmann::json who(const std::string& connection) const;

  /** A run's id, this station's own count: no two runs of its connections share one. */
  std::string next_run();
  /** Whether `flow` has a run another connection started. */
  bool busy(const std::string& flow, const std::string& connection) const;
  /** `flow`'s run is `run`, started by `connection`, until release(). False when it has one already. */
  bool claim(const std::string& flow, const std::string& run, const std::string& connection, std::stop_source stop,
             Controls controls);
  /** To everyone who shows the run's flow, but the connection that started it, which sends its own. */
  void send(const std::string& run, const std::shared_ptr<const std::string>& text);
  /** The same, and kept for whoever comes to the flow later (run.queued, then run.started). */
  void announce(const std::string& run, const std::shared_ptr<const std::string>& text);
  void release(const std::string& run);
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
  /** Every kept session is let go (the server stops). */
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
    std::shared_ptr<const std::string> said;  // run.queued or run.started, as the others heard it
    nlohmann::json stopper = nullptr;
    std::optional<std::chrono::steady_clock::time_point> until;  // when it stops, its starter not being there
  };

  mutable std::mutex mutex_;  // never held while sending or waiting
  std::chrono::milliseconds grace_;
  int runs_made_ = 0;
  std::map<std::string, std::string> people_;  // key → the person as others know them: "p1"
  std::map<std::string, Connection> connections_;
  std::map<std::string, Run> runs_;  // by run id
  std::map<std::string, std::shared_ptr<Session>> kept_;  // by connection
  std::condition_variable_any changed_;

  nlohmann::json shown(const Person& person) const;  // with `mutex_` held, as the three below
  void post(const Run& run, const std::shared_ptr<const std::string>& text) const;
  void reckon();
  std::optional<std::chrono::steady_clock::time_point> due() const;

  std::jthread timer_;  // declared last: stopped before what it reads goes
};

}  // namespace paperboat::core
