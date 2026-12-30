// Installer coverage for toolkit installation, across fixtures named as the optional toolkits paperboat lists.
//
// Installing a toolkit is the one path that clones or copies into the tree, writes a marker,
// keeps a backup, and then rebuilds the host; it runs once per toolkit and, when it fails,
// only for a user. Fixtures here are local folders, so the whole lifecycle runs with no git
// remote, no network, and no dependency on the real checkout.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <unistd.h>

#include <catch2/catch_test_macros.hpp>

#include <csignal>

#include "paperboat/core/process.hpp"
#include <nlohmann/json.hpp>

#include "paperboat/toolkit/installer.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "stand_in_paperboat.hpp"

namespace fs = std::filesystem;
using paperboat::toolkit::HostBuild;
using paperboat::toolkit::ToolkitEntry;
using paperboat::toolkit::install_toolkit;
using paperboat::toolkit::install_toolkit_from;
using paperboat::toolkit::list_toolkit_versions;
using paperboat::toolkit::list_toolkits;
using paperboat::toolkit::uninstall_toolkit;

namespace {

// tests/ is <repo>/engine/tests, and PAPERBOAT_TEST_DATA is <repo>/engine/tests/data.
const fs::path kRepoRoot = fs::path(PAPERBOAT_TEST_DATA).parent_path().parent_path().parent_path();

void write_file(const fs::path& path, std::string_view text) {
  fs::create_directories(path.parent_path());
  std::ofstream out(path);
  out << text;
  REQUIRE(out.good());
}

// The optional toolkits by name, each with a few blocks: what the fixtures are made from.
std::vector<ToolkitEntry> registry() {
  const auto entry = [](std::string name, std::vector<std::string> blocks) {
    ToolkitEntry e;
    e.description = "The " + name + " toolkit.";
    e.name = std::move(name);
    e.blocks = std::move(blocks);
    return e;
  };
  return {entry("control", {"pid", "lqr"}), entry("meshop", {"slice", "offset"}), entry("opencv", {"gray", "canny"}),
          entry("optimization", {"qp", "lp"})};
}

std::string read_file(const fs::path& path) {
  std::ifstream in(path);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The shape the real optional packages have: a catalog entry that names a source, and a folder
// with a register list, one folder per block, and its examples.
struct Fixture {
  fs::path root;     // the repository the installer writes into
  fs::path station;  // the station asking for the toolkit
  fs::path source;   // the local toolkit folder the catalog points at
  fs::path target;   // root/engine/toolkit/<name>, where the install lands
  std::string tables;  // the catalog, for the stand-in paperboat to list
};

Fixture make_fixture(const fs::path& tmp, const ToolkitEntry& entry) {
  Fixture f;
  f.root = tmp / ("repo-" + entry.name);
  f.station = tmp / ("station-" + entry.name);
  f.source = tmp / ("source-" + entry.name);
  f.target = f.root / "engine" / "toolkit" / entry.name;

  std::ostringstream manifest;
  manifest << "[[toolkits]]\nname = \"" << entry.name << "\"\nkind = \"optional\"\nrepo = \""
           << f.source.generic_string() << "\"\ndescription = \"" << entry.description << "\"\n";
  manifest << "blocks = [";
  for (std::size_t i = 0; i < entry.blocks.size(); ++i) {
    manifest << (i ? ", " : "") << "\"" << entry.blocks[i] << "\"";
  }
  manifest << "]\n";
  f.tables = manifest.str();

  // The station requires the toolkit: list_toolkits reports `required` from this file.
  write_file(f.station / "toolkit_requirements.toml", "toolkits = [\"" + entry.name + "\"]\n");

  write_file(f.source / "toolkit.toml",
             "name = \"" + entry.name + "\"\noptional = true\nregister = [\"register_" + entry.name + "\"]\n");
  // A real package is a CMake project the host adds as a subdirectory after install.
  write_file(f.source / "CMakeLists.txt", "add_library(paperboat_fixture_" + entry.name + " INTERFACE)\n");
  for (const auto& block : entry.blocks) {
    write_file(f.source / "src" / entry.name / block / (block + ".cpp"), "// fixture block\n");
  }
  write_file(f.source / "examples" / "demo" / "descriptor.toml", "domain = \"" + entry.name + "\"\n");
  return f;
}

// A host project like the engine: it fails unless the toolkit is installed and can be added.
// `builds` false makes configure succeed but the build step fail, as a broken host would.
std::string host_cmake(const Fixture& fixture, bool builds) {
  std::ostringstream out;
  out << "cmake_minimum_required(VERSION 3.20)\nproject(paperboat_host_check LANGUAGES NONE)\n"
      << "if(NOT EXISTS \"" << (fixture.target / "toolkit.toml").generic_string() << "\")\n"
      << "  message(FATAL_ERROR \"the toolkit is not installed\")\n"
      << "endif()\n";
  if (builds) {
    out << "add_subdirectory(\"" << fixture.target.generic_string() << "\" \"${CMAKE_BINARY_DIR}/toolkit\")\n"
        << "add_custom_target(host_check ALL COMMAND ${CMAKE_COMMAND} -E echo \"host built\")\n";
  } else {
    out << "add_custom_target(host_check ALL\n"
        << "  COMMAND ${CMAKE_COMMAND} -E cat \"${CMAKE_CURRENT_SOURCE_DIR}/missing.txt\")\n";
  }
  return out.str();
}

HostBuild no_rebuild() {
  HostBuild host;
  host.skip_rebuild = true;
  return host;
}

}  // namespace

TEST_CASE("every toolkit in the registry installs, lists and uninstalls") {
  const auto catalog = registry();
  REQUIRE_FALSE(catalog.empty());

  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_matrix";
  std::error_code ec;
  fs::remove_all(tmp, ec);

  for (const auto& entry : catalog) {
    DYNAMIC_SECTION("toolkit " << entry.name) {
      REQUIRE_FALSE(entry.blocks.empty());
      const Fixture fixture = make_fixture(tmp, entry);
      const stand_in::UsePaperboat listing(stand_in::paperboat(tmp / "listing", fixture.tables));

      std::vector<std::string> log;
      const auto logger = [&](std::string_view level, std::string_view text) {
        log.emplace_back(std::string(level) + ": " + std::string(text));
      };

      // Every toolkit's install must leave the host buildable with that package added.
      const fs::path host_src = tmp / ("host-" + entry.name);
      const fs::path host_build = tmp / ("host-build-" + entry.name);
      write_file(host_src / "CMakeLists.txt", host_cmake(fixture, true));
      HostBuild host;
      host.source_dir = host_src;
      host.build_dir = host_build;

      const auto installed = install_toolkit(entry.name, "local", fixture.root, host, logger);
      CAPTURE(installed.message);
      CHECK(installed.ok);
      CHECK(fs::is_regular_file(host_build / "CMakeCache.txt"));
      CHECK(fs::is_regular_file(fixture.target / "toolkit.toml"));
      for (const auto& block : entry.blocks) {
        CHECK(fs::is_regular_file(fixture.target / "src" / entry.name / block / (block + ".cpp")));
      }
      CHECK(fs::is_directory(fixture.target / "examples"));
      CHECK_FALSE(log.empty());

      // The marker records the source; list_toolkits reports it installed and required.
      const fs::path marker = fixture.target / ".paperboat-toolkit.json";
      REQUIRE(fs::is_regular_file(marker));
      const auto record = nlohmann::json::parse(read_file(marker));
      CHECK(record["version"] == "local");
      CHECK(record["ref"] == "local");
      CHECK(record["commit"] == "local");

      const auto list = list_toolkits(fixture.root, fixture.station);
      REQUIRE(list.size() == 2);
      CHECK(list[0].builtin);
      CHECK(list[0].installed);  // the built-in entry is always installed
      CHECK(list[1].name == entry.name);
      CHECK(list[1].installed);
      CHECK(list[1].required);
      CHECK(list[1].version == "local");
      CHECK(list[1].blocks == entry.blocks);

      // Installing over an install (the version-switch path) rebuilds again and replaces the tree.
      const auto again = install_toolkit(entry.name, "local", fixture.root, host, logger);
      CAPTURE(again.message);
      CHECK(again.ok);
      CHECK(fs::is_regular_file(fixture.target / "toolkit.toml"));
      CHECK(fs::is_regular_file(marker));

      const auto removed = uninstall_toolkit(entry.name, fixture.root, no_rebuild(), logger);
      CAPTURE(removed.message);
      CHECK(removed.ok);
      CHECK_FALSE(fs::exists(fixture.target));
      CHECK_FALSE(list_toolkits(fixture.root, fixture.station)[1].installed);
    }
  }
  fs::remove_all(tmp, ec);
}

TEST_CASE("a toolkit installs what it requires first, and cannot be uninstalled before it") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_needs";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path root = tmp / "repo";

