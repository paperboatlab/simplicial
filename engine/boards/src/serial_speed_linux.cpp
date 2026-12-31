// A serial port's speed through the kernel's own calls, so that the program is the same whatever glibc it is built with.
// glibc 2.42 gave cfsetispeed, cfsetospeed and the B... constants a new meaning, and a program built there with the two
// doesn't start where glibc is older. <asm/termbits.h> and <termios.h> don't go together: hence a file of its own.
#include "serial_speed_linux.hpp"

#include <asm/termbits.h>
#include <sys/ioctl.h>

namespace paperboat::core {

bool set_serial_speed(int fd, std::uint32_t baud) {
  termios2 line{};
  if (::ioctl(fd, TCGETS2, &line) != 0) return false;
  // BOTHER: the speed is the number below. No CIBAUD: what comes in has the speed of what goes out.
  line.c_cflag &= static_cast<tcflag_t>(~(CBAUD | CIBAUD));
  line.c_cflag |= BOTHER;
  line.c_ispeed = line.c_ospeed = baud;
  return ::ioctl(fd, TCSETS2, &line) == 0;
}

}  // namespace paperboat::core
