// The workspace and the store every app shares under $PAPERBOAT_HOME (workspace.hpp).
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <string>
#include <fstream>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "paperboat/core/workspace.hpp"

namespace fs = std::filesystem;
namespace ws = paperboat::core::workspace;
using nlohmann::json;

namespace {

// Variables as the case found them, put back when this goes, however the case ends.
struct Kept {
  std::vector<std::pair<const char*, std::optional<std::string>>> was;
  explicit Kept(std::initializer_list<const char*> names) {
    for (const char* name : names) {
      const char* value = std::getenv(name);
      was.emplace_back(name, value ? std::optional<std::string>(value) : std::nullopt);
    }
  }
  ~Kept() {
    for (const auto& [name, value] : was) value ? setenv(name, value->c_str(), 1) : unsetenv(name);
  }
  Kept(const Kept&) = delete;
  Kept& operator=(const Kept&) = delete;
};

}  // namespace

TEST_CASE("$PAPERBOAT_HOME, else $XDG_DATA_HOME/paperboat, else ~/.local/share/paperboat") {
  const Kept env{"PAPERBOAT_HOME", "XDG_DATA_HOME"};
  setenv("PAPERBOAT_HOME", "/tmp/pb-home", 1);
  CHECK(ws::home() == fs::path("/tmp/pb-home"));
  unsetenv("PAPERBOAT_HOME");
  setenv("XDG_DATA_HOME", "/tmp/xdg", 1);
  CHECK(ws::home() == fs::path("/tmp/xdg/paperboat"));
  unsetenv("XDG_DATA_HOME");
  CHECK(ws::home() == fs::path(std::getenv("HOME")) / ".local" / "share" / "paperboat");
}

TEST_CASE("recent.json: newest first, one per kind and path, 40 at most, written whole") {
  const fs::path home = fs::temp_directory_path() / "pb_ws_recent";
  fs::remove_all(home);
  const Kept env{"PAPERBOAT_HOME", "PAPERBOAT_BIN"};
  setenv("PAPERBOAT_HOME", home.c_str(), 1);
  // no CLI: examples::inside would run `paperboat example list`, which keeps its own files in this home
  setenv("PAPERBOAT_BIN", "/nonexistent/paperboat", 1);
  CHECK(ws::recent() == json{{"version", 1}, {"recent", json::array()}});  // no file yet
  ws::remember("folder", "/p/tank-level");
  ws::remember("file", "/hubs/lab/a.psf", "h1");
  ws::remember("folder", "/p/tank-level");  // again: it moves up, once
  auto list = ws::recent()["recent"];
  REQUIRE(list.size() == 2);
  CHECK(list[0]["path"] == "/p/tank-level");
  CHECK(list[0]["app"] == "simplicial");
  CHECK(
      list[1] ==
      json{{"kind", "file"}, {"path", "/hubs/lab/a.psf"}, {"hub", "h1"}, {"app", "simplicial"}, {"at", list[1]["at"]}});
  ws::remember("file", "/p/tank-level");  // another kind, the same path: its own entry
  CHECK(ws::recent()["recent"].size() == 3);
  for (int i = 0; i < 50; ++i) ws::remember("file", "/f/" + std::to_string(i) + ".psf");
  list = ws::recent()["recent"];
  CHECK(list.size() == ws::kRecentMax);
  CHECK(list[0]["path"] == "/f/49.psf");
  int files = 0;
  for (const auto& e : fs::directory_iterator(home)) files += e.path().extension() == ".tmp" ? 100 : 1;
  CHECK(files == 1);  // recent.json, no temp file left
  std::ofstream(home / "recent.json")
      << "{\"recent\": [{\"kind\": \"nope\", \"path\": \"/x\", \"at\": 1}, {\"kind\": \"hub\", \"path\": \"/h\", \"at\": 2}]";
  CHECK(ws::recent()["recent"].empty());  // broken: an empty list
  std::ofstream(home / "recent.json")
      << "{\"recent\": [{\"kind\": \"nope\", \"path\": \"/x\", \"at\": 1}, {\"kind\": \"hub\", \"path\": \"/h\", \"at\": 2}]}";
  CHECK(ws::recent()["recent"].size() == 1);  // an entry it can't read is left out
  ws::forget();
  CHECK(ws::recent()["recent"].empty());
  fs::remove_all(home);
}