  for (const std::string name : {"lib", "app"}) {
    const fs::path source = tmp / ("source-" + name);
    write_file(source / "toolkit.toml",
               "name = \"" + name + "\"\noptional = true\nregister = [\"register_" + name + "\"]\n");
    write_file(source / "CMakeLists.txt", "add_library(paperboat_fixture_" + name + " INTERFACE)\n");
  }
  // `app` links `lib`, as the control toolkit links the optimization one: one press installs both.
  const std::string tables = "[[toolkits]]\nname = \"lib\"\nkind = \"optional\"\nrepo = \"" +
                             (tmp / "source-lib").generic_string() +
                             "\"\n"
                             "[[toolkits]]\nname = \"app\"\nkind = \"optional\"\nrepo = \"" +
                             (tmp / "source-app").generic_string() + "\"\nneeds = [\"lib\"]\n";
  const stand_in::UsePaperboat listing(stand_in::paperboat(tmp / "listing", tables));

  std::vector<std::string> log;
  const auto logger = [&](std::string_view level, std::string_view text) {
    log.emplace_back(std::string(level) + ": " + std::string(text));
  };

  const auto installed = install_toolkit("app", "local", root, no_rebuild(), logger);
  CAPTURE(installed.message);
  CHECK(installed.ok);
  CHECK(fs::is_regular_file(root / "engine" / "toolkit" / "lib" / "toolkit.toml"));
  CHECK(fs::is_regular_file(root / "engine" / "toolkit" / "app" / "toolkit.toml"));
  const auto lib_at =
      std::ranges::find_if(log, [](const std::string& line) { return line.find("\"lib\"") != std::string::npos; });
  const auto app_at =
      std::ranges::find_if(log, [](const std::string& line) { return line.find("\"app\"") != std::string::npos; });
  CHECK(lib_at < app_at);  // the requirement is on disk before the toolkit that links it
  CHECK(installed.message.find("lib, app") != std::string::npos);

  // Removing the requirement first would break the next build: name what needs it.
  const auto blocked = uninstall_toolkit("lib", root, no_rebuild(), logger);
  CAPTURE(blocked.message);
  CHECK_FALSE(blocked.ok);
  CHECK(blocked.message.find("required by \"app\"") != std::string::npos);
  CHECK(fs::is_regular_file(root / "engine" / "toolkit" / "lib" / "toolkit.toml"));

  CHECK(uninstall_toolkit("app", root, no_rebuild(), logger).ok);
  const auto removed = uninstall_toolkit("lib", root, no_rebuild(), logger);
  CAPTURE(removed.message);
  CHECK(removed.ok);
  fs::remove_all(tmp, ec);
}

TEST_CASE("a toolkit's links never carry what they point at outside it (paperboat#269 review)") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_links";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path root = tmp / "repo", secret = tmp / "home" / ".ssh" / "id_ed25519";
  write_file(secret, "not a real key\n");
  std::vector<std::string> log;
  const auto logger = [&](std::string_view level, std::string_view text) {
    log.emplace_back(std::string(level) + ": " + std::string(text));
  };
  // one toolkit per way out: an absolute link, a relative one, a linked folder; and one whose link stays inside
  const std::vector<std::pair<std::string, fs::path>> cases = {
      {"absolute", secret},
      {"relative", fs::path("..") / "home" / ".ssh" / "id_ed25519"},
      {"folder", secret.parent_path()},
      {"inner", "toolkit.toml"}};
  std::string tables;
  for (const auto& [name, target] : cases) {
    const fs::path source = tmp / ("source-" + name);
    write_file(source / "toolkit.toml", "name = \"" + name + "\"\noptional = true\n");
    write_file(source / "CMakeLists.txt", "add_library(paperboat_fixture_" + name + " INTERFACE)\n");
    fs::create_symlink(target, source / "key");
    tables +=
        "[[toolkits]]\nname = \"" + name + "\"\nkind = \"optional\"\nrepo = \"" + source.generic_string() + "\"\n";
  }
  const stand_in::UsePaperboat listing(stand_in::paperboat(tmp / "listing", tables));
  for (const auto& [name, target] : cases) {
    INFO(name);
    const auto r = install_toolkit(name, "local", root, no_rebuild(), logger);
    const fs::path installed = root / "engine" / "toolkit" / name;
    if (name == "inner") {
      CAPTURE(r.message);
      CHECK(r.ok);
      CHECK(fs::is_symlink(installed / "key"));  // kept a link, inside
      continue;
    }
    CHECK_FALSE(r.ok);
    CHECK(r.message.find("links outside") != std::string::npos);
    CHECK_FALSE(fs::exists(installed));
    // nothing anywhere under the root holds the key's bytes
    for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
      if (it->is_regular_file() && !it->is_symlink()) {
        std::ifstream in(it->path());
        const std::string body((std::istreambuf_iterator<char>(in)), {});
        CHECK(body.find("not a real key") == std::string::npos);
      }
  }
  fs::remove_all(tmp, ec);
}

