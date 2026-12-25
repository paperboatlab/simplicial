#include "paperboat/core/module_sources.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <paperboat/toolkit/module_cache.hpp>

namespace paperboat::core {

namespace fs = std::filesystem;

namespace {
std::string read_file(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

// A folder as a word of a command line
std::string shell_word(const fs::path& path) {
  const std::string text = path.string();
  return text.find(' ') == std::string::npos ? text : '"' + text + '"';
}
}  // namespace

bool module_is_behind(const fs::path& module, const fs::path& station_dir) {
  std::error_code ec;
  if (!fs::is_regular_file(station_dir / "main.cpp", ec)) return false;
  const auto built = nlohmann::json::parse(read_file(module.parent_path() / "station.wasm.json"), nullptr, false);
  if (!built.is_object() || !built.contains("sources") || !built["sources"].is_string()) return false;

  std::vector<std::string> files = {"main.cpp"};
  for (auto it = fs::recursive_directory_iterator(station_dir / "domain", ec); !ec && it != fs::end(it);
       it.increment(ec))
    if (it->is_regular_file()) files.push_back(it->path().lexically_relative(station_dir).generic_string());
  if (ec && ec != std::errc::no_such_file_or_directory) return false;
  std::ranges::sort(files);
  std::string lines;
  for (const auto& file : files) lines += file + ' ' + toolkit::sha256_hex(read_file(station_dir / file)) + '\n';

  // the toolkits it was built with: another version of one is another module, but no change of this station's code
  std::vector<std::pair<std::string, std::string>> toolkits;
  if (const auto list = built.find("toolkits"); list != built.end() && list->is_array())
    for (const auto& t : *list) {
      if (!t.is_object()) return false;
      const auto text = [&t](const char* key) {
        const auto it = t.find(key);
        return it != t.end() && it->is_string() ? it->get<std::string>() : std::string();
      };
      toolkits.emplace_back(text("name"), text("version") + ' ' + text("sources"));
    }
  std::ranges::sort(toolkits);
  for (const auto& [name, rest] : toolkits) lines += "toolkit/" + name + ' ' + rest + '\n';
  return toolkit::sha256_hex(lines) != built["sources"].get<std::string>();
}

std::string module_build_command(const fs::path& module, const fs::path& station_dir) {
  std::string command = "paperboat module build " + shell_word(station_dir);
  if (module.parent_path() != (station_dir / "build-wasm").lexically_normal())
    command += " --to " + shell_word(module.parent_path());
  return command;
}

}  // namespace paperboat::core
