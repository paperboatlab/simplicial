// /__paperboat/pbr/…: the results service (paperboat's docs/pbr/api.md) for the page. What the page asks goes to
// paperboatd's service by paperboat::pbr::Relay, which knows one folder: the one this window has open. Every route that
// reads or writes a .pbr is the service's; here is only what the page, or a shared hub's guest, may do with it.

#include "page_server.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include <paperboat/pbr/relay.hpp>

#include "paperboat/core/examples.hpp"
#include "paperboat/core/remote.hpp"
#include "paperboat/core/results.hpp"
#include "paperboat/toolkit/platform.hpp"

namespace paperboat::core::web {

namespace {

namespace pbr = paperboat::pbr;

// The folder or hub that is open, and what is never written in it: an example, and for a guest what hub.toml says is
// a package, and a hub inside the hub (guest_readonly). A hidden folder, as .paperboat, is no .pbr's place: the service
// refuses it. To `read` no right to write is asked for, and what a guest may not write isn't looked up.
std::optional<pbr::Relay::Open> opened(const std::string& guest_of, bool read) {
  GatewayContext gateway;
  gateway.hub_id = guest_of;
  const fs::path root = guest_of.empty() ? opened_root() : shared_root(gateway);
  if (root.empty()) return std::nullopt;
  pbr::Relay::Open open{root, !read && !examples::inside(root)};
  if (!open.write) return open;
  for (const fs::path& examples : examples::roots()) {
    const std::string in = canonical_or_normal(examples).lexically_relative(root).generic_string();
    if (!in.empty() && in != "." && !in.starts_with("..")) open.readonly_paths.push_back(in);
  }
  if (!guest_of.empty()) {
    if (const auto hosts = guest_readonly(root))
      open.readonly_paths.insert(open.readonly_paths.end(), hosts->begin(), hosts->end());
    else open.write = false;
  }
  return open;
}

// What a relay may do: beside the folder that is open, Save results… reads a run that Simplicial keeps. A guest saves only
// runs of the share, by the name run.finished gave them; with no folder of its own a share's runs are the host's too,
// and they reach none.
pbr::Relay::Options options_of(const std::string& guest_of, bool read) {
  pbr::Relay::Options options;
  options.open = [guest_of, read] { return opened(guest_of, read); };
  if (guest_of.empty() || !share_home().empty()) options.spool = results_spool();
  options.runs_by_name = !guest_of.empty();
  return options;
}

// The relays of this computer's page, and those for the guests of each hub, one to read and one to write: another right on
// the same folder is another root of the service's.
class Relays {
 public:
  pbr::Relay& of(const std::string& guest_of, bool read) {
    const std::lock_guard lock(mutex_);
    auto& relay = relays_[{guest_of, read}];
    if (!relay)
      relay = std::make_unique<pbr::Relay>(pbr::Client(platform::runtime_dir() / "pbr.sock", start_paperboatd),
                                           options_of(guest_of, read));
    return *relay;
  }

 private:
  std::mutex mutex_;
  std::map<std::pair<std::string, bool>, std::unique_ptr<pbr::Relay>> relays_;
};

}  // namespace

Route pbr_route(int port) {
  const auto relays = std::make_shared<Relays>();
  const auto relayed = [relays, port](const Ask& a) {
    if (a.gateway.active && shared_root(a.gateway).empty()) return refuse(403, say("simplicial.msg.not-this-folder"));
    pbr::Relay::Request request{
        .method = a.request->method, .target = a.request->uri, .headers = {}, .body = a.request->body};
    request.port = static_cast<std::uint16_t>(port);
    for (const auto& [name, value] : a.request->headers) {
      std::string low = name;
      std::ranges::transform(low, low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      request.headers[low] = value;
    }
    if (a.gateway.active) request.person = a.gateway.person_name;
    if (a.events) request.headers["accept"] = "text/event-stream";  // as a page's EventSource asked
    const bool read = request.method == "GET" || request.method == "HEAD";
    const auto answer = std::make_shared<pbr::ServiceAnswer>(
        relays->of(a.gateway.active ? a.gateway.hub_id : "", read).answer(request));
    if (a.path == kPbrEvents && answer->status == 200) {
      if (a.events) {
        *a.events = answer;
        return respond(200, "", "");
      }
      // a page's socket that could not open asks, and learns that it is to try again
      auto no = respond(426, "text/plain; charset=utf-8", "An event stream is read over a WebSocket.");
      no->headers["Upgrade"] = "websocket";
      return no;
    }
    auto out = respond(answer->status, "", "");
    out->headers.clear();
    for (const auto& [name, value] : answer->headers)
      if (name != "content-length" && name != "trailer")
        out->headers[name] = value;  // it goes in chunks, with none after
    if (a.request->method != "HEAD" && answer->status != 204 && answer->status != 304)
      out->stream = [answer](const std::function<bool(const std::string&)>& send) {
        for (std::string piece; answer->next(piece);)
          if (!send(piece)) return false;
        return true;
      };
    return out;
  };
  return {pbr::Relay::kRoute, Match::prefix, Guard::here, relayed, true};
}

EventRelay::EventRelay(std::shared_ptr<pbr::ServiceAnswer> events, std::shared_ptr<ix::WebSocket> page)
    : events_(std::move(events)), reader_([events = events_, page = std::move(page)] {
        page->sendText(":\n\n");  // the first message says that the stream is there
        try {
          std::string said, piece;
          while (events->next(piece)) {
            said += piece;
            // whole lines only: a piece may end within a character
            const auto end = said.rfind('\n');
            if (end == std::string::npos) continue;
            page->sendText(said.substr(0, end + 1));
            said.erase(0, end + 1);
          }
          page->close(1000);
        } catch (const std::exception&) {  // the service went, or the page did (the destructor)
          page->close(1011);
        }
      }) {}

EventRelay::~EventRelay() {
  events_->stop();
  reader_.join();
}

}  // namespace paperboat::core::web
