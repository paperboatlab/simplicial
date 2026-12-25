#pragma once

#include <filesystem>
#include <string>

namespace paperboat::core {

// Whether a C++ station's own code (main.cpp and every file under domain/) has changed since its module was built, by
// the hash the build wrote beside the module (station.wasm.json). False when that can't be told: no such file, or one
// that gives no hash. The same hash as scripts/package_station.py's module_sources.
bool module_is_behind(const std::filesystem::path& module, const std::filesystem::path& station_dir);

// What a person types to build it again where it is: `paperboat module build <station> [--to <folder>]`
std::string module_build_command(const std::filesystem::path& module, const std::filesystem::path& station_dir);

}  // namespace paperboat::core