TEST_CASE("a toolkit of your own, that paperboat's list doesn't name, installs from its folder (#809)") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_own";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path root = tmp / "repo";
  const auto folder = [&](const std::string& at, const std::string& manifest) {
    write_file(tmp / at / "toolkit.toml", manifest);
    write_file(tmp / at / "CMakeLists.txt", "add_library(paperboat_fixture_own INTERFACE)\n");
    return (tmp / at).string();
  };
  // the index lists one toolkit, meshop
  const std::string meshop = folder("meshop", "name = \"meshop\"\n");
  const std::string list = "[[toolkits]]\nname = \"meshop\"\nkind = \"optional\"\nrepo = \"" + meshop + "\"\n";
  const stand_in::UsePaperboat listing(stand_in::paperboat(tmp / "listing", list));
  const auto logger = [](std::string_view, std::string_view) {};
  const auto install = [&](const std::string& name, const std::string& from) {
    return install_toolkit(name, "", root, no_rebuild(), logger, from);
  };

  // without a folder, or with one that says nothing, a name nobody knows is still unknown
  CHECK(install("filters", {}).message == "unknown toolkit \"filters\"");
  CHECK(install("filters", "https://example.invalid/filters.git").message == "unknown toolkit \"filters\"");
  fs::create_directories(tmp / "empty");
  CHECK(install("filters", (tmp / "empty").string()).message.find("has no toolkit.toml") != std::string::npos);

  // its manifest is checked as one of the list's is
  const std::vector<std::pair<std::string, std::string>> refused = {
      {"version = \"0.1.0\"\n", "has no name"},
      {"name = \"other\"\nversion = \"0.1.0\"\n", "names it \"other\""},
      {"name = \"filters\"\n", "needs a version"},
      {"name = \"filters\"\nversion = \"new\"\n", "needs a version"},
      {"name = \"filters\"\nversion = \"0.1.0\"\nneeds = \"meshop\"\n", "isn't a list of other toolkits"},
      {"name = \"filters\"\nversion = \"0.1.0\"\nneeds = [\"filters\"]\n", "isn't a list of other toolkits"},
      {"name = \"filters\n", "can't be read"}};
  for (const auto& [manifest, why] : refused) {
    INFO(manifest);
    const auto r = install("filters", folder("refused", manifest));
    CAPTURE(r.message);
    CHECK_FALSE(r.ok);
    CHECK(r.message.find(why) != std::string::npos);
    CHECK_FALSE(fs::exists(root / "engine" / "toolkit" / "filters"));
  }
  const auto built_in = install("math", folder("math", "name = \"math\"\nversion = \"0.1.0\"\n"));
  CHECK(built_in.message.find("built into Simplicial") != std::string::npos);
  CHECK_FALSE(fs::exists(root / "engine" / "toolkit" / "math"));
  // nor the name of a header of Simplicial's, which would stand beside the toolkit's own of that name
  const auto header = install("station", folder("station", "name = \"station\"\nversion = \"0.1.0\"\n"));
  CHECK(header.message.find("one of Simplicial's headers") != std::string::npos);
  CHECK_FALSE(fs::exists(root / "engine" / "toolkit" / "station"));
  const auto spaced = install("my filters", folder("spaced", "name = \"my filters\"\nversion = \"0.1.0\"\n"));
  CHECK(spaced.message.find("needs a name of a-z, 0-9, - and _") != std::string::npos);

  // a good one installs, with what it requires first, and is listed as yours
  const std::string mine = folder("mine", "name = \"filters\"\nversion = \"0.1.0\"\nneeds = [\"meshop\"]\n");
  const auto r = install("filters", mine);
  CAPTURE(r.message);
  REQUIRE(r.ok);
  CHECK(r.message.find("meshop, filters") != std::string::npos);
  const auto listed = list_toolkits(root, {});
  const auto own = std::ranges::find(listed, "filters", &ToolkitEntry::name);
  REQUIRE(own != listed.end());
  CHECK(own->installed);
  CHECK(own->own);
  CHECK(own->version == "local");
  CHECK(own->needs == std::vector<std::string>{"meshop"});
  CHECK_FALSE(std::ranges::find(listed, "meshop", &ToolkitEntry::name)->own);  // the list names it
  // an update by its name has no list to go to: it says so, and what to run
  CHECK(install("filters", {}).message ==
        "\"filters\" is built from its own folder, so there is no newer one to fetch: to build it again as the folder "
        "is now, run `paperboat toolkit install <its folder>`");
  CHECK(uninstall_toolkit("meshop", root, no_rebuild(), logger).message ==
        "toolkit \"meshop\" is required by \"filters\": uninstall that first");

  // a second of your own may require the first
  const std::string more = folder("more", "name = \"more\"\nversion = \"0.1.0\"\nneeds = [\"filters\"]\n");
  CHECK(install("more", more).ok);
  CHECK(uninstall_toolkit("more", root, no_rebuild(), logger).ok);
  CHECK(uninstall_toolkit("filters", root, no_rebuild(), logger).ok);

  // what a failed install left is taken out again
  write_file(root / "engine" / "toolkit" / "filters" / "toolkit.toml", "name = \"filters\"\n");
  write_file(root / "engine" / "toolkit" / "filters" / ".installing", "the build has not finished\n");
  CHECK(uninstall_toolkit("filters", root, no_rebuild(), logger).ok);
  CHECK_FALSE(fs::exists(root / "engine" / "toolkit" / "filters"));

  // with no index read, nobody can tell a known name from yours: nothing new is taken
  const stand_in::UsePaperboat none(stand_in::paperboat(tmp / "none", ""));
  const auto unread = install("filters", mine);
  CHECK_FALSE(unread.ok);
  CHECK(unread.message.find("no toolkit list from paperboat") != std::string::npos);
  fs::remove_all(tmp, ec);
}

TEST_CASE("a toolkit that asks for a newer Simplicial than this one is refused, naming both versions (#164)") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_engine";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path root = tmp / "repo", mine = tmp / "filters", repo = tmp / "cloned";
  const auto manifest = [](const fs::path& at, const std::string& name, const std::string& engine) {
    write_file(at / "toolkit.toml", "name = \"" + name + "\"\nversion = \"0.1.0\"\nengine = " + engine + "\n");
    write_file(at / "CMakeLists.txt", "add_library(paperboat_fixture_own INTERFACE)\n");
  };
  // the index lists one toolkit, in a git repository: its manifest is read once it is cloned
  const stand_in::UsePaperboat listing(stand_in::paperboat(
      tmp / "listing",
      "[[toolkits]]\nname = \"cloned\"\nkind = \"optional\"\nrepo = \"file://" + repo.generic_string() + "\"\n"));
  const auto logger = [](std::string_view, std::string_view) {};
  const auto install = [&](const std::string& name, const std::string& from) {
    return install_toolkit(name, "", root, no_rebuild(), logger, from);
  };
  const std::string too_new = "it needs Simplicial 999.0.0 or newer, and this is " PAPERBOAT_SDK_VERSION;
  const fs::path installed = root / "engine" / "toolkit" / "filters";

  manifest(mine, "filters", "\"999.0.0\"");
  auto r = install("filters", mine.string());
  CAPTURE(r.message);
  CHECK_FALSE(r.ok);
  CHECK(r.message.find(too_new) != std::string::npos);
  CHECK_FALSE(fs::exists(installed));
  // this one's version and an older one are taken
  for (const std::string engine : {"\"" PAPERBOAT_SDK_VERSION "\"", "\"0.1.0-beta.19\""}) {
    CAPTURE(engine);
    manifest(mine, "filters", engine);
    const auto taken = install("filters", mine.string());
    CAPTURE(taken.message);
    CHECK(taken.ok);
  }
  // an update that asks for more leaves the installed one as it was
  manifest(mine, "filters", "\"999.0.0\"");
  CHECK_FALSE(install("filters", mine.string()).ok);
  CHECK(read_file(installed / "toolkit.toml").find("0.1.0-beta.19") != std::string::npos);
  for (const std::string engine : {"\"0.1\"", "17"}) {
    CAPTURE(engine);
    manifest(mine, "filters", engine);
    CHECK(install("filters", mine.string()).message.find("an `engine` that isn't a version") != std::string::npos);
  }

  manifest(repo, "cloned", "\"999.0.0\"");
  const std::string git = "git -C '" + repo.string() + "' -c user.name=t -c user.email=t@example.invalid ";
  REQUIRE(std::system((git + "init -q && " + git + "add . && " + git + "commit -qm toolkit").c_str()) == 0);
  const auto cloned = install_toolkit("cloned", "dev", root, no_rebuild(), logger);
  CAPTURE(cloned.message);
  CHECK_FALSE(cloned.ok);
  CHECK(cloned.message.find(too_new) != std::string::npos);
  CHECK_FALSE(fs::exists(root / "engine" / "toolkit" / "cloned"));
  fs::remove_all(tmp, ec);
}

TEST_CASE("a toolkit of your own may have - or _ in its name: install, list, update, needs and remove") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_names";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path root = tmp / "repo";
  // the index lists one toolkit, with its repository: with none, no list was read and no name is known to be free
  const stand_in::UsePaperboat listing(stand_in::paperboat(
      tmp / "listing",
      "[[toolkits]]\nname = \"meshop\"\nkind = \"optional\"\nrepo = \"https://example.invalid/meshop.git\"\n"));
  const auto logger = [](std::string_view, std::string_view) {};
  const auto install = [&](const std::string& name, const std::string& manifest) {
    write_file(tmp / name / "toolkit.toml", "name = \"" + name + "\"\n" + manifest);
    write_file(tmp / name / "CMakeLists.txt", "add_library(paperboat_fixture_own INTERFACE)\n");
    return install_toolkit(name, "", root, no_rebuild(), logger, (tmp / name).string());
  };
  const auto find = [&](const std::string& name) {
    const auto listed = list_toolkits(root, {});
    const auto it = std::ranges::find(listed, name, &ToolkitEntry::name);
    return it == listed.end() ? ToolkitEntry{} : *it;
  };

  for (const std::string name : {"my-filters", "my_gates"}) {
    CAPTURE(name);
    const auto r = install(name, "version = \"0.1.0\"\n");
    CAPTURE(r.message);
    REQUIRE(r.ok);
    CHECK(find(name).installed);
    CHECK(find(name).own);
    CHECK(install(name, "version = \"0.2.0\"\n").ok);  // the folder again, as an update
    CHECK(find(name).installed);
  }
  // one that requires both
  const auto more = install("more-blocks", "version = \"0.1.0\"\nneeds = [\"my-filters\", \"my_gates\"]\n");
  CAPTURE(more.message);
  REQUIRE(more.ok);
  CHECK(find("more-blocks").needs == std::vector<std::string>{"my-filters", "my_gates"});
  for (const std::string name : {"my-filters", "my_gates"})
    CHECK(uninstall_toolkit(name, root, no_rebuild(), logger).message ==
          "toolkit \"" + name + "\" is required by \"more-blocks\": uninstall that first");
  for (const std::string name : {"more-blocks", "my-filters", "my_gates"}) {
    CAPTURE(name);
    CHECK(uninstall_toolkit(name, root, no_rebuild(), logger).ok);
    CHECK_FALSE(fs::exists(root / "engine" / "toolkit" / name));
    CHECK(find(name).name.empty());
  }
  fs::remove_all(tmp, ec);
}

