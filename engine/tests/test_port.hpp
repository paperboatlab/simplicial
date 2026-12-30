// The ports the tests' stations and page servers listen on. Tests run side by side (ctest -j, and another checkout's on
// the same computer), and a port that was only looked for is as free for the next test as for this one until something
// listens on it: two tests were given 23000 and one station never came up. So each test process holds a block of ports
// of its own, by listening on the block's last one until it ends (as web/e2e/harness.ts does), and gives them out from
// there. POSIX, as the tests that use it are.
#pragma once

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdint>
#include <stdexcept>

#include "paperboat/core/station_manager.hpp"

namespace test_ports {

// A socket bound to `port`, or -1. No SO_REUSEADDR: refused too while an earlier test's connection there is in
// TIME_WAIT, as a test that binds the port itself would be.
inline int bound(int port) {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) return -1;
  ::fcntl(fd, F_SETFD, FD_CLOEXEC);  // a station a test starts must not keep the block after the test
  sockaddr_in at{};
  at.sin_family = AF_INET;
  at.sin_port = htons(static_cast<uint16_t>(port));
  at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (::bind(fd, reinterpret_cast<const sockaddr*>(&at), sizeof at) == 0) return fd;
  ::close(fd);
  return -1;
}

// Whether this process now holds `port`, by listening on it until it ends.
inline bool hold(int port) {
  const int fd = bound(port);
  if (fd >= 0 && ::listen(fd, 1) == 0) return true;
  if (fd >= 0) ::close(fd);
  return false;
}

// Whether nothing has `port`: it binds as it is, and nothing listens on it.
inline bool unused(int port) {
  const int fd = bound(port);
  if (fd < 0) return false;
  ::close(fd);
  return paperboat::core::StationManager::port_free(port);
}

}  // namespace test_ports

// The first of `count` ports in a row that nothing has, from this test process's own block. A process gets them in turn,
// so one it was just given isn't given again at once.
inline int test_port(int count = 1) {
  // 31000 to 32679: below the ephemeral range (32768+) and clear of Paperboat's own ports and the web tests' (2xxxx)
  static constexpr int kFirst = 31000, kBlock = 40, kBlocks = 42, kGiven = kBlock - 1;  // the last holds the block
  static const int block = [] {
    for (int i = 0; i < kBlocks; ++i) {
      const int first = kFirst + static_cast<int>((::getpid() + i) % kBlocks) * kBlock;
      if (test_ports::hold(first + kGiven)) return first;
    }
    throw std::runtime_error("every block of test ports is held");
  }();
  static int next = 0;
  for (int from = 0; from < kGiven; ++from) {
    const int at = (next + from) % kGiven;
    if (at + count > kGiven) continue;
    int free = 0;
    while (free < count && test_ports::unused(block + at + free)) ++free;
    if (free < count) continue;
    next = (at + count) % kGiven;
    return block + at;
  }
  throw std::runtime_error("no free port left in this test process's block");
}
