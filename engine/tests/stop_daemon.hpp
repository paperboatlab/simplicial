// The paperboatd a test started on a runtime dir goes with the test, not after its ten idle minutes.
#pragma once

#include <filesystem>
#ifndef _WIN32
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>
#include <cstring>
#include <string>
#endif

// A connection to the paperboatd on `socket`, or -1. Kept, it reaches that one also once its folder is gone.
inline int dial_daemon(const std::filesystem::path& socket) {
#ifndef _WIN32
  sockaddr_un to{};
  to.sun_family = AF_UNIX;
  const std::string path = socket.string();
  if (path.size() >= sizeof to.sun_path) return -1;
  std::memcpy(to.sun_path, path.c_str(), path.size() + 1);
  const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0) return -1;
  if (::connect(fd, reinterpret_cast<const sockaddr*>(&to), sizeof to) == 0) return fd;
  ::close(fd);
#else
  (void)socket;
#endif
  return -1;
}

// Tells the paperboatd on `fd` to stop, and returns once it has closed the connection, 20 s at most. It answers before it
// is gone, and its last pass over its runtime dir could end what the next test starts there.
inline void shut_down_daemon(int fd) {
#ifndef _WIN32
  if (fd < 0) return;
  constexpr char kShutdown[] = "{\"id\":1,\"op\":\"shutdown\"}\n";
  if (::send(fd, kShutdown, sizeof kShutdown - 1, 0) > 0) {
    const timeval wait{20, 0};
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    char answer[64];
    while (::recv(fd, answer, sizeof answer, 0) > 0) {
    }
  }
  ::close(fd);
#else
  (void)fd;
#endif
}

inline void stop_daemon(const std::filesystem::path& socket) { shut_down_daemon(dial_daemon(socket)); }
