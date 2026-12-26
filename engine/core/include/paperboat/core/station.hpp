#pragma once

// A station from the protocol's JSON: its objects, made from a catalog, and their scene.

#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include <paperboat/toolkit/descriptor.hpp>

namespace paperboat::core {

using json = nlohmann::json;

// A station or graph that doesn't fit the catalog. Fails the run, never the station.
// `node` names the block or station object at fault, when there is one: the UI marks it.
struct GraphError : std::runtime_error {
  using std::runtime_error::runtime_error;
  GraphError(std::string node_id, const std::string& what) : std::runtime_error(what), node(std::move(node_id)) {}
  std::string node;
};

// Where opening `path` would end: every link followed, one to a file that isn't there too (a write would follow it).
// None for links that go round, or one that can't be read.
std::optional<std::filesystem::path> followed(const std::filesystem::path& path);

// While one lives on this thread, what a run is given to open must be in `hub`, links followed: a shared hub's
// station (`paperboat share` starts it in the hub), whose people may use the hub's files and nothing else of the
// computer. make_station and prepare_graph refuse a file setting, or a flow's folder, that leads out of it.
class HubOnly {
 public:
  explicit HubOnly(const std::filesystem::path& hub);
  ~HubOnly();
  HubOnly(const HubOnly&) = delete;
  HubOnly& operator=(const HubOnly&) = delete;
  // Whether `path` (relative: to the working directory) is the hub or in it; true where none lives.
  static bool allows(const std::filesystem::path& path);

 private:
  std::filesystem::path hub_;
  const HubOnly* outer_;
};

struct StationItem {
  std::string id;
  const toolkit::ObjectEntry* entry = nullptr;
  std::unique_ptr<toolkit::StationObject> instance;
};
using StationObjects = std::vector<StationItem>;

// {"objects": [{id, type, props, links}]} → instances, linked to each other. Throws
// GraphError (unknown type, duplicate id, a bad link) or json::exception (malformed).
StationObjects make_station(const json& station, const toolkit::Catalog& catalog);

// Every object's entities as the protocol's Entity list, objects side by side in depth.
json scene_of(const StationObjects& station);
// The same entities, before they are JSON: appended to `out` (#258: a frame makes JSON only when there are some).
void entities_of(const StationObjects& station, std::vector<toolkit::Entity>& out);

// A number param's (or prop's) value in a graph or station: its number, true / false as
// 1 / 0, or `fallback` when absent.
double number_param(const json& given, const std::string& id, double fallback);

// One entity as the protocol's JSON.
json entity_json(const toolkit::Entity& e);

// What blocks draw on the Station (results they show).
json scene_of_blocks(const std::vector<const toolkit::Block*>& blocks);

}  // namespace paperboat::core
