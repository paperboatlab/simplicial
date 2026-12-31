// The page server (serve_files): Simplicial's page and its routes under /__paperboat/, for this computer only. What
// its route files share: the folder or hub the page works in, the paperboat CLI, and each subject's routes.

#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>
#include <paperboat/files/files.hpp>
#include <paperboat/trash/trash.hpp>

#include "http.hpp"

namespace paperboat::core::web {

using json = nlohmann::json;

// What the page works in, switched at runtime (one per page server; plans/2026-11-26_11-05_one_file_workflow.md).
extern std::mutex workspace_lock;
extern json current_workspace;  // {kind, root, name, hub?} or null: no folder or hub open

std::string paperboat_cli();
fs::path hub_root(const std::string& cli, const std::string& id);
fs::path root_of(const std::string& cli, const std::string& uri);
fs::path canonical_or_normal(const fs::path& p);
fs::path opened_root();
// Whether a guest may read `rel`, a path in the hub at `root`, or write it: that not in a package of the hub's own, nor in a
// hub inside it.
bool guest_path_allowed(const fs::path& root, const std::string& rel, bool write);
// Whether the file or folder `at` is a hub or holds one, or a folder that can't be looked into. A link holds nothing.
bool holds_hub(const fs::path& at);
// The folder a shared hub's station shares: PAPERBOAT_STATION_ROOT, else the one it was started in.
fs::path shared_folder();
// Whether a shared station may write `file`, a block's or a run's: where a guest may save in `root`, both by the name as
// written and where its links lead.
bool guest_file_allowed(const fs::path& root, const fs::path& file);
// Whether a guest may take `rel` away, with all that is in it: where they may write, and no folder that holds a package or
// a hub.
bool guest_move_allowed(const fs::path& root, const std::string& rel);
// The folders of `root` that a guest changes nothing in, hub-relative; none: they aren't known, so a guest writes nowhere.
// A hub made inside it counts within three seconds.
std::optional<std::vector<std::string>> guest_readonly(const fs::path& root);
// `file`, as hubs::inside gave it for `root`, to read or to write: opened beneath `root`, name by name and through no link,
// so what was checked is what is opened. Using it throws a std::runtime_error when it can't be.
files::Beneath beneath(const fs::path& root, const fs::path& file);
// The shared hub's folder, for a guest of it; empty when the page doesn't work in that hub.
fs::path shared_root(const GatewayContext& gateway);
// Where a shared hub's guest would make a package, packages/<name>.
enum class PackagePlace { free, taken, refused };
PackagePlace place_for_package(const fs::path& root, const std::string& name);

// An event stream as a page's socket is sent it: `next` waits for the next piece and is false at the stream's end;
// `stop` ends a next() that waits.
struct EventStream {
  std::function<bool(std::string&)> next;
  std::function<void()> stop;
};

// A request as its route gets it: `cli` for a route of this computer's own (Guard::here and in_root), `root` for one
// that works in a hub or folder (in_root), and `gateway` when proxied through Paperboat's shared-hub gateway.
struct Ask {
  const std::string& path;
  const ix::HttpRequestPtr& request;
  std::string cli;
  fs::path root;
  GatewayContext gateway;
  // Set when a page's socket asks for an event stream: the stream goes here
  EventStream* events = nullptr;
};
enum class Match { exact, prefix };  // the path itself, or any path that starts with it
// What a request must be before its route sees it, beyond this computer's own (every request is): page, nothing more;
// here, from this computer's own address (refused with 403); in_root, that and in a hub or folder that is there
// (`hub=` or `folder=`, refused with 404).
enum class Guard { page, here, in_root };
struct Route {
  std::string_view path;
  Match match;
  Guard guard;
  std::function<ix::HttpResponsePtr(const Ask&)> answer;
  bool guest_allowed = false;  // default deny for shared-hub gateway sessions (paperboat#724)
};

// The answer of the first route in `table` that takes `path`, after its guard; nullptr when none takes it.
ix::HttpResponsePtr answer(const std::vector<Route>& table, const std::string& path, const ix::HttpRequestPtr& request,
                           const std::string& remote, const GatewayContext& gateway = {},
                           EventStream* events = nullptr);

// The results service for the page (pbr_routes.cpp), of the server that listens on `port`.
Route pbr_route(int port);
// The event streams, which a page reads over a socket: held as a request, one would keep one of the six connections a
// browser has to this address. The results service's, and settings.json as it is, then at each change.
inline constexpr std::string_view kPbrEvents = "/__paperboat/pbr/events";
inline constexpr std::string_view kSettingsEvents = "/__paperboat/settings/events";
// The answer to a plain request for one: a page's socket that could not open asks, and learns that it is to try again.
ix::HttpResponsePtr socket_only();
// A stream on a page's socket, as it is written, until either end.
class EventRelay {
 public:
  EventRelay(EventStream events, std::shared_ptr<ix::WebSocket> page);
  ~EventRelay();

 private:
  std::function<void()> stop_;
  std::thread reader_;
};

// The routes for hubs, folders, examples, packages and stations (hub_routes.cpp), and the subjects some of them hand
// on to, each with routes of its own under its path.
std::vector<Route> hub_routes();
ix::HttpResponsePtr station_route(const std::string& path, const ix::HttpRequestPtr& request, const std::string& cli);
ix::HttpResponsePtr package_route(const std::string& path, const ix::HttpRequestPtr& request, const std::string& cli);
// The same for a guest of a shared hub: make and pack only.
ix::HttpResponsePtr shared_package_route(const Ask& a);
ix::HttpResponsePtr workspace_route(const Ask& a);
// Files' Delete and the Trash (trash_routes.cpp); the trash of `workspace` (current_workspace), `actor` who trashes; and
// what it has kept longer than it keeps things, cleared as `workspace` opens.
ix::HttpResponsePtr hub_trash(const Ask& a);
// A file or folder a drop on Files brought (drop_routes.cpp): new, or nothing.
ix::HttpResponsePtr hub_add(const Ask& a);
paperboat::trash::Folder trash_of(const json& workspace, const std::string& actor);
void clear_old_trash(const json& workspace);

}  // namespace paperboat::core::web