TEST_CASE("toolkit install takes a folder or a git address, under the name toolkit.toml gives (#809)") {
  using paperboat::toolkit::names_a_source;
  for (const auto* source : {".", "./filters", "/tmp/filters", "https://example.org/filters.git",
                             "git@example.org:me/filters.git", "file:///srv/filters"})
    CHECK(names_a_source(source));
  for (const auto* name : {"filters", "opencv", "ext::sh -c true"}) CHECK_FALSE(names_a_source(name));

  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_address";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path root = tmp / "repo", mine = tmp / "mine", taken = tmp / "taken";
  write_file(mine / "toolkit.toml", "name = \"filters\"\nversion = \"0.1.0\"\n");
  write_file(mine / "CMakeLists.txt", "add_library(paperboat_fixture_own INTERFACE)\n");
  write_file(taken / "toolkit.toml", "name = \"meshop\"\nversion = \"0.1.0\"\n");
  const std::string list =
      "[[toolkits]]\nname = \"meshop\"\nkind = \"optional\"\nrepo = \"" + taken.generic_string() + "\"\n";
  const stand_in::UsePaperboat listing(stand_in::paperboat(tmp / "listing", list));
  std::vector<std::string> log;
  const auto logger = [&](std::string_view, std::string_view text) { log.emplace_back(text); };
  const auto install = [&](const std::string& address) {
    log.clear();
    return install_toolkit_from(address, root, no_rebuild(), logger);
  };

  const auto folder = install(mine.string());
  CAPTURE(folder.message);
  REQUIRE(folder.ok);
  CHECK(fs::exists(root / "engine" / "toolkit" / "filters" / "toolkit.toml"));
  CHECK(uninstall_toolkit("filters", root, no_rebuild(), logger).ok);

  // a repository made to be shared keeps its toolkit in engine/toolkit/<name>/, as the page Write a toolkit makes it
  const fs::path shared = tmp / "shared";
  write_file(shared / "engine" / "toolkit" / "filters" / "toolkit.toml", "name = \"filters\"\nversion = \"0.1.0\"\n");
  write_file(shared / "engine" / "toolkit" / "filters" / "CMakeLists.txt",
             "add_library(paperboat_fixture_own INTERFACE)\n");
  const auto nested = install(shared.string());
  CAPTURE(nested.message);
  REQUIRE(nested.ok);
  CHECK(fs::exists(root / "engine" / "toolkit" / "filters" / "toolkit.toml"));
  CHECK(uninstall_toolkit("filters", root, no_rebuild(), logger).ok);
  // of two there, none is picked for the person
  write_file(shared / "engine" / "toolkit" / "more" / "toolkit.toml", "name = \"more\"\nversion = \"0.1.0\"\n");
  CHECK(install(shared.string()).message.find("several toolkits in engine/toolkit (filters, more)") !=
        std::string::npos);

  const std::string git = "git -C '" + mine.string() + "' -c user.name=t -c user.email=t@example.invalid ";
  REQUIRE(std::system((git + "init -q && " + git + "add . && " + git + "commit -qm toolkit").c_str()) == 0);
  const std::string address = "file://" + mine.string();
  const auto cloned = install(address);
  CAPTURE(cloned.message);
  REQUIRE(cloned.ok);
  // the address is said before anything is built, and not the folder it was fetched to
  CHECK(std::ranges::any_of(log, [&](const std::string& l) {
    return l.find("installing toolkit \"filters\"") == 0 && l.find(address) != std::string::npos;
  }));
  CHECK(std::ranges::none_of(log,
                             [](const std::string& l) { return l.find("simplicial-toolkit-") != std::string::npos; }));
  CHECK(uninstall_toolkit("filters", root, no_rebuild(), logger).ok);

  // a name Paperboat knows is not taken this way, and a folder that says nothing installs nothing
  CHECK(install(taken.string()).message.find("which Paperboat knows") != std::string::npos);
  CHECK_FALSE(fs::exists(root / "engine" / "toolkit" / "meshop"));
  fs::create_directories(tmp / "empty");
  CHECK(install((tmp / "empty").string()).message.find("has no toolkit.toml") != std::string::npos);
  CHECK(install("file://" + (tmp / "nowhere").string()).message.find("failed to clone") == 0);
  fs::remove_all(tmp, ec);
}

TEST_CASE("an update refused for a link out leaves the installed toolkit as it was (simplicial#246 review)") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_link_update";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path root = tmp / "repo", source = tmp / "source-upd", secret = tmp / "home" / ".ssh" / "id_ed25519";
  write_file(secret, "not a real key\n");
  write_file(source / "toolkit.toml", "name = \"upd\"\noptional = true\n");
  write_file(source / "CMakeLists.txt", "add_library(paperboat_fixture_upd INTERFACE)\n");
  write_file(source / "first.txt", "the installed version\n");
  const stand_in::UsePaperboat listing(stand_in::paperboat(
      tmp / "listing",
      "[[toolkits]]\nname = \"upd\"\nkind = \"optional\"\nrepo = \"" + source.generic_string() + "\"\n"));
  const auto logger = [](std::string_view, std::string_view) {};
  const fs::path installed = root / "engine" / "toolkit" / "upd";
  REQUIRE(install_toolkit("upd", "local", root, no_rebuild(), logger).ok);
  REQUIRE(fs::is_regular_file(installed / "first.txt"));

  // the next version of the source links out: the update is refused, and what was installed stays
  fs::create_symlink(secret, source / "key");
  write_file(source / "first.txt", "the refused version\n");
  const auto r = install_toolkit("upd", "local", root, no_rebuild(), logger);
  CHECK_FALSE(r.ok);
  CHECK(r.message.find("links outside") != std::string::npos);
  REQUIRE(fs::is_regular_file(installed / "toolkit.toml"));
  std::ifstream in(installed / "first.txt");
  const std::string body((std::istreambuf_iterator<char>(in)), {});
  CHECK(body == "the installed version\n");
  CHECK_FALSE(fs::exists(installed / "key"));
  CHECK(uninstall_toolkit("upd", root, no_rebuild(), logger).ok);  // and it still uninstalls as an installed toolkit
  fs::remove_all(tmp, ec);
}

TEST_CASE("the cmake a build was made with is taken from its cache, not from PATH") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_cmake_cache";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path fake_cmake = tmp / "bin" / "cmake.exe";
  write_file(fake_cmake, "// a cmake stand-in\n");
  write_file(tmp / "build" / "CMakeCache.txt", "# This is the CMakeCache file.\nCMAKE_COMMAND:INTERNAL=" +
                                                   fake_cmake.generic_string() + "\nCMAKE_GENERATOR:INTERNAL=Ninja\n");
  CHECK(paperboat::platform::cmake_command(tmp / "build") == fake_cmake.generic_string());
  // The cache above it is found too: a station's own build folder often has none of its own.
  CHECK(paperboat::platform::cmake_command(tmp / "build" / "Release") == fake_cmake.generic_string());
  // Nothing recorded anywhere: whatever cmake the program itself was built with, or PATH's.
  CHECK_FALSE(paperboat::platform::cmake_command(tmp / "elsewhere").empty());
  fs::remove_all(tmp, ec);
}