TEST_CASE("settings.json as paperboat settings reads it: {} without a CLI or an answer that isn't an object") {
  const fs::path dir = fs::temp_directory_path() / "pb_ws_settings";
  fs::remove_all(dir);
  fs::create_directories(dir);
  const fs::path cli = dir / "paperboat";
  std::ofstream(cli)
      << "#!/bin/sh\n[ \"$*\" = \"settings --json\" ] && echo '{\"version\": 1, \"editor.keymap\": \"vim\", \"launcher\": {\"tray\": true}}'\n";
  fs::permissions(cli, fs::perms::owner_all);
  CHECK(ws::settings(cli.string())["editor.keymap"] == "vim");   // what the CLI says, every key
  CHECK(ws::settings(cli.string())["launcher"]["tray"] == true);
  CHECK(ws::settings((dir / "none").string()) == json::object());
  std::ofstream(cli) << "#!/bin/sh\necho '[1]'\n";
  CHECK(ws::settings(cli.string()) == json::object());
  fs::remove_all(dir);
}

TEST_CASE("a folder in a hub is the hub; any other is itself; a typed path") {
  const fs::path dir = fs::temp_directory_path() / "pb_ws_place";
  fs::remove_all(dir);
  fs::create_directories(dir / "lab" / "flows");
  fs::create_directories(dir / "lab-2");
  const auto toml = [&](const fs::path& folder, const std::string& text) {
    fs::create_directories(folder / ".paperboat");
    std::ofstream(folder / ".paperboat" / "hub.toml") << text;
  };
  // a hub by its own file, whatever any list says
  toml(dir / "lab", "schema = 3\nid = \"h1\"\nname = \"tank-lab\"\n");
  const auto lab = fs::weakly_canonical(dir / "lab").string();
  CHECK(ws::place_of(dir / "lab" / "flows") ==
        json{{"kind", "hub"}, {"root", lab}, {"name", "tank-lab"}, {"hub", "h1"}});
  CHECK(ws::place_of(dir / "lab")["hub"] == "h1");
  const json plain = {{"kind", "folder"}, {"root", fs::weakly_canonical(dir / "lab-2").string()}, {"name", "lab-2"}};
  CHECK(ws::place_of(dir / "lab-2") == plain);
  // settings of its own, no id: not a hub
  toml(dir / "lab-2", "name = \"notes\"\n[packages]\nid = \"not-the-hubs\"\n");
  CHECK(ws::place_of(dir / "lab-2") == plain);
  // the nearest hub around a folder, its name the folder's where the file has none
  toml(dir / "lab" / "flows" / "inner", "id = \"h2\"\n");
  CHECK(ws::place_of(dir / "lab" / "flows" / "inner")["hub"] == "h2");
  CHECK(ws::place_of(dir / "lab" / "flows" / "inner")["name"] == "inner");
  // not strict TOML: its id and name lines, as Paperboat and Malachite read it
  toml(dir / "lab", "id = \"h1\"\r\nname = \"Tank\"  # ours\r\nkeep = a year\n[packages]\nid = \"x\"\n");
  CHECK(ws::place_of(dir / "lab") == json{{"kind", "hub"}, {"root", lab}, {"name", "Tank"}, {"hub", "h1"}});
  // there and can't be read: a hub still, never a plain folder
  for (const char* text : {"", "  \n", "keep = a year\n"}) {
    INFO(text);
    toml(dir / "lab", text);
    const json at = ws::place_of(dir / "lab" / "flows");
    CHECK(at["kind"] == "hub");
    CHECK(at["root"] == lab);
    CHECK(at["hub"] == "");
    CHECK(at["problem"].get<std::string>().find("hub.toml can't be read: ") != std::string::npos);
  }
  CHECK(ws::typed("~/p/x.psf") == fs::path(std::getenv("HOME")) / "p" / "x.psf");
  CHECK(ws::typed("/a/../b") == fs::path("/b"));
  CHECK(ws::typed("~") == fs::path(std::getenv("HOME")));  // no trailing /: the page shows it as ~
  CHECK(ws::typed("relative/x").empty());
  fs::remove_all(dir);
}
