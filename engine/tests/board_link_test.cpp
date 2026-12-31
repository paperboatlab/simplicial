// The computer's side of a board without a board: frames and noise, what is sent again, finding boards in a made-up
// /sys, and a serial port that is a pseudo-terminal.

#include <algorithm>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#ifdef __linux__
#include <asm/termbits.h>  // termios2
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>  // posix_openpt
#include <sys/ioctl.h>
#include <unistd.h>
#endif

#include <catch2/catch_test_macros.hpp>

#include "paperboat/boards/board_link.hpp"
#include "paperboat/toolkit/platform.hpp"

namespace core = paperboat::core;
namespace fs = std::filesystem;
using std::chrono::milliseconds;

namespace {

using Bytes = std::vector<std::uint8_t>;

Bytes framed(const Bytes& body) {
  Bytes out(sbp::frame_size(static_cast<std::uint16_t>(body.size())));
  out.resize(sbp::frame(body.data(), static_cast<std::uint16_t>(body.size()), out.data()));
  return out;
}

// A port that only remembers what was sent, with a clock the test turns.
struct Silent final : core::BoardPort {
  std::deque<std::uint8_t> to_read;
  std::vector<Bytes> sent;
  std::chrono::steady_clock::time_point time{};
  bool gone = false;
  int read(std::uint8_t* to, int n, milliseconds wait) override {
    if (gone) return -1;
    int got = 0;
    while (got < n && !to_read.empty()) {
      to[got++] = to_read.front();
      to_read.pop_front();
    }
    if (!got) time += wait;
    return got;
  }
  bool write(const std::uint8_t* data, int n) override {
    sbp::Reader<64> reader;
    for (int i = 0; i < n; ++i)
      if (const auto length = reader.feed(data[i])) sent.emplace_back(reader.body, reader.body + length);
    return true;
  }
  std::chrono::steady_clock::time_point now() override { return time; }
  int count(std::uint8_t type) const {
    return static_cast<int>(std::ranges::count_if(sent, [&](const Bytes& f) { return f[0] == type; }));
  }
  void comes(const Bytes& body) {
    for (const auto b : framed(body)) to_read.push_back(b);
  }
};

}  // namespace

// A library built with an older header works out the check sum its own way: it has to stay the one below.
TEST_CASE("The line's check sum is CRC-16/CCITT from 0xFFFF, for every byte from every state") {
  const std::string digits = "123456789";
  std::uint16_t crc = 0xFFFF;
  for (const char c : digits) crc = sbp::crc_add(crc, static_cast<std::uint8_t>(c));
  CHECK(crc == 0x29B1);  // the published check value
  long differ = 0;
  for (std::uint32_t from = 0; from <= 0xFFFF; ++from)
    for (std::uint32_t byte = 0; byte <= 0xFF; ++byte) {
      std::uint16_t bit_by_bit = static_cast<std::uint16_t>(from ^ (byte << 8));
      for (int i = 0; i < 8; ++i)
        bit_by_bit = static_cast<std::uint16_t>(bit_by_bit & 0x8000 ? (bit_by_bit << 1) ^ 0x1021 : bit_by_bit << 1);
      differ += sbp::crc_add(static_cast<std::uint16_t>(from), static_cast<std::uint8_t>(byte)) != bit_by_bit;
    }
  CHECK(differ == 0);
}

TEST_CASE("A frame of the line is read whole or thrown away") {
  std::mt19937 random(7);
  sbp::Reader<256> reader;
  for (int round = 0; round < 500; ++round) {
    Bytes body(1 + random() % 200);
    for (auto& b : body) b = random() % 4 ? static_cast<std::uint8_t>(random()) : 0;
    const Bytes wire = framed(body);
    CHECK(std::ranges::count(wire, 0) == 1);  // the one that ends it
    std::uint16_t got = 0;
    for (const auto b : wire)
      if (const auto n = reader.feed(b)) got = n;
    REQUIRE(got == body.size());
    CHECK(std::memcmp(reader.body, body.data(), got) == 0);
  }
  // noise, a frame cut in half, a changed byte: each is thrown away, and the next good frame is read
  const Bytes good = framed({sbp::ACK, 7});
  int read = 0;
  const auto feed = [&](const Bytes& bytes) {
    for (const auto b : bytes)
      if (reader.feed(b)) ++read;
  };
  feed({0x55, 0xAA, 0x01, 0x00});
  feed(Bytes(good.begin(), good.begin() + 3));
  feed({0x00});
  Bytes bad = good;
  bad[2] ^= 0x10;
  feed(bad);
  CHECK(read == 0);
  feed(good);
  CHECK(read == 1);
  feed(Bytes(600, 0x42));  // longer than any frame: dropped whole
  feed({0x00});
  feed(good);
  CHECK(read == 2);
}