TEST_CASE("installing a toolkit rebuilds the host, and a broken host build fails the install") {
  const auto catalog = registry();
  REQUIRE_FALSE(catalog.empty());
  const ToolkitEntry& entry = catalog.front();

  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_rebuild";
  std::error_code ec;
  fs::remove_all(tmp, ec);

  const Fixture fixture = make_fixture(tmp, entry);
  const stand_in::UsePaperboat listing(stand_in::paperboat(tmp / "listing", fixture.tables));
  const fs::path toolkit_file = fixture.target / "toolkit.toml";
  const fs::path host_src = tmp / "host-src";
  const fs::path host_build = tmp / "host-build";

  HostBuild host;
  host.source_dir = host_src;
  host.build_dir = host_build;
  std::vector<std::string> log;
  const auto logger = [&](std::string_view level, std::string_view text) {
    log.emplace_back(std::string(level) + ": " + std::string(text));
  };

  write_file(host_src / "CMakeLists.txt", host_cmake(fixture, true));
  const auto installed = install_toolkit(entry.name, "local", fixture.root, host, logger);
  CAPTURE(installed.message);
  CHECK(installed.ok);
  CHECK(fs::is_regular_file(host_build / "CMakeCache.txt"));
  CHECK(fs::is_regular_file(toolkit_file));

  // A host that no longer builds fails the install with the rebuild's own message, but leaves
  // the toolkit in place: the user can fix the build and install again.
  write_file(host_src / "CMakeLists.txt", host_cmake(fixture, false));
  const auto broken = install_toolkit(entry.name, "local", fixture.root, host, logger);
  CAPTURE(broken.message);
  CHECK_FALSE(broken.ok);
  CHECK(broken.message.find("rebuild failed") != std::string::npos);
  CHECK(broken.message.find("cmake build failed") != std::string::npos);
  CHECK(fs::is_regular_file(toolkit_file));
  // Its files are there but it did not build: it lists as not installed, so it is offered again.
  CHECK_FALSE(list_toolkits(fixture.root, fixture.station)[1].installed);

  // Once fixed, the next install rebuilds and succeeds.
  write_file(host_src / "CMakeLists.txt", host_cmake(fixture, true));
  const auto recovered = install_toolkit(entry.name, "local", fixture.root, host, logger);
  CAPTURE(recovered.message);
  CHECK(recovered.ok);
  CHECK(list_toolkits(fixture.root, fixture.station)[1].installed);

  fs::remove_all(tmp, ec);
}

TEST_CASE("a toolkit's build runs one compiler a core, no more than half the free memory holds, never none") {
  using paperboat::toolkit::compile_jobs;
  CHECK(compile_jobs(20, 32000) == 20);
  CHECK(compile_jobs(20, 14 * 1024) == 14);  // a compiler for each 512 MB of half of what is free
  CHECK(compile_jobs(20, 9 * 1024) == 9);
  CHECK(compile_jobs(20, 9000) == 8);
  CHECK(compile_jobs(8, 16000) == 8);
  CHECK(compile_jobs(8, 2048) == 2);
  CHECK(compile_jobs(8, 1536) == 1);
  CHECK(compile_jobs(8, 100) == 1);
  CHECK(compile_jobs(8, 0) == 1);      // the system does not say: one at a time
  CHECK(compile_jobs(0, 32000) == 1);  // nor how many cores
  CHECK(paperboat::platform::free_memory_mb() > 0);
}

TEST_CASE("installing a toolkit builds with a job count, behind what the person is doing") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_build_jobs";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const ToolkitEntry entry = registry().front();
  const Fixture fixture = make_fixture(tmp, entry);
  const stand_in::UsePaperboat listing(stand_in::paperboat(tmp / "listing", fixture.tables));
  // the cmake the host's build folder was made with: it notes how nice it runs and what it is asked
  const fs::path cmake = tmp / "bin" / "cmake", calls = tmp / "calls", build = tmp / "host-build";
  write_file(cmake, "#!/bin/sh\necho \"$(ps -o ni= -p $$) $*\" >> '" + calls.string() + "'\n");
  fs::permissions(cmake, fs::perms::owner_all);
  write_file(build / "CMakeCache.txt", "CMAKE_COMMAND:INTERNAL=" + cmake.string() + "\n");
  HostBuild host;
  host.build_dir = build;
  const auto installed = install_toolkit(entry.name, "local", fixture.root, host, {});
  CAPTURE(installed.message);
  REQUIRE(installed.ok);

  std::istringstream lines(read_file(calls));
  std::string configure, compile;
  std::getline(lines, configure);
  REQUIRE(std::getline(lines, compile));
  CAPTURE(compile);
  std::istringstream words(compile);
  int niceness = 0, jobs = 0;
  std::string flag, dir, parallel;
  REQUIRE(words >> niceness >> flag >> dir >> parallel >> jobs);
  CHECK(niceness >= std::min(::getpriority(PRIO_PROCESS, 0) + 10, 19));  // macOS goes to 20
  CHECK(flag == "--build");
  CHECK(parallel == "--parallel");
  CHECK(jobs >= 1);
  CHECK(jobs <= static_cast<int>(std::max(std::thread::hardware_concurrency(), 1U)));
  fs::remove_all(tmp, ec);
}

TEST_CASE("the toolkits paperboat lists from its index, none when it gives no list (pb#256)") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_registry_from_cli";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  // a stand-in paperboat: `toolkit list --json` runs `body` (a warning on stderr too, as an index's may)
  const auto stand_in = [&](const std::string& name, const std::string& body) {
    const fs::path dir = tmp / name;
    write_file(
        dir / "paperboat",
        "#!/bin/sh\n[ \"$1 $2 $3\" = \"toolkit list --json\" ] || exit 2\necho 'paperboat: index x: a warning' >&2\n" +
            body + "\n");
    fs::permissions(dir / "paperboat", fs::perms::owner_all, fs::perm_options::replace);
    setenv("PAPERBOAT_BIN", (dir / "paperboat").c_str(), 1);
  };
  const auto prints = [](const std::string& list) { return "cat <<'EOF'\n" + list + "\nEOF"; };
  std::map<std::string, std::optional<std::string>> saved;
  for (const char* v : {"PAPERBOAT_BIN", "PATH"}) {
    const char* old = std::getenv(v);
    saved[v] = old ? std::optional<std::string>(old) : std::nullopt;
  }
  setenv("PATH", "/usr/bin:/bin", 1);
  const fs::path root = tmp / "root";
  const auto names = [&] {
    std::vector<std::string> out;
    for (const auto& e : list_toolkits(root))
      if (!e.builtin) out.push_back(e.name);
    return out;
  };

  stand_in("new",
           prints(R"([{"name":"base","kind":"base","repo":"b","description":"","needs":[],"blocks":[],"commits":{}},
    {"name":"control","kind":"optional","repo":"https://example.org/control.git","description":"Control","needs":["optimization"],
     "blocks":["pid","lqr"],"commits":{"v1.0.0":"1111111111111111111111111111111111111111"},"installed":false,"extra":{"a":[1,2,3]}},
    {"name":"../../evil","kind":"optional","repo":"r","commits":{}}])"));
  const auto list = list_toolkits(root);
  const auto control = std::ranges::find_if(list, [](const ToolkitEntry& e) { return e.name == "control"; });
  REQUIRE(control != list.end());
  CHECK(control->needs == std::vector<std::string>{"optimization"});
  CHECK(control->blocks == std::vector<std::string>{"pid", "lqr"});
  CHECK(control->commits.at("v1.0.0") == std::string(40, '1'));
  CHECK(control->repo == "https://example.org/control.git");
  CHECK(names() == std::vector<std::string>{"control"});  // base is the built-in entry; a name that isn't one, skipped

  // an older paperboat (no pins in its list), one that fails, or a reply past 8 MB: none
  const std::vector<std::string> none;
  stand_in("old", prints(R"([{"name":"control","kind":"optional","repo":"r","description":"","installed":false}])"));
  CHECK(names() == none);
  stand_in("broken", prints("not json"));
  CHECK(names() == none);
  stand_in(
      "huge",
      "printf '[{\"name\":\"control\",\"commits\":{},\"description\":\"'; head -c 9000000 /dev/zero | tr '\\0' x; printf '\"}]'");
  CHECK(names() == none);

  // a command (this process, not a server) waits for paperboat: a working one's answer is used at once, a hung one's
  // after 10 s at most, its process killed
  stand_in("hung", "sleep 61; " + prints("[]"));
  auto t0 = std::chrono::steady_clock::now();
  CHECK(names() == none);
  CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(12));
  CHECK(std::chrono::steady_clock::now() - t0 >= std::chrono::seconds(9));
  CHECK(std::system("for i in $(seq 20); do pgrep -f '[s]leep 61' > /dev/null || exit 0; sleep 0.1; done; exit 1") ==
        0);  // killed, its process group with it

  // a long-lived server waits for paperboat's first answer only: after that it takes the last one and asks on a
  // thread; an install still waits, 10 s at most
  paperboat::toolkit::paperboat_in_background(true);
  const std::string only_control = prints(R"([{"name":"control","kind":"optional","repo":"r","commits":{}}])");
  stand_in("served", only_control);
  CHECK(names() == std::vector<std::string>{"control"});
  stand_in("served", "sleep 62; " + prints("[]"));  // the same paperboat, hung from now on
  std::this_thread::sleep_for(std::chrono::milliseconds(5100));  // past the time an answer is kept
  t0 = std::chrono::steady_clock::now();
  CHECK(names() == std::vector<std::string>{"control"});
  CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(2));
  list_toolkit_versions("none", root);
  CHECK(std::chrono::steady_clock::now() - t0 >= std::chrono::seconds(9));
  CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(12));
  CHECK(names() == std::vector<std::string>{"control"});  // a failed ask leaves the last answer
  stand_in("served", prints(R"([{"name":"meshop","kind":"optional","repo":"r","commits":{}}])"));
  std::this_thread::sleep_for(std::chrono::milliseconds(5100));
  CHECK(names() == std::vector<std::string>{"control"});  // asked now, on its thread
  for (int i = 0; i < 100 && names() != std::vector<std::string>{"meshop"}; ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  CHECK(names() == std::vector<std::string>{"meshop"});
  paperboat::toolkit::paperboat_in_background(false);

  for (const auto& [v, old] : saved) old ? setenv(v.c_str(), old->c_str(), 1) : unsetenv(v.c_str());
  fs::remove_all(tmp, ec);
}

