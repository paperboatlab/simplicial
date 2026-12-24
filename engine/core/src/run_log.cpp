#include "paperboat/core/run_log.hpp"

#include <algorithm>
#include <utility>

namespace paperboat::core {

using json = nlohmann::json;

namespace {

// About what a message takes in memory, several times its length on the wire.
std::size_t weight(const json& value) {
  std::size_t n = sizeof(json);
  if (value.is_string()) n += value.get_ref<const std::string&>().size();
  else if (value.is_object())
    for (auto it = value.begin(); it != value.end(); ++it) n += 64 + it.key().size() + weight(*it);  // a map's node
  else if (value.is_array())
    for (const auto& one : value) n += weight(one);
  return n;
}

std::string channel(const json& signal) { return signal.value("node", "") + "\n" + signal.value("port", ""); }

// `later`'s patch with what `earlier`'s moved and it didn't: the scene as after both.
json both(const json& earlier, const json& later) {
  json entities = earlier.value("entities", json::array());
  std::map<std::string, std::size_t> at;
  for (std::size_t i = 0; i < entities.size(); ++i) at[entities[i].value("id", "")] = i;
  for (const auto& e : later.value("entities", json::array())) {
    const auto [it, added] = at.try_emplace(e.value("id", ""), entities.size());
    if (added) entities.push_back(e);
    else entities[it->second].update(e);
  }
  json out = later;
  out["entities"] = std::move(entities);
  return out;
}

}  // namespace

void RunLog::add(const json& message) {
  const std::string type = message.value("type", "");
  if (type == "signals") {
    const auto& list = message.at("list");
    std::map<std::string, std::size_t> last_of;  // each signal's last sample here: what it reads now
    for (std::size_t i = 0; i < list.size(); ++i) last_of[channel(list[i])] = i;
    for (std::size_t i = 0; i < list.size(); ++i) sample(list[i], last_of[channel(list[i])] == i);
    return;
  }
  if (type == "signal") {
    json one = message;
    one.erase("run");  // a batch names the run once
    sample(one, true);
    return;
  }
  if (type == "scene.patch") return frame(message);
  Entry entry{.at = ++said_, .bytes = weight(message), .message = std::make_shared<const json>(message)};
  const std::string node = message.value("node", "");
  if (type == "log" || type == "metric" || type == "monitor.state") {
    auto& lines = lines_[type == "metric" ? type + "\n" + node + "\n" + message.value("series", "") : type];
    other_bytes_ += entry.bytes;
    lines.push_back(std::move(entry));
    if (lines.size() > limits_.lines) {
      other_bytes_ -= lines.front().bytes;
      lines.pop_front();
    }
    return;
  }
  if (type == "run.queued" || type == "run.started") return last("start", std::move(entry));  // the later one says it
  if (type == "scene") {  // the first one is what the moves start from
    if (!latest_.contains("scene first")) return last("scene first", std::move(entry));
    return last("scene", std::move(entry));
  }
  if (type == "variables.patch") {
    if (const auto before = latest_.find(type); before != latest_.end()) {
      json merged = message;
      json values = before->second.message->value("values", json::object());
      values.update(message.value("values", json::object()));
      merged["values"] = std::move(values);
      entry.bytes = weight(merged);
      entry.message = std::make_shared<const json>(std::move(merged));
    }
    return last(type, std::move(entry));
  }
  last(node.empty() ? type : type + "\n" + node + "\n" + message.value("port", ""), std::move(entry));
}

void RunLog::last(const std::string& key, Entry entry) {
  auto& kept = latest_[key];
  other_bytes_ += entry.bytes - kept.bytes;  // unsigned, and right either way
  kept = std::move(entry);
}

void RunLog::sample(const json& signal, bool newest) {
  auto& s = signals_[channel(signal)];
  const bool keep = s.seen++ % s.every == 0;
  const std::uint64_t at = ++said_;
  if (!keep && !newest) return;  // nothing to copy
  const Entry entry{.at = at, .bytes = weight(signal), .message = std::make_shared<const json>(signal)};
  if (newest) s.newest = entry;
  if (!keep) return;
  s.kept.push_back(entry);
  signal_bytes_ += entry.bytes;
  if (s.kept.size() > limits_.points) thin(s);
  if (signal_bytes_ > limits_.signal_bytes)
    for (auto& [key, one] : signals_)
      if (one.kept.size() > 1) thin(one);
}

// Every other sample goes, and from now one in twice as many is kept: the whole span stays, as a Scope's does.
void RunLog::thin(Signal& signal) {
  std::size_t n = 0;
  for (std::size_t i = 0; i < signal.kept.size(); ++i) {
    if (i % 2 == 0) signal.kept[n++] = std::move(signal.kept[i]);
    else signal_bytes_ -= signal.kept[i].bytes;
  }
  signal.kept.resize(n);
  signal.every *= 2;
}

void RunLog::frame(const json& patch) {
  const auto merge = [](Entry& into, const Entry& from) {  // `from` came after
    auto merged = std::make_shared<const json>(both(*into.message, *from.message));
    into = {.at = from.at, .bytes = weight(*merged), .message = std::move(merged)};
  };
  Entry entry{.at = ++said_, .bytes = weight(patch), .message = std::make_shared<const json>(patch)};
  const std::size_t added = entry.bytes;
  if (in_last_ > 0 && in_last_ < frame_every_) {
    frame_bytes_ -= frames_.back().bytes;
    merge(frames_.back(), entry);
    frame_bytes_ += frames_.back().bytes;
    ++in_last_;
    return;
  }
  frames_.push_back(std::move(entry));
  frame_bytes_ += added;
  in_last_ = 1;
  if (frames_.size() <= limits_.frames && (frame_bytes_ <= limits_.frame_bytes || frames_.size() < 3)) return;
  // past the budget: each pair of neighbours becomes one, and from now a frame holds twice as many
  std::size_t n = 0;
  for (std::size_t i = 0; i < frames_.size(); i += 2) {
    if (i + 1 < frames_.size()) merge(frames_[i], frames_[i + 1]);
    frames_[n++] = std::move(frames_[i]);
  }
  if (frames_.size() % 2 == 0) in_last_ += frame_every_;  // the last pair: a full one and the new one
  frames_.resize(n);
  frame_every_ *= 2;
  frame_bytes_ = 0;
  for (const auto& f : frames_) frame_bytes_ += f.bytes;
}

std::vector<RunLog::Message> RunLog::messages(std::uint64_t after) const {
  std::vector<const Entry*> all;
  for (const auto& [key, s] : signals_) {
    for (const auto& e : s.kept) all.push_back(&e);
    if (s.newest.message && (s.kept.empty() || s.kept.back().at != s.newest.at)) all.push_back(&s.newest);
  }
  for (const auto& e : frames_) all.push_back(&e);
  for (const auto& [key, lines] : lines_)
    for (const auto& e : lines) all.push_back(&e);
  for (const auto& [key, e] : latest_) all.push_back(&e);
  std::erase_if(all, [after](const Entry* e) { return e->at <= after; });
  std::ranges::sort(all, {}, [](const Entry* e) { return e->at; });
  std::vector<Message> out;
  out.reserve(all.size());
  for (const Entry* e : all) out.push_back(e->message);
  return out;
}

std::size_t RunLog::bytes() const { return signal_bytes_ + frame_bytes_ + other_bytes_; }

}  // namespace paperboat::core