TEST_CASE("What a board doesn't answer is sent again, and a run is kept alive") {
  Silent port;
  core::BoardLink link(port);
  link.go(1);
  link.set(0, 1.5f);
  link.set(0, 2.5f);  // the newer value takes the older one's place
  for (int i = 0; i < 100; ++i) link.poll(milliseconds(10));
  CHECK(port.count(sbp::ALIVE) >= 8);
  CHECK(port.count(sbp::ALIVE) <= 11);
  CHECK(port.count(sbp::GO) >= 4);  // nothing came back: go again
  CHECK(port.count(sbp::SET) >= 8);
  CHECK(!link.settled());
  float last = 0;
  std::uint8_t seq = 0;
  for (const Bytes& f : port.sent)
    if (f[0] == sbp::SET) {
      seq = f[1];
      std::memcpy(&last, f.data() + 3, 4);
    }
  CHECK(last == 2.5f);
  port.comes({sbp::ACK, seq});
  link.poll(milliseconds(10));
  CHECK(link.settled());

  link.stop();
  const int before = port.count(sbp::STOP);
  for (int i = 0; i < 30; ++i) link.poll(milliseconds(10));
  CHECK(port.count(sbp::STOP) > before);  // until the board says it stopped
  port.comes({sbp::STOPPED, sbp::BY_COMPUTER, 3, 0, 0, 0});
  link.poll(milliseconds(10));
  const int after = port.count(sbp::STOP);
  for (int i = 0; i < 30; ++i) link.poll(milliseconds(10));
  CHECK(port.count(sbp::STOP) == after);
  port.gone = true;
  CHECK(!link.poll(milliseconds(10)));
}