TEST_CASE(
    "SIGTERM sent across paperboat's start, over and over: each one reaches the process's own handler, none left running (pb#256)") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_signal_probe";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  fs::create_directories(tmp / "pids");
  // a paperboat that answers at once, and says it ran
  write_file(tmp / "paperboat", "#!/bin/sh\necho $$ > " + (tmp / "pids").string() +
                                    "/$$\n"
                                    "echo '[{\"name\":\"k\",\"kind\":\"optional\",\"repo\":\"r\",\"commits\":{}}]'\n");
  fs::permissions(tmp / "paperboat", fs::perms::owner_all, fs::perm_options::replace);
  const auto r = paperboat::core::ProcessRunner::run_sync(
      {PAPERBOAT_TEST_SIGNAL_PROBE, (tmp / "paperboat").string(), tmp.string(), "300"}, {}, {},
      std::chrono::seconds(120));
  INFO("sent, lost: " << r.stdout_text << r.stderr_text);
  CHECK(r.exit_code == 0);
  int sent = 0;
  std::istringstream(r.stdout_text) >> sent;
  CHECK(sent > 50);
  int left = 0;
  for (const auto& f : fs::directory_iterator(tmp / "pids")) {
    const int pid = std::stoi(f.path().filename().string());
    bool gone = false;
    for (int i = 0; i < 20 && !gone; ++i, std::this_thread::sleep_for(std::chrono::milliseconds(50)))
      gone = ::kill(pid, 0) != 0;
    left += gone ? 0 : 1;
  }
  CHECK(left == 0);
  fs::remove_all(tmp, ec);
}

// Environment variables set for one test, put back after.
struct Env {
  std::vector<std::pair<std::string, std::optional<std::string>>> saved;
  void set(const char* name, const std::optional<std::string>& value) {
    const char* v = std::getenv(name);
    saved.emplace_back(name, v ? std::optional<std::string>(v) : std::nullopt);
    value ? setenv(name, value->c_str(), 1) : unsetenv(name);
  }
  ~Env() {
    for (auto it = saved.rbegin(); it != saved.rend(); ++it)
      it->second ? setenv(it->first.c_str(), it->second->c_str(), 1) : unsetenv(it->first.c_str());
  }
};

TEST_CASE(
    "an installed Simplicial without CMake or a C++ compiler says so before it installs anything (paperboat#444)") {
  // An app's release folder (an SDK, no engine sources) builds an optional toolkit as a native plugin with the host's
  // CMake: the scratchpad and Python and Julia stations load it. A C++ station gets the toolkit from Paperboat's build
  // image instead (paperboat#392). Missing tools are named up front, not "sh: cmake: command not found" from a
  // half-done install that leaves the toolkit listed as installed.
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_no_cmake";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path release = tmp / "simplicial";
  write_file(release / "lib" / "cmake" / "Paperboat" / "PaperboatConfig.cmake", "# an installed SDK\n");
  const fs::path source = tmp / "source-solo";
  write_file(source / "toolkit.toml", "name = \"solo\"\noptional = true\nregister = [\"register_solo\"]\n");
  write_file(source / "CMakeLists.txt", "add_library(paperboat_fixture_solo INTERFACE)\n");
  const stand_in::UsePaperboat listing(stand_in::paperboat(
      tmp / "listing",
      "[[toolkits]]\nname = \"solo\"\nkind = \"optional\"\nrepo = \"" + source.generic_string() + "\"\n"));
  const fs::path bin = tmp / "bin";
  fs::create_directories(bin);
  const auto tool = [&](const char* name) {
    write_file(bin / name, "#!/bin/sh\nexit 0\n");
    fs::permissions(bin / name, fs::perms::owner_all, fs::perm_options::add);
  };
  Env env;
  env.set("PAPERBOAT_HOME", (tmp / "home").string());
  env.set("PATH", bin.string());
  env.set("CXX", std::nullopt);
  REQUIRE(paperboat::toolkit::toolkits_dir(release) == tmp / "home" / "toolkits");

  // The tools, asked as the install asks: CMake by the command a plugin build would run, a compiler on PATH or $CXX.
  // (The install itself finds this test's own build's cmake through its CMakeCache, beside the test binary, so a
  // missing CMake is checked here, and the install with a missing compiler below.)
  CHECK(paperboat::toolkit::plugin_build_tools_missing("cmake") ==
        "CMake (cmake) and a C++ compiler (c++, g++ or clang++)");
  CHECK(paperboat::toolkit::plugin_build_tools_missing((tmp / "gone" / "cmake").string())
            .starts_with("CMake (cmake) and"));
  tool("cmake");
  CHECK(paperboat::toolkit::plugin_build_tools_missing("cmake") == "a C++ compiler (c++, g++ or clang++)");
  CHECK(paperboat::toolkit::plugin_build_tools_missing((bin / "cmake").string()) ==
        "a C++ compiler (c++, g++ or clang++)");
  tool("my-cxx");
  env.set("CXX", "my-cxx -std=c++20");
  CHECK(paperboat::toolkit::plugin_build_tools_missing("cmake").empty());
  fs::remove(bin / "cmake");
  CHECK(paperboat::toolkit::plugin_build_tools_missing("cmake") == "CMake (cmake)");
  env.set("CXX", "no-such-cxx");
  CHECK(paperboat::toolkit::plugin_build_tools_missing((bin / "my-cxx").string()) ==
        "a C++ compiler (CXX is no-such-cxx)");

  // The install with no compiler: it stops before writing anything, naming it and who doesn't need it
  env.set("CXX", std::nullopt);
  fs::remove(bin / "my-cxx");
  const auto r = install_toolkit("solo", "local", release, HostBuild{}, {});
  CAPTURE(r.message);
  CHECK_FALSE(r.ok);
  CHECK(r.message.find("a C++ compiler (c++, g++ or clang++)") != std::string::npos);
  CHECK(r.message.find("install the toolkit again") != std::string::npos);
  CHECK(r.message.find("C++ station") != std::string::npos);
  CHECK(r.message.find("command not found") == std::string::npos);
  CHECK(r.message.find("Install it: " + paperboat::toolkit::plugin_build_tools_command(false, true)) !=
        std::string::npos);
  // nothing was written: the toolkit is not listed as installed
  CHECK_FALSE(fs::exists(tmp / "home" / "toolkits" / "solo"));
  const auto list = list_toolkits(release, {});
  const auto solo = std::ranges::find_if(list, [](const auto& t) { return t.name == "solo"; });
  REQUIRE(solo != list.end());
  CHECK_FALSE(solo->installed);
  fs::remove_all(tmp, ec);
}

