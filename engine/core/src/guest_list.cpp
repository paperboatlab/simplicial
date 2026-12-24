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

bool same_folder(const fs::path& a, const fs::path& b) {
  std::error_code ec;
  return !a.empty() && !b.empty() && fs::equivalent(a, b, ec) && !ec;
}

}  // namespace

GuestList::GuestList(const json& rows, const fs::path& hub) : told_(rows.is_array()) {
  if (!told_) return;
  std::set<std::string> hosts;  // names something of the host's own has too: never told by another's row
  for (const auto& row : rows) {
    if (!row.is_object()) continue;
    const std::string id = text(row, "id"), kind = text(row, "kind"), from = text(row, "from");
    const std::string name = id.substr(id.find_last_of(":/") + 1);
    const bool known = from == "paperboat" || (from == "hub" && same_folder(text(row, "hub"), hub));
    auto& packages = known ? packages_ : hosts;
    if (const std::string package = text(row, "package"); !package.empty()) packages.insert(package);
    if (kind == "toolkit" || kind == "package") packages.insert(name);
    if (!known) continue;
    if (kind == "runtime") runtimes_.insert(name);
    if (kind == "example") examples_.insert(id.substr(id.find(':') + 1));
  }
  for (const auto& name : hosts) packages_.erase(name);
}

GuestList GuestList::ask(const std::string& cli, const fs::path& hub) {
  if (cli.empty()) return {json(), hub};
  const auto r = ProcessRunner::run_sync({cli, "list", "--json"}, {}, {}, std::chrono::seconds(10));
  return {r.ok() ? json::parse(r.stdout_text, nullptr, /*allow_exceptions=*/false) : json(), hub};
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
