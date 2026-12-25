// The files a station's meshes are in, as a page gets them over the station's WebSocket (file.get): in pieces, and only
// the files that a mesh of the station names, or that such a file names itself, beneath the station's folder.

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

#include <unistd.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>
#include <nlohmann/json.hpp>

#include "paperboat/core/server.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/registry.hpp"
#include "paperboat/toolkit/scene.hpp"
#include "paperboat/toolkit/station.hpp"

namespace core = paperboat::core;
namespace tk = paperboat::toolkit;
namespace fs = std::filesystem;
using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::EndsWith;
using json = nlohmann::json;

namespace {

// A part drawn from a file, which its property names.
struct Part final : tk::StationObject {
  explicit Part(const tk::Values& p) : file(tk::get_text(p, "file")) {}
  tk::Values read() const override { return {}; }
  void step(const tk::Context&, const tk::Values&) override {}
  std::vector<tk::Entity> entities(const std::string& id, double z) const override {
    return {tk::scene::mesh_file(id + "/mesh", file, {1, 0, z}, 0.001)};
  }
  std::string file;
};

json station_with(const std::string& file) {
  return {{"objects", json::array({{{"id", "part"}, {"type", "part"}, {"props", {{"file", file}}}}})}};
}

// A station in a folder of its own, served, whose part is `meshes/arm.stl`.
struct Served {
  fs::path dir = fs::temp_directory_path() / ("pb_mesh_files_" + std::to_string(::getpid()));
  int port = 23000 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 900);
  tk::Registry registry = tk::builtins();  // the catalog points at its templates
  tk::Catalog catalog;
  core::Station station;
  std::unique_ptr<core::Server> server;

  Served() {
    ix::initNetSystem();
    fs::remove_all(dir);
    registry.add(tk::define_object<Part>(
        "parts", {.type = "part", .label = "Part", .role = "body", .props = {{.id = "file", .type = "text"}}}));
    catalog = tk::load_descriptor(
        "domain = \"parts\"\n[station]\nobjects = [{ id = \"part\", type = \"part\", props = { file = \"meshes/arm.stl\" } }]\n",
        registry);
    catalog.dir = dir / "station";
    station = {.engine = "test", .catalog = &catalog};
    server = std::make_unique<core::Server>(station, port);
    REQUIRE(server->start().empty());
  }
  ~Served() {
    server.reset();
    fs::remove_all(dir);
  }
  void put(const std::string& name, const std::string& bytes) const {
    const fs::path file = catalog.dir / name;
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << bytes;
  }
};

// A page: its socket, and what it heard.
struct Page {
  ix::WebSocket ws;
  std::mutex mutex;
  std::condition_variable changed;
  std::deque<json> heard;  // a piece's bytes under "bytes"

  explicit Page(int port) {
    ws.setUrl("ws://127.0.0.1:" + std::to_string(port));
    ws.disableAutomaticReconnection();
    ws.setOnMessageCallback([this](const ix::WebSocketMessagePtr& m) {
      if (m->type != ix::WebSocketMessageType::Message) return;
      json message;
      if (m->binary) {
        std::size_t head = 0;
        for (std::size_t i = 0; i < 4; ++i) head |= std::size_t{static_cast<unsigned char>(m->str.at(i))} << (8 * i);
        message = json::parse(m->str.substr(4, head));
        message["bytes"] = m->str.substr(4 + head);
      } else {
        message = json::parse(m->str);
      }
      std::lock_guard lock(mutex);
      heard.push_back(std::move(message));
      changed.notify_all();
    });
    ws.start();
    next("graph.load");  // the handshake's last
  }
  ~Page() { ws.stop(); }

  // The next message of this type; what came before it goes.
  json next(const std::string& type) {
    std::unique_lock lock(mutex);
    const auto there = [&] {
      while (!heard.empty() && heard.front().value("type", "") != type) heard.pop_front();
      return !heard.empty();
    };
    REQUIRE(changed.wait_for(lock, std::chrono::seconds(10), there));
    json message = std::move(heard.front());
    heard.pop_front();
    return message;
  }
  json ask(const std::string& name, std::uint64_t at = 0) {
    ws.sendText(json{{"type", "file.get"}, {"name", name}, {"at", at}}.dump());
    return next("file");
  }
  // The whole file, or why there is none.
  std::string file(const std::string& name) {
    std::string bytes;
    for (;;) {
      const json piece = ask(name, bytes.size());
      CHECK(piece["name"] == name);
      if (piece.contains("error")) return "none: " + piece["error"].get<std::string>();
      CHECK(piece["at"] == bytes.size());
      bytes += piece["bytes"].get_ref<const std::string&>();
      if (bytes.size() >= piece["size"].get<std::size_t>() || piece["bytes"].empty()) return bytes;
    }
  }
  json part_is(const std::string& name) {
    ws.sendText(json{{"type", "station.set"}, {"station", station_with(name)}}.dump());
    return next("scene")["entities"][0];
  }
};

}  // namespace