TEST_CASE("a board's package with no block of its own installs on a computer with no compiler") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_board";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path release = tmp / "simplicial", mine = tmp / "rover";
  write_file(release / "lib" / "cmake" / "Paperboat" / "PaperboatConfig.cmake", "# an installed SDK\n");
  write_file(mine / "toolkit.toml", "name = \"rover\"\nversion = \"0.1.0\"\n");
  write_file(mine / "targets" / "mk2.toml", "name = \"Rover Mk2\"\n");
  // Paperboat's list names another toolkit: this one is the person's own
  const stand_in::UsePaperboat listing(
      stand_in::paperboat(tmp / "listing", "[[toolkits]]\nname = \"solo\"\nkind = \"optional\"\nrepo = \"nowhere\"\n"));
  fs::create_directories(tmp / "bin");
  Env env;
  env.set("PAPERBOAT_HOME", (tmp / "home").string());
  env.set("PATH", (tmp / "bin").string());
  env.set("CXX", std::nullopt);

  const auto r = install_toolkit_from(mine.string(), release, HostBuild{}, {});
  CAPTURE(r.message);
  REQUIRE(r.ok);
  const fs::path installed = tmp / "home" / "toolkits" / "rover";
  CHECK(fs::is_regular_file(installed / "targets" / "mk2.toml"));
  CHECK_FALSE(fs::exists(installed / ".installing"));
  CHECK_FALSE(fs::exists(tmp / "home" / "toolkits" / ".build"));
  fs::remove_all(tmp, ec);
}

TEST_CASE(
    "a toolkit's plugin is configured asking for the toolkit, so a retry after its dependency is installed builds (#362)") {
  // `option(PAPERBOAT_WITH_OPENCV ... ${OpenCV_FOUND})` keeps its first answer in the build folder's cache: configured
  // without OpenCV it stayed OFF, and the install failed the same way after OpenCV was installed. Each configure now
  // asks for the toolkit and what it requires, whatever the cache answered.
  CHECK(paperboat::toolkit::plugin_configure_flags({"opencv"}) ==
        std::vector<std::string>{"-DPAPERBOAT_WITH_OPENCV=ON"});
  CHECK(paperboat::toolkit::plugin_configure_flags({"optimization", "control", "solo-cv"}) ==
        std::vector<std::string>{"-DPAPERBOAT_WITH_OPTIMIZATION=ON", "-DPAPERBOAT_WITH_CONTROL=ON",
                                 "-DPAPERBOAT_WITH_SOLO_CV=ON"});
  CHECK(paperboat::toolkit::plugin_configure_flags({}).empty());
}

