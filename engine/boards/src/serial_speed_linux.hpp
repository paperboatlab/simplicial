// A serial port's speed on Linux.
#pragma once

#include <cstdint>

namespace paperboat::core {

// Sets the speed of an open terminal, both ways, in bits a second: any number. False: errno says why.
bool set_serial_speed(int fd, std::uint32_t baud);

}  // namespace paperboat::core
