#include "paperboat/core/guest_list.hpp"

#include <chrono>
#include <fstream>
#include <vector>

#include <toml++/toml.hpp>

#include "paperboat/core/hubs.hpp"
#include "paperboat/core/process.hpp"

namespace fs = std::filesystem;
using nlohmann::json;

namespace paperboat::core {

namespace {

std::string text(const json& row, const char* key) {
  const auto it = row.find(key);
  return it != row.end() && it->is_string() ? it->get<std::string>() : std::string();
}

}  // namespace

GuestList::GuestList(const json& rows) : told_(rows.is_array()) {
  if (!told_) return;
  for (const auto& row : rows) {
    const std::string id = text(row, "id"), kind = text(row, "kind"), name = id.substr(id.find_last_of(":/") + 1);
    if (const std::string package = text(row, "package"); !package.empty()) packages_.insert(package);
    if (kind == "toolkit") packages_.insert(name);
    if (kind == "runtime") runtimes_.insert(name);
    if (kind == "example") examples_.insert(id.substr(id.find(':') + 1));
  }
}

GuestList GuestList::ask(const std::string& cli, const fs::path& hub) {
  if (cli.empty()) return GuestList(json());
  const auto r =
      ProcessRunner::run_sync({cli, "list", "--guest", hub.string(), "--json"}, {}, {}, std::chrono::seconds(10));
  return GuestList(r.ok() ? json::parse(r.stdout_text, nullptr, /*allow_exceptions=*/false) : json());
}

bool GuestList::runtime(const std::string& id) const {
  static const std::set<std::string> shipped = {"julia", "omc", "python", "wasm-build"};
  return (told_ ? runtimes_ : shipped).contains(id.substr(0, id.find('@')));
}

std::set<std::string> packages_asked_for(const fs::path& hub) {
  std::set<std::string> out;
  if (hub.empty()) return out;
  try {
    if (const auto doc = toml::parse_file((hub / ".paperboat" / "hub.toml").string()); doc["packages"].is_table())
      for (const auto& [name, asked] : *doc["packages"].as_table()) out.insert(std::string(name.str()));
  } catch (const toml::parse_error&) {
    // it asks for nothing that can be read
  }
  for (const auto& file : hubs::files(hub)) {
    const std::string rel = file.value("path", "");
    if (file.value("kind", "") != "file" || !rel.ends_with(".pss")) continue;
    std::ifstream in(hub / rel, std::ios::binary);
    const json doc = json::parse(in, nullptr, /*allow_exceptions=*/false);
    if (!doc.is_object() || !doc.contains("toolkits") || !doc["toolkits"].is_array()) continue;
    for (const auto& toolkit : doc["toolkits"])
      if (toolkit.is_object()) out.insert(text(toolkit, "name"));
  }
  return out;
}

}  // namespace paperboat::core