TEST_CASE("installs run one at a time: a second waits for the first (#178)") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_one_at_a_time";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path root = tmp / "repo";
  const fs::path source = tmp / "source-solo";
  write_file(source / "toolkit.toml", "name = \"solo\"\noptional = true\nregister = [\"register_solo\"]\n");
  write_file(source / "CMakeLists.txt", "add_library(paperboat_fixture_solo INTERFACE)\n");
  const stand_in::UsePaperboat listing(stand_in::paperboat(
      tmp / "listing",
      "[[toolkits]]\nname = \"solo\"\nkind = \"optional\"\nrepo = \"" + source.generic_string() + "\"\n"));

  // the first install holds in its log until it is let go; the second, in another thread meanwhile, must not start
  std::mutex mutex;
  std::condition_variable changed;
  bool first_in = false, release = false, second_started = false;
  std::thread first([&] {
    const auto r = install_toolkit("solo", "local", root, no_rebuild(), [&](std::string_view, std::string_view text) {
      if (!text.starts_with("installing toolkit")) return;
      std::unique_lock lock(mutex);
      first_in = true;
      changed.notify_all();
      changed.wait(lock, [&] { return release; });
    });
    CHECK(r.ok);
  });
  {
    std::unique_lock lock(mutex);
    changed.wait(lock, [&] { return first_in; });
  }
  std::thread second([&] {
    const auto r = install_toolkit("solo", "local", root, no_rebuild(), [&](std::string_view, std::string_view text) {
      if (!text.starts_with("installing toolkit")) return;
      std::lock_guard lock(mutex);
      second_started = true;
    });
    CHECK(r.ok);
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  {
    std::lock_guard lock(mutex);
    CHECK_FALSE(second_started);
    release = true;
  }
  changed.notify_all();
  first.join();
  second.join();
  CHECK(second_started);
  CHECK(fs::is_regular_file(root / "engine" / "toolkit" / "solo" / "toolkit.toml"));
  fs::remove_all(tmp, ec);
}

TEST_CASE("an install waits for one in another process: the toolkits folder's lock file (#212)") {
  const fs::path tmp = fs::temp_directory_path() / "paperboat_toolkit_across_processes";
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path root = tmp / "repo";
  const fs::path source = tmp / "source-solo";
  write_file(source / "toolkit.toml", "name = \"solo\"\noptional = true\nregister = [\"register_solo\"]\n");
  write_file(source / "CMakeLists.txt", "add_library(paperboat_fixture_solo INTERFACE)\n");
  const stand_in::UsePaperboat listing(stand_in::paperboat(
      tmp / "listing",
      "[[toolkits]]\nname = \"solo\"\nkind = \"optional\"\nrepo = \"" + source.generic_string() + "\"\n"));

  // another process's install, as the lock file sees it: an flock on its own open of the file
  fs::create_directories(root / "engine" / "toolkit");
  const int other = ::open((root / "engine" / "toolkit" / ".install.lock").c_str(), O_RDWR | O_CREAT, 0600);
  REQUIRE(other >= 0);
  REQUIRE(::flock(other, LOCK_EX) == 0);
  std::atomic<bool> started = false, waiting = false;
  std::thread ours([&] {
    const auto r = install_toolkit("solo", "local", root, no_rebuild(), [&](std::string_view, std::string_view text) {
      if (text.starts_with("installing toolkit")) started = true;
      if (text.starts_with("waiting for another toolkit install")) waiting = true;
    });
    CHECK(r.ok);
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  CHECK_FALSE(started);  // it waits for the other
  CHECK(waiting);  // and says so
  ::close(other);  // the other is done
  ours.join();
  CHECK(started);
  CHECK(fs::is_regular_file(root / "engine" / "toolkit" / "solo" / "toolkit.toml"));
  fs::remove_all(tmp, ec);
}

// The web parts the page loads (simplicial#400, paperboat#452): an installed toolkit's (`toolkit install` bundles it into
// its folder's web-dist/), else the one a station module's build put in $PAPERBOAT_HOME/web-parts/<name>@<version>/ for
// a toolkit it links from the build image (the newest version of each); nothing else, and only a folder with index.js.
TEST_CASE("web parts: an installed toolkit's, else the newest a module build put in the paperboat home") {
  const fs::path tmp = fs::temp_directory_path() / ("paperboat_web_parts_" + std::to_string(::getpid()));
  std::error_code ec;
  fs::remove_all(tmp, ec);
  const fs::path release = tmp / "simplicial", home = tmp / "home";
  write_file(release / "lib" / "cmake" / "Paperboat" / "PaperboatConfig.cmake", "# an installed SDK\n");
  Env env;
  env.set("PAPERBOAT_HOME", home.string());
  REQUIRE(paperboat::toolkit::toolkits_dir(release) == home / "toolkits");
  CHECK(paperboat::toolkit::web_parts(release).empty());

  write_file(home / "toolkits" / "opencv" / "web-dist" / "index.js", "export function register() {}\n");
  write_file(home / "toolkits" / "meshop" / "toolkit.toml", "name = \"meshop\"\n");  // installed, no web part
  write_file(home / "web-parts" / "opencv@0.2.2" / "index.js", "// the module's: the installed one comes first\n");
  write_file(home / "web-parts" / "control@0.3.0" / "index.js", "// older\n");
  write_file(home / "web-parts" / "control@0.10.0" / "index.js", "// newest\n");
  write_file(home / "web-parts" / "control@0.10.0" / "index.css", ".x {}\n");
  write_file(home / "web-parts" / "optimization@0.1.1" / "index.css", "/* no bundle */\n");
  write_file(home / "web-parts" / "noversion" / "index.js", "\n");
  write_file(home / "web-parts" / ".hidden@1.0.0" / "index.js", "\n");
  write_file(home / "web-parts" / "bad name@1.0.0" / "index.js", "\n");
  write_file(home / "web-parts" / "stray.js", "\n");

  const auto parts = paperboat::toolkit::web_parts(release);
  REQUIRE(parts.size() == 2);
  CHECK(parts[0].name == "control");
  CHECK(parts[0].dir == home / "web-parts" / "control@0.10.0");
  CHECK(parts[0].version == "0.10.0");
  CHECK(parts[1].name == "opencv");
  CHECK(parts[1].dir == home / "toolkits" / "opencv" / "web-dist");
  CHECK(parts[1].version.empty());
  CHECK(paperboat::toolkit::web_part_dir(release, "control") == home / "web-parts" / "control@0.10.0");
  CHECK(paperboat::toolkit::web_part_dir(release, "opencv") == home / "toolkits" / "opencv" / "web-dist");
  for (const char* none : {"meshop", "optimization", "noversion", ".hidden", "..", "bad name", ""})
    CHECK(paperboat::toolkit::web_part_dir(release, none).empty());

  // what the page server serves of them: index.js and index.css only, and never through a link out of their folders
  using paperboat::toolkit::web_part_file;
  CHECK(web_part_file(release, "opencv", "index.js") ==
        fs::canonical(home / "toolkits" / "opencv" / "web-dist" / "index.js"));
  CHECK(web_part_file(release, "control", "index.css") ==
        fs::canonical(home / "web-parts" / "control@0.10.0" / "index.css"));
  CHECK(web_part_file(release, "opencv", "index.css").empty());  // it has none
  for (const char* other : {"toolkit.toml", "../toolkit.toml", "../../toolkits/meshop/toolkit.toml", "", "index.js/"})
    CHECK(web_part_file(release, "opencv", other).empty());
  write_file(tmp / "outside" / "index.js", "// not a toolkit's\n");
  fs::create_directories(home / "toolkits" / "linked");
  fs::create_directory_symlink(tmp / "outside", home / "toolkits" / "linked" / "web-dist");
  fs::create_directories(home / "toolkits" / "filelink" / "web-dist");
  fs::create_symlink(tmp / "outside" / "index.js", home / "toolkits" / "filelink" / "web-dist" / "index.js");
  CHECK(web_part_file(release, "linked", "index.js").empty());
  CHECK(web_part_file(release, "filelink", "index.js").empty());
  fs::remove_all(tmp, ec);
}

// QA of P8 (paperboat#260), B1: the message names exactly what to install, for this computer's system
TEST_CASE("a missing CMake or compiler comes with the command that installs it on each system") {
  using paperboat::toolkit::plugin_build_tools_command;
  const std::string fedora = "NAME=\"Fedora Linux\"\nID=fedora\nVERSION_ID=43\n";
  const std::string ubuntu = "NAME=\"Ubuntu\"\nID=ubuntu\nID_LIKE=debian\n";
  const std::string rocky = "ID=\"rocky\"\nID_LIKE=\"rhel centos fedora\"\n";
  CHECK(plugin_build_tools_command(true, true, "linux", fedora) == "sudo dnf install cmake gcc-c++");
  CHECK(plugin_build_tools_command(true, false, "linux", fedora) == "sudo dnf install cmake");
  CHECK(plugin_build_tools_command(false, true, "linux", rocky) == "sudo dnf install gcc-c++");
  CHECK(plugin_build_tools_command(true, true, "linux", ubuntu) == "sudo apt install cmake g++");
  CHECK(plugin_build_tools_command(true, true, "linux", "ID=debian\n") == "sudo apt install cmake g++");
  CHECK(plugin_build_tools_command(true, true, "linux", "ID=opensuse-tumbleweed\nID_LIKE=\"opensuse suse\"\n") ==
        "sudo zypper install cmake gcc-c++");
  CHECK(plugin_build_tools_command(true, true, "linux", "ID=arch\n") == "sudo pacman -S cmake gcc");
  CHECK(plugin_build_tools_command(true, true, "linux", "ID=alpine\n") == "sudo apk add cmake g++");
  // a system it doesn't know: the common ones, each named
  CHECK(
      plugin_build_tools_command(true, true, "linux", "ID=nixos\n") ==
      "sudo dnf install cmake gcc-c++ (Fedora), sudo apt install cmake g++ (Debian, Ubuntu), or your system's packages for CMake and a C++ compiler");
  CHECK(plugin_build_tools_command(true, true, "macos", "") == "xcode-select --install, then brew install cmake");
  CHECK(plugin_build_tools_command(false, true, "macos", "") == "xcode-select --install");
  CHECK(plugin_build_tools_command(true, false, "macos", "") == "brew install cmake");
  CHECK(
      plugin_build_tools_command(true, true, "windows", "") ==
      "winget install Kitware.CMake, then Visual Studio Build Tools with \"Desktop development with C++\" (winget install Microsoft.VisualStudio.2022.BuildTools)");
  CHECK(plugin_build_tools_command(true, false, "windows", "") == "winget install Kitware.CMake");
  CHECK(plugin_build_tools_command(false, false, "linux", fedora).empty());
}

#ifndef _WIN32
// git and CMake: started with their arguments, not as one shell string (#184)
TEST_CASE("an install's commands keep this process's TMPDIR, and ask on the terminal only from a command line (#184)") {
  namespace tk = paperboat::toolkit;
  const fs::path own = fs::temp_directory_path() / "pb_own_tmpdir";
  fs::create_directories(own);
  const char* was = std::getenv("TMPDIR");
  const std::string saved = was ? was : "";
  setenv("TMPDIR", own.c_str(), 1);
  std::string out;
  CHECK(tk::run_command({"sh", "-c", "echo \"$TMPDIR\""}, {}, {}, nullptr, &out) == 0);
  CHECK(out == own.string() + "\n");
  // a command line's: in its process group, so git can ask for a password on the terminal and Ctrl-C ends both
  const std::vector<std::string> group = {"sh", "-c", "echo \"$(ps -o pgid= -p $$) ${GIT_TERMINAL_PROMPT:-asks}\""};
  out.clear();  // it adds to what is there
  CHECK(tk::run_command(group, {}, {}, nullptr, &out) == 0);
  CHECK(std::stoi(out) == ::getpgrp());
  CHECK(out.find("asks") != std::string::npos);
  // a server's: a group of its own, which the server ends as it stops, and nobody to answer a question
  tk::paperboat_in_background(true);
  out.clear();
  CHECK(tk::run_command(group, {}, {}, nullptr, &out) == 0);
  tk::paperboat_in_background(false);
  CHECK(std::stoi(out) != ::getpgrp());
  CHECK(out.find(" 0") != std::string::npos);
  std::string last;
  CHECK(tk::run_command({"no-such-tool-184"}, {}, {}, &last) != 0);
  CHECK(last.find("no-such-tool-184") != std::string::npos);
  if (was) setenv("TMPDIR", saved.c_str(), 1);
  else unsetenv("TMPDIR");
  fs::remove_all(own);
}
#endif
