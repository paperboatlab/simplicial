// A serial port of Linux or macOS as a board's line (board_link.hpp).
#include "paperboat/boards/board_link.hpp"

#ifndef _WIN32

#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <mutex>

#ifdef __APPLE__
#include <IOKit/serial/ioss.h>
#else
#include "serial_speed_linux.hpp"
#endif

namespace paperboat::core {

namespace {

class Serial : public BoardPort {
 public:
  explicit Serial(int fd) : fd_(fd) {}
  Serial(const Serial&) = delete;
  Serial& operator=(const Serial&) = delete;
  ~Serial() override { ::close(fd_); }

  int read(std::uint8_t* to, int n, std::chrono::milliseconds wait) override {
    pollfd p{fd_, POLLIN, 0};
    const int ready = ::poll(&p, 1, static_cast<int>(wait.count()));
    if (ready < 0) return errno == EINTR ? 0 : -1;
    if (ready == 0) return 0;
    const auto got = ::read(fd_, to, static_cast<std::size_t>(n));
    if (got > 0) return static_cast<int>(got);
    // readable with nothing to read is a port that was pulled out
    return got < 0 && (errno == EAGAIN || errno == EINTR) && !(p.revents & (POLLHUP | POLLERR)) ? 0 : -1;
  }

  bool write(const std::uint8_t* data, int n) override {
    while (n > 0) {
      const auto put = ::write(fd_, data, static_cast<std::size_t>(n));
      if (put > 0) {
        data += put;
        n -= static_cast<int>(put);
        continue;
      }
      if (put < 0 && errno != EAGAIN && errno != EINTR) return false;
      pollfd p{fd_, POLLOUT, 0};
      if (::poll(&p, 1, 1000) <= 0 || (p.revents & (POLLHUP | POLLERR))) return false;
    }
    return true;
  }

 private:
  int fd_;
};

// This computer's end of a terminal, and a hold on the other, which stays raw and so reads nothing as gone before the
// program has opened it. Both close with it, and the program's end hangs up.
class Terminal final : public Serial {
 public:
  Terminal(int fd, int other) : Serial(fd), other_(other) {}
  Terminal(const Terminal&) = delete;
  Terminal& operator=(const Terminal&) = delete;
  ~Terminal() override { ::close(other_); }

 private:
  int other_;
};

OpenedPort failed(PortError error, int system) { return {nullptr, error, std::strerror(system)}; }

}  // namespace

OpenedPort open_serial(const std::string& path, std::uint32_t baud) {
  const int fd = ::open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
  if (fd < 0) {
    const int e = errno;
    return failed(e == ENOENT || e == ENXIO || e == ENODEV ? PortError::missing
                  : e == EACCES || e == EPERM              ? PortError::no_right
                  : e == EBUSY                             ? PortError::busy
                                                           : PortError::other,
                  e);
  }
  const auto give_up = [fd] {
    const int e = errno;
    ::close(fd);
    return failed(PortError::other, e);
  };
  if (::ioctl(fd, TIOCEXCL) != 0) return give_up();  // nobody else may open it while we have it
  termios t{};
  if (::tcgetattr(fd, &t) != 0) return give_up();
  ::cfmakeraw(&t);
  t.c_cflag |= CLOCAL | CREAD;
  t.c_cflag &= static_cast<tcflag_t>(~(CSTOPB | CRTSCTS));
  t.c_cc[VMIN] = 0;
  t.c_cc[VTIME] = 0;
#ifdef __APPLE__
  ::cfsetispeed(&t, B115200);  // IOSSIOSPEED sets any speed below, such as 500000, which termios lacks here
  ::cfsetospeed(&t, B115200);
#endif
  if (::tcsetattr(fd, TCSANOW, &t) != 0) return give_up();
#ifdef __APPLE__
  speed_t speed = baud;
  if (::ioctl(fd, IOSSIOSPEED, &speed) != 0) return give_up();
#else
  if (!set_serial_speed(fd, baud)) return give_up();
#endif
  ::tcflush(fd, TCIOFLUSH);  // what the board sent before this opening restarted it
  return {std::make_unique<Serial>(fd), PortError::none, {}};
}

OpenedLine open_line() {
  int fd = -1, other = -1;
  const auto give_up = [&] {
    const std::string why = std::strerror(errno);
    if (fd >= 0) ::close(fd);
    if (other >= 0) ::close(other);
    return OpenedLine{nullptr, {}, why};
  };
  // no program that this one starts may hold these: the other end would never hang up
  fd = ::posix_openpt(O_RDWR | O_NOCTTY);
  if (fd < 0 || ::fcntl(fd, F_SETFD, FD_CLOEXEC) != 0 || ::fcntl(fd, F_SETFL, O_NONBLOCK) != 0 || ::grantpt(fd) != 0 ||
      ::unlockpt(fd) != 0)
    return give_up();
  std::string path;
  {
    static std::mutex one;  // ptsname says it in one buffer of the process's
    const std::lock_guard lock(one);
    if (const char* name = ::ptsname(fd)) path = name;
  }
  if (path.empty()) return give_up();
  other = ::open(path.c_str(), O_RDWR | O_NOCTTY | O_CLOEXEC);
  termios t{};
  if (other < 0 || ::tcgetattr(other, &t) != 0) return give_up();
  ::cfmakeraw(&t);
  if (::tcsetattr(other, TCSANOW, &t) != 0) return give_up();
  return {std::make_unique<Terminal>(fd, other), path, {}};
}

}  // namespace paperboat::core

#else

namespace paperboat::core {

OpenedPort open_serial(const std::string&, std::uint32_t) {
  return {nullptr, PortError::missing, "Simplicial reaches no board on Windows yet"};
}

OpenedLine open_line() { return {nullptr, {}, "Simplicial reaches no board on Windows yet"}; }

}  // namespace paperboat::core

#endif