TEST_CASE("a page gets the file a station's mesh is in, a piece at a time") {
  const Served served;
  std::string stl(2'500'000, '\0');
  for (std::size_t i = 0; i < stl.size(); ++i) stl[i] = static_cast<char>(i * 7 + i / 251);
  served.put("meshes/arm.stl", stl);

  Page page(served.port);
  const json entity = page.part_is("meshes/arm.stl");
  CHECK(entity["shape"] == "mesh");
  CHECK(entity["src"] == "meshes/arm.stl");
  CHECK(entity["scale"] == json::array({0.001, 0.001, 0.001}));
  CHECK_FALSE(entity.contains("color"));  // the file's own

  CHECK(page.ask("meshes/arm.stl")["bytes"].get<std::string>().size() == 1024 * 1024);
  CHECK((page.file("meshes/arm.stl") == stl));
  CHECK(page.ask("meshes/arm.stl", stl.size())["bytes"] == "");  // from its end on: nothing
}

TEST_CASE("a page gets no other file of the station, and none outside its folder") {
  const Served served;
  served.put("meshes/arm.stl", "solid arm");
  served.put("meshes/other.stl", "solid other");
  served.put("station.toml", "name = \"parts\"\n");
  served.put("../outside.stl", "solid outside");
  Page page(served.port);
  CHECK(page.file("meshes/arm.stl") == "solid arm");  // the starter's, with no word from the page

  for (const char* name : {"station.toml", "meshes/other.stl", "meshes", "", "../outside.stl", "meshes/arm.stl/.."})
    CHECK_THAT(page.file(name), ContainsSubstring("no mesh of this station is in it"));

  // named by a mesh: another file of the folder comes, for every page
  Page other(served.port);
  page.part_is("meshes/other.stl");
  CHECK(other.file("meshes/other.stl") == "solid other");

  page.part_is("station.toml");
  CHECK_THAT(page.file("station.toml"), ContainsSubstring("it is no mesh file"));
  for (const std::string& name : {std::string("../outside.stl"), (served.dir / "outside.stl").string()}) {
    page.part_is(name);
    CHECK_THAT(page.file(name), ContainsSubstring("it is outside the station's folder"));
  }
  page.part_is("meshes/gone.stl");
  CHECK_THAT(page.file("meshes/gone.stl"), EndsWith("it isn't in the station's folder"));
  fs::create_symlink(served.dir / "outside.stl", served.catalog.dir / "meshes/link.stl");
  page.part_is("meshes/link.stl");
  CHECK_THAT(page.file("meshes/link.stl"), ContainsSubstring("it is a link"));
}

TEST_CASE("a page gets the files a mesh file names beside itself") {
  const Served served;
  served.put("meshes/arm.obj",
             "# an arm\r\nmtllib looks/arm.mtl\r\nmtllib ../station.mtl\nmtllib notes.txt\nv 0 0 0\n");
  served.put("meshes/looks/arm.mtl",
             "newmtl wood\n  map_Kd -s 2 2 1 -bm 0.5 my wood.png\nmap_bump bumps.png\nmap_Kd ../../outside.png\n");
  served.put("meshes/looks/my wood.png", "wood");
  served.put("meshes/looks/bumps.png", "bumps");
  served.put("meshes/notes.txt", "notes");
  served.put("station.mtl", "map_Kd meshes/looks/bumps.png\n");
  served.put("outside.png", "outside");
  const std::string gltf = R"({"buffers":[{"uri":"my%20arm.bin"},{"uri":"data:,x"},{"uri":"notes.txt"},{}],
                               "images":[{"uri":"looks\/bumps.png"},{"uri":"https://example.org/a.png"},3]})";
  served.put("meshes/arm.gltf", gltf);
  const auto size = static_cast<char>(gltf.size());  // under 256
  served.put("meshes/arm.glb",
             std::string("glTF\2\0\0\0\0\0\0\0", 12) + size + std::string("\0\0\0JSON", 7) + gltf + "the rest");
  served.put("meshes/my arm.bin", "numbers");
  REQUIRE(gltf.size() < 256);

  Page page(served.port);
  CHECK_THAT(page.file("meshes/looks/arm.mtl"), ContainsSubstring("no mesh of this station"));
  page.part_is("meshes/arm.obj");
  CHECK(page.file("meshes/looks/my wood.png") == "wood");
  CHECK_THAT(page.file("meshes/looks/arm.mtl"), ContainsSubstring("newmtl wood"));
  for (const char* name : {"meshes/looks/bumps.png", "meshes/notes.txt", "station.mtl", "outside.png"})
    CHECK_THAT(page.file(name), ContainsSubstring("no mesh of this station"));

  page.part_is("meshes/arm.glb");
  CHECK(page.file("meshes/my arm.bin") == "numbers");
  CHECK(page.file("meshes/looks/bumps.png") == "bumps");
  CHECK_THAT(page.file("meshes/notes.txt"), ContainsSubstring("no mesh of this station"));
}
