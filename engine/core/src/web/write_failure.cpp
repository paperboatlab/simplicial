#include "paperboat/core/write_failure.hpp"

#include <cerrno>
#include <stdexcept>

#ifndef _WIN32
#include <unistd.h>
#endif

namespace paperboat::core {

namespace fs = std::filesystem;

bool read_only(const fs::path& file) {
  std::error_code ec;
  const fs::file_status status = fs::status(file, ec);
  if (!fs::is_regular_file(status)) return false;
  constexpr auto kWrite = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;
  if ((status.permissions() & kWrite) == fs::perms::none) return true;
#ifndef _WIN32
  // another's file, an ACL, an immutable one. A read-only disk is EROFS: the write says that itself.
  if (::access(file.c_str(), W_OK) != 0 && (errno == EACCES || errno == EPERM)) return true;
#endif
  return false;
}

void keep_mode(const fs::path& file, const fs::path& made) {
  std::error_code ec;
  const fs::file_status status = fs::status(file, ec);
  if (fs::is_regular_file(status)) fs::permissions(made, status.permissions(), ec);
}

std::error_code why_not_written(const files::Beneath& file, std::uintmax_t bytes) {
  const files::Beneath probe = file.beside(".simplicial.probe");
  std::error_code why;
  try {
    probe.remove();  // one a crash left
    probe.put(std::string(4096, '\0'));
  } catch (const fs::filesystem_error& e) {
    why = e.code();
  }
  try {
    probe.remove();
  } catch (const std::runtime_error&) {  // the first answer is the one to give
  }
  if (why) return why;
  std::error_code ec;
  const fs::space_info space = fs::space(file.at().parent_path(), ec);
  return !ec && space.available < bytes ? std::make_error_code(std::errc::no_space_on_device) : std::error_code();
}

std::error_code make_folders(const fs::path& folder) {
  std::error_code ec;
  fs::create_directories(folder, ec);
  if (ec == std::errc::file_exists) return std::make_error_code(std::errc::not_a_directory);
  return ec;
}

Said cant_write(const std::string& name, std::error_code why) {
  if (why == std::errc::permission_denied || why == std::errc::read_only_file_system)
    return say("simplicial.msg.folder-read-only", {{"name", name}});
  bool full = why == std::errc::no_space_on_device;
#ifdef EDQUOT
  full = full || (why && why.value() == EDQUOT);  // the user's share of it, where a disk has quotas
#endif
  if (full) return say("simplicial.msg.disk-full", {{"name", name}});
  return say("simplicial.msg.cant-write", {{"name", name}, {"why", why ? why.message() : "the write failed"}});
}

}  // namespace paperboat::core
