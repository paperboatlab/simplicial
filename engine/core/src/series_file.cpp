#include "paperboat/core/series_file.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <paperboat/files/files.hpp>
#include <paperboat/pbr/results.hpp>

#include "paperboat/toolkit/number.hpp"

namespace paperboat::core {
namespace {

namespace fs = std::filesystem;

constexpr int kDeepest = 64;  // folders in folders: a results file has a few

// The files in `folder`, by their paths from the results file, `path` its own
void add_parts(const files::Beneath& folder, const std::string& path, int deep, std::vector<std::string>& parts) {
  using What = files::Beneath::What;
  for (const auto& [name, what] : folder.list()) {
    if (what == What::link) throw SeriesFileError("holds a symbolic link");
    if (what == What::file) parts.push_back(path + name);
    else if (what == What::folder && deep < kDeepest) add_parts(folder.in(name), path + name + "/", deep + 1, parts);
    else throw SeriesFileError("is not a results file");  // a pipe or a device, which may never end
  }
}

// What a results file is made of: its bytes, or a folder's manifest and then its other files in their names' order
std::string source_bytes(const files::Beneath& file) try {
  if (file.what() != files::Beneath::What::folder) return file.whole();
  std::vector<std::string> parts;
  add_parts(file, "", 0, parts);
  std::ranges::sort(parts);
  std::string bytes = file.in("manifest.toml").whole();
  for (const auto& part : parts)
    if (part != "manifest.toml") bytes += file.in(part).whole();
  return bytes;
} catch (const files::Refused&) {
  throw SeriesFileError("holds a symbolic link");
} catch (const files::Error&) {
  throw SeriesFileError("cannot be read");
}

// `file` with its links resolved: what is checked is what is opened
fs::path resolved(const fs::path& file) {
  std::error_code ec;
  const fs::path real = fs::weakly_canonical(file, ec);
  if (ec) throw SeriesFileError("cannot be read");
  return real;
}

void stay_shared(const fs::path& file) {
  if (!std::getenv("PAPERBOAT_STATION_TOKEN")) return;
  const char* root = std::getenv("PAPERBOAT_STATION_ROOT");
  std::error_code ec;
  const fs::path shared = fs::canonical(root && *root ? fs::path(root) : fs::current_path(), ec);
  const fs::path inside = ec ? fs::path() : file.lexically_relative(shared);
  if (ec || inside.empty() || *inside.begin() == "..") throw SeriesFileError("is outside the shared folder");
  files::no_links_in(shared);  // and it is opened beneath it, here and by the .pbr library
}

double number(const pbr::Datum& value) {
  if (const auto* x = std::get_if<double>(&value)) return *x;
  if (const auto* x = std::get_if<std::int64_t>(&value)) return static_cast<double>(*x);
  if (const auto* x = std::get_if<bool>(&value)) return *x ? 1.0 : 0.0;
  throw std::runtime_error("has a missing value or one that is no number");
}

}  // namespace

SeriesReader series_reader(std::function<void(const RunDataSource&)> report) {
  return [report = std::move(report)](const std::string& node, const std::string& file, const std::string& signal) {
    const fs::path path = fs::absolute(file);
    const fs::path real = resolved(path);
    stay_shared(real);
    if (!fs::exists(real)) throw SeriesFileError("is not there");
    // a device or a pipe would be read without end
    if (!fs::is_regular_file(real) && !fs::is_regular_file(real / "manifest.toml"))
      throw SeriesFileError("is not a results file");
    const files::Beneath source = files::Beneath::to_read(real);
    const std::string bytes = source_bytes(source);
    const pbr::Results results = pbr::Results::open(real);
    const pbr::Value* entry = results.signal(signal);
    if (!entry) throw std::runtime_error("has no such signal");
    const pbr::Series series = results.series(signal);
    if (series.t.empty() || series.value.size() != series.t.size() || series.value.front().empty())
      throw std::runtime_error("has no samples of it");
    const auto absent = [](const std::vector<pbr::Datum>& row) {
      return std::ranges::all_of(row, [](const pbr::Datum& v) { return std::holds_alternative<std::monostate>(v); });
    };

    SeriesInput input{.node = node, .columns = 0, .samples = {}};
    const std::size_t width = series.value.front().size();
    input.columns = static_cast<std::uint32_t>(width);
    input.samples.times.reserve(series.t.size());
    input.samples.values.reserve(series.t.size() * width);
    for (std::size_t r = 0; r < series.t.size(); ++r) {
      const auto& row = series.value[r];
      if (row.size() != width) throw std::runtime_error("has rows of different widths");
      if (absent(row)) continue;  // a row of its table where only the table's other signals were sampled
      input.samples.times.push_back(series.t[r]);
      for (const auto& value : row) input.samples.values.push_back(number(value));
    }
    if (input.samples.times.empty()) throw std::runtime_error("has no samples of it");
    const std::string interpolation = entry->string_or("interpolation", "linear");
    if (interpolation != "linear" && interpolation != "hold" && interpolation != "zoh")
      throw std::runtime_error("holds samples only (interpolation \"" + interpolation + "\")");
    input.samples.hold = interpolation != "linear";

    // the samples are of the bytes hashed here, or the run says so
    if (source_bytes(source) != bytes) throw SeriesFileError("changed while it was read");
    if (report) report({.file = path, .bytes = bytes.size(), .sha256 = "sha256:" + pbr::sha256_hex(bytes)});
    return input;
  };
}

}  // namespace paperboat::core
