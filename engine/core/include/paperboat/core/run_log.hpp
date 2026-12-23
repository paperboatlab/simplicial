#pragma once

// What a run said, kept for whoever comes to its flow late, falls behind, or looks after it has ended: as much as a
// page keeps of one (web/src/traces.ts, replay.ts). A signal's samples and the scene's moves cover the whole run, more
// coarsely as they grow; its log, metrics and monitors' changes keep the newest; of what only says how things stand,
// the last word.

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace paperboat::core {

class RunLog {
 public:
  using Message = std::shared_ptr<const nlohmann::json>;
  struct Limits {
    std::size_t points = 20000;                  // a signal's samples
    std::size_t signal_bytes = 64 * 1024 * 1024;  // all signals'
    std::size_t frames = 20000;                  // the scene's moves
    std::size_t frame_bytes = 64 * 1024 * 1024;
    std::size_t lines = 1000;  // log lines, and a series' points, and monitor changes
  };

  RunLog() = default;
  explicit RunLog(Limits limits) : limits_(limits) {}

  /** A message of the run as it goes out. A `signals` batch is its signals. */
  void add(const nlohmann::json& message);
  /** What is kept of what was said after the place `after` (said()), in the order it was said: by default all of it.
   *  The messages are shared: taking them costs little. */
  std::vector<Message> messages(std::uint64_t after = 0) const;
  /** The place of what was said last: what is added from now on has a later one. */
  std::uint64_t said() const { return said_; }
  /** About the memory that what is kept takes. */
  std::size_t bytes() const;

 private:
  struct Entry {
    std::uint64_t at = 0;  // its place in what was said
    std::size_t bytes = 0;
    Message message;
  };
  struct Signal {
    std::vector<Entry> kept;  // one sample in `every`
    Entry newest;             // and the last one, which says what it reads now
    std::size_t every = 1;
    std::size_t seen = 0;
  };

  Limits limits_;
  std::uint64_t said_ = 0;
  std::map<std::string, Signal> signals_;  // by node and port
  std::size_t signal_bytes_ = 0;
  std::vector<Entry> frames_;  // scene.patch, each of `frame_every_` of them
  std::size_t frame_every_ = 1;
  std::size_t in_last_ = 0;  // patches the last frame holds
  std::size_t frame_bytes_ = 0;
  std::map<std::string, std::deque<Entry>> lines_;
  std::map<std::string, Entry> latest_;
  std::size_t other_bytes_ = 0;  // of lines_ and latest_

  void sample(const nlohmann::json& signal, bool newest);
  void thin(Signal& signal);
  void frame(const nlohmann::json& patch);
  void last(const std::string& key, Entry entry);
};

}  // namespace paperboat::core