TEST_CASE("A board that starts again in a run is not told to go a second time") {
  Silent port;
  core::BoardLink link(port);
  int restarted = 0;
  link.on_restarted = [&] { ++restarted; };
  const Bytes waiting = {sbp::HELLO, sbp::VERSION, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  link.go(1);
  port.comes(waiting);  // sent before our go arrived: go again
  REQUIRE(link.poll(milliseconds(1)));
  CHECK(port.count(sbp::GO) == 2);
  CHECK(restarted == 0);
  port.comes({sbp::SIGNALS, 0, 0, 0, 0, 0, 0, 0, 0});  // the first step
  REQUIRE(link.poll(milliseconds(1)));
  port.comes(waiting);
  port.comes(waiting);
  for (int i = 0; i < 20; ++i) REQUIRE(link.poll(milliseconds(100)));
  CHECK(restarted == 1);
  CHECK(port.count(sbp::GO) == 2);
}

TEST_CASE("What a board says is read") {
  Silent port;
  core::BoardLink link(port);
  std::vector<core::BoardHello> hellos;
  std::vector<core::BoardSignals> signals;
  std::vector<core::BoardStopped> stopped;
  link.on_hello = [&](const core::BoardHello& h) { hellos.push_back(h); };
  link.on_signals = [&](const core::BoardSignals& s) { signals.push_back(s); };
  link.on_stopped = [&](const core::BoardStopped& s) { stopped.push_back(s); };
  // version, program, ran, ran before, flags, why, values, signals
  port.comes(
      {sbp::HELLO, sbp::VERSION, 0x18, 0xB7, 0x51, 0x87, 1, 0, 0, 0, 2, 0, 0, 0, sbp::FLAG_ALONE, sbp::RUNNING, 3, 8});
  port.comes({sbp::SIGNALS, 5, 0, 0, 0, 2, 0, 0x2C, 0x01, 0, 0, 0xC0, 0x3F, 0, 0, 0, 0xC0});  // 1.5 and -2
  port.comes({sbp::STOPPED, sbp::LATE, 7, 1, 0, 0});
  port.comes({sbp::HELLO, 9});  // a board that speaks another version
  REQUIRE(link.poll(milliseconds(10)));
  REQUIRE(hellos.size() == 2);
  CHECK(hellos[0].program == 0x8751b718u);
  CHECK((hellos[0].ran_ms == 1 && hellos[0].ran_before_ms == 2));
  CHECK((hellos[0].alone && !hellos[0].stepping));
  CHECK((hellos[0].values == 3 && hellos[0].signals == 8));
  CHECK(hellos[1].version == 9);
  REQUIRE(signals.size() == 1);
  CHECK((signals[0].step == 5 && signals[0].late == 2 && signals[0].step_us == 300));
  CHECK(signals[0].values == std::vector<float>{1.5f, -2.0f});
  REQUIRE(stopped.size() == 1);
  CHECK((stopped[0].why == sbp::LATE && stopped[0].step == 263));
}

TEST_CASE("The longest frame a board may send is read: 255 signals") {
  Silent port;
  core::BoardLink link(port);
  std::vector<core::BoardSignals> signals;
  link.on_signals = [&](const core::BoardSignals& s) { signals.push_back(s); };
  Bytes body = {sbp::SIGNALS, 1, 0, 0, 0, 0, 0, 0, 0};
  body.resize(body.size() + 4 * 255);
  body[body.size() - 2] = 0x80, body[body.size() - 1] = 0x3F;  // the last one is 1
  port.comes(body);
  // one poll reads one buffer of the port
  for (int i = 0; i < 20 && signals.empty(); ++i) REQUIRE(link.poll(milliseconds(10)));
  REQUIRE(signals.size() == 1);
  CHECK((signals[0].values.size() == 255 && signals[0].values.back() == 1.0f));
}

TEST_CASE("Boards are found by their USB numbers, and nothing is opened") {
  const fs::path tmp = paperboat::platform::new_temp_dir("pb-board-sys-");
  const fs::path sys = tmp / "class", devices = tmp / "devices";
  const auto plug = [&](const std::string& tty, const std::string& usb, const char* vendor, const char* product) {
    const fs::path device = devices / usb, interface = device / (usb + ":1.0");
    fs::create_directories(interface);
    std::ofstream(device / "idVendor") << vendor << "\n";
    std::ofstream(device / "idProduct") << product << "\n";
    fs::create_directories(sys / tty);
    fs::create_directory_symlink(interface, sys / tty / "device");
  };
  plug("ttyACM0", "1-1", "1209", "0001");
  plug("ttyUSB0", "1-2", "1a86", "7523");
  plug("ttyACM1", "1-3", "046d", "c52b");  // something else
  fs::create_directories(sys / "ttyS0");

#ifdef __linux__
  const std::vector<core::FoundBoard> found = core::find_boards(sys, "/dev");
  REQUIRE(found.size() == 3);  // a board's port has no name of its own: a target gives it one
  CHECK((found[0].path == "/dev/ttyACM0" && found[0].usb == "1209:0001" && found[0].chip.empty()));
  CHECK((found[1].path == "/dev/ttyACM1" && found[1].usb == "046d:c52b" && found[1].chip.empty()));
  CHECK((found[2].path == "/dev/ttyUSB0" && found[2].usb == "1a86:7523" && found[2].chip == "USB serial (CH340)"));
  CHECK(core::find_boards(tmp / "nothing").empty());
#endif
  CHECK(core::serial_chip(0x1a86, 0x7523) == "USB serial (CH340)");
  CHECK(core::serial_chip(0x1209, 0x0001).empty());  // a board's own numbers are its package's to name
  CHECK(core::open_serial((tmp / "no-port").string()).error == core::PortError::missing);
  fs::remove_all(tmp);
}

#ifdef __linux__
TEST_CASE("A serial port carries the line both ways, for one user at a time") {
  const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
  REQUIRE(master >= 0);
  REQUIRE(::grantpt(master) == 0);
  REQUIRE(::unlockpt(master) == 0);
  const std::string path = ::ptsname(master);

  core::OpenedPort opened = core::open_serial(path);
  REQUIRE(opened.error == core::PortError::none);
  core::BoardLink link(*opened.port);
  int hellos = 0;
  link.on_hello = [&](const core::BoardHello&) { ++hellos; };
  CHECK(core::open_serial(path).error == core::PortError::busy);

  link.ask();
  pollfd p{master, POLLIN, 0};
  REQUIRE(::poll(&p, 1, 1000) == 1);
  std::uint8_t in[64];
  const auto got = ::read(master, in, sizeof in);
  REQUIRE(got > 0);
  CHECK(Bytes(in, in + got) == framed({sbp::ASK}));

  const Bytes hello = framed({sbp::HELLO, sbp::VERSION, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
  REQUIRE(::write(master, hello.data(), hello.size()) == static_cast<ssize_t>(hello.size()));
  for (int i = 0; i < 100 && !hellos; ++i) REQUIRE(link.poll(milliseconds(10)));
  CHECK(hellos == 1);

  ::close(master);  // the cable out
  bool there = true;
  for (int i = 0; i < 100 && there; ++i) there = link.poll(milliseconds(10));
  CHECK(!there);
}

TEST_CASE("A serial port runs at the speed asked for, any number") {
  // 250000 has no B... constant: only the number says it
  for (const std::uint32_t baud : {9600u, 115200u, 250000u, 500000u, 2000000u}) {
    CAPTURE(baud);
    const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    REQUIRE(master >= 0);
    REQUIRE(::grantpt(master) == 0);
    REQUIRE(::unlockpt(master) == 0);
    const core::OpenedPort opened = core::open_serial(::ptsname(master), baud);
    REQUIRE(opened.error == core::PortError::none);
    termios2 line{};  // the port's: a terminal's master is asked for the other end's
    REQUIRE(::ioctl(master, TCGETS2, &line) == 0);
    CHECK((line.c_ispeed == baud && line.c_ospeed == baud));
    ::close(master);
  }
}

TEST_CASE("A line of this computer's own carries every byte as it is, and hangs up with this end of it") {
  core::OpenedLine line = core::open_line();
  REQUIRE(line.port);
  // nothing has opened the other end: the line waits, and isn't gone
  std::uint8_t in[64];
  CHECK(line.port->read(in, sizeof in, milliseconds(10)) == 0);

  const int other = ::open(line.path.c_str(), O_RDWR | O_NOCTTY);
  REQUIRE(other >= 0);
  // no byte is a key of a terminal's, and none is echoed
  const Bytes bytes = {0x00, '\r', '\n', 0x03, 0x04, 0x11, 0x13, 0x7F, 0xFF, 'a'};
  const auto all = [](const auto& read) {
    Bytes got;
    std::uint8_t some[64];
    for (int i = 0; i < 100 && got.size() < 10; ++i)
      if (const auto n = read(some, sizeof some); n > 0) got.insert(got.end(), some, some + n);
    return got;
  };
  REQUIRE(line.port->write(bytes.data(), static_cast<int>(bytes.size())));
  pollfd p{other, POLLIN, 0};
  REQUIRE(::poll(&p, 1, 1000) == 1);
  CHECK(all([&](std::uint8_t* to, std::size_t n) { return ::read(other, to, n); }) == bytes);
  REQUIRE(::write(other, bytes.data(), bytes.size()) == static_cast<ssize_t>(bytes.size()));
  CHECK(all([&](std::uint8_t* to, int n) { return line.port->read(to, n, milliseconds(10)); }) == bytes);
  CHECK(line.port->read(in, sizeof in, milliseconds(10)) == 0);  // and nothing of this end's came back

  line.port.reset();
  p = {other, POLLIN, 0};
  REQUIRE(::poll(&p, 1, 1000) == 1);
  CHECK((p.revents & POLLHUP));
  ::close(other);
}
#endif
