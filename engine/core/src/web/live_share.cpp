#include "live_share.hpp"

#include <algorithm>
#include <chrono>
#include <map>
#include <mutex>
#include <string>

#include "paperboat/toolkit/platform.hpp"

namespace paperboat::core::web {

namespace shares = paperboat::shares;

namespace {
std::mutex seen_lock;
struct Seen {
  fs::path root;
  std::chrono::steady_clock::time_point at;
  std::optional<shares::Share> share;
} seen;
}  // namespace

std::optional<shares::Share> share_of(const fs::path& root, bool now) {
  {
    std::lock_guard lock(seen_lock);
    if (!now && seen.root == root && std::chrono::steady_clock::now() - seen.at < std::chrono::seconds(2))
      return seen.share;
  }
  // not held for this: a share that doesn't answer keeps the finding for a second
  auto found = shares::find(platform::runtime_dir(), root);
  if (found && std::ranges::find(found->live["simplicial"], "psf") == found->live["simplicial"].end()) found.reset();
  std::lock_guard lock(seen_lock);
  seen = {root, std::chrono::steady_clock::now(), found};
  return found;
}

ix::HttpResponsePtr pass_to_share(const shares::Share& share, const ix::HttpRequestPtr& request) {
  const auto answer = shares::pass_on(share, {request->method,
                                              "/simplicial" + request->uri,
                                              {request->headers.begin(), request->headers.end()},
                                              request->body});
  if (answer.status == 503) {  // gone: the next look is a new one
    std::lock_guard lock(seen_lock);
    seen = {};
  }
  const auto header = [&](const std::string& name) {
    const auto found = answer.headers.find(name);
    return found == answer.headers.end() ? std::string() : found->second;
  };
  auto response = respond(answer.status, header("content-type"), answer.body);
  if (const std::string cache = header("cache-control"); !cache.empty()) response->headers["Cache-Control"] = cache;
  return response;
}

}  // namespace paperboat::core::web
