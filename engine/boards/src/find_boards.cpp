// The boards plugged in, by their USB numbers (board_link.hpp): nothing is opened, so no board restarts.
#include "paperboat/boards/board_link.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/serial/IOSerialKeys.h>
#endif

namespace paperboat::core {

namespace fs = std::filesystem;

std::string board_chip(std::uint16_t vendor, std::uint16_t product) {
  struct Known {
    std::uint16_t vendor, product;
    const char* chip;
  };
  // Arduino's own numbers are from the boards.txt of its AVR core 1.8.8; the last lines are the USB serial chips of
  // the Nano and of copies, which don't say what is behind them
  static const Known known[] = {
      {0x2341, 0x0043, "Arduino Uno R3"},      {0x2341, 0x0001, "Arduino Uno"},
      {0x2341, 0x0243, "Arduino Uno R3"},      {0x2341, 0x006A, "Arduino Uno R3"},
      {0x2A03, 0x0043, "Arduino Uno"},         {0x2341, 0x0062, "Arduino Uno Mini"},
      {0x2341, 0x0010, "Arduino Mega 2560"},   {0x2341, 0x0042, "Arduino Mega 2560 R3"},
      {0x2341, 0x0210, "Arduino Mega 2560"},   {0x2341, 0x0242, "Arduino Mega 2560 R3"},
      {0x2A03, 0x0010, "Arduino Mega 2560"},   {0x2A03, 0x0042, "Arduino Mega 2560 R3"},
      {0x1A86, 0x7523, "USB serial (CH340)"},  {0x1A86, 0x5523, "USB serial (CH341)"},
      {0x1A86, 0x55D4, "USB serial (CH9102)"}, {0x0403, 0x6001, "USB serial (FT232R)"},
      {0x10C4, 0xEA60, "USB serial (CP210x)"}, {0x067B, 0x2303, "USB serial (PL2303)"},
  };
  for (const Known& k : known)
    if (k.vendor == vendor && k.product == product) return k.chip;
  return {};
}

namespace {

// Adds what has these numbers at `path`, when it is known.
void found(std::vector<FoundBoard>& out, const std::string& path, unsigned vendor, unsigned product) {
  const std::string chip = board_chip(static_cast<std::uint16_t>(vendor), static_cast<std::uint16_t>(product));
  if (chip.empty() || path.empty()) return;
  char usb[10];
  std::snprintf(usb, sizeof usb, "%04x:%04x", vendor & 0xFFFFu, product & 0xFFFFu);
  out.push_back({path, usb, chip});
}

}  // namespace

std::vector<FoundBoard> find_boards([[maybe_unused]] const fs::path& sys_class_tty,
                                    [[maybe_unused]] const fs::path& dev) {
  std::vector<FoundBoard> out;
#if defined(__APPLE__)
  CFMutableDictionaryRef match = IOServiceMatching(kIOSerialBSDServiceValue);
  io_iterator_t ports = 0;
  if (!match || IOServiceGetMatchingServices(MACH_PORT_NULL, match, &ports) != KERN_SUCCESS) return out;
  while (const io_object_t port = IOIteratorNext(ports)) {
    const auto number = [&](CFStringRef key) {
      int value = 0;
      CFTypeRef n = IORegistryEntrySearchCFProperty(port, kIOServicePlane, key, kCFAllocatorDefault,
                                                    kIORegistryIterateRecursively | kIORegistryIterateParents);
      if (n && CFGetTypeID(n) == CFNumberGetTypeID())
        CFNumberGetValue(static_cast<CFNumberRef>(n), kCFNumberIntType, &value);
      if (n) CFRelease(n);
      return static_cast<unsigned>(value);
    };
    char path[1024] = {};
    if (CFTypeRef s = IORegistryEntryCreateCFProperty(port, CFSTR(kIOCalloutDeviceKey), kCFAllocatorDefault, 0)) {
      CFStringGetCString(static_cast<CFStringRef>(s), path, sizeof path, kCFStringEncodingUTF8);
      CFRelease(s);
    }
    found(out, path, number(CFSTR("idVendor")), number(CFSTR("idProduct")));
    IOObjectRelease(port);
  }
  IOObjectRelease(ports);
#elif !defined(_WIN32)
  std::error_code ec;
  for (fs::directory_iterator it(sys_class_tty, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (!name.starts_with("ttyACM") && !name.starts_with("ttyUSB")) continue;
    // the tty hangs below the USB interface; the numbers are on the device above it
    std::error_code gone;
    fs::path at = fs::canonical(it->path() / "device", gone);
    for (int up = 0; !gone && up < 4; ++up, at = at.parent_path()) {
      std::ifstream vendor(at / "idVendor"), product(at / "idProduct");
      unsigned v = 0, p = 0;
      if (vendor >> std::hex >> v && product >> std::hex >> p) {
        found(out, (dev / name).string(), v, p);
        break;
      }
    }
  }
#endif
  std::ranges::sort(out, {}, &FoundBoard::path);
  return out;
}

}  // namespace paperboat::core
