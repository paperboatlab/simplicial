#pragma once

// The files a station's meshes are in (mesh_file, toolkit/scene.hpp), for the pages that draw them: `file.get` of the
// protocol. A page may ask for a file that a mesh of the station names, and for what such a file names itself (an OBJ's
// materials and their pictures, a glTF's data and pictures); the rest of the station's folder is not a page's to read.

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

namespace paperboat::core {

// Thread-safe: one per station, for all its connections, as a page watches runs that others started.
class MeshFiles {
 public:
  // `dir`: the station's folder. Every file is opened beneath it and through no link (paperboat::files).
  explicit MeshFiles(std::filesystem::path dir) : dir_(std::move(dir)) {}

  // A message to a page: the file of each mesh in a `scene` or `scene.patch` may be asked for from now on.
  void saw(const nlohmann::json& message);

  // The bytes of the file `name` from `at` on, at most kPiece of them, and how large it is. Throws std::runtime_error,
  // saying why a page can't have it.
  struct Piece {
    std::string bytes = {};
    std::uint64_t size = 0;
  };
  Piece read(const std::string& name, std::uint64_t at);

  static constexpr std::size_t kPiece = 1024 * 1024;
  static constexpr std::uint64_t kMost = 200'000'000;  // the kit reads no larger mesh file (MESH_LIMITS)

 private:
  bool named(const std::string& name);

  std::filesystem::path dir_;
  std::mutex mutex_;  // guards the two sets, never held while a file is read
  std::set<std::string> meshes_;  // the files the station's meshes name
  std::set<std::string> beside_;  // those that they name, once one was asked for
};

}  // namespace paperboat::core
