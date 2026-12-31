// The computer's side of a board: the line's protocol (board_protocol.h) over a port, the serial ports of Linux and
// macOS, and the boards and USB serial chips plugged in. Windows has none yet.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "paperboat/boards/board_protocol.h"

namespace paperboat::core {

// The serial line's edge: a serial port, or in a test what stands in for a board.
class BoardPort {
 public:
  virtual ~BoardPort() = default;
  // Up to n bytes, waiting at most `wait` for the first. 0: none came. -1: the port is gone (unplugged).
  virtual int read(std::uint8_t* to, int n, std::chrono::milliseconds wait) = 0;
  virtual bool write(const std::uint8_t* data, int n) = 0;
  virtual std::chrono::steady_clock::time_point now() { return std::chrono::steady_clock::now(); }
};

enum class PortError { none, missing, no_right, busy, other };

struct OpenedPort {
  std::unique_ptr<BoardPort> port;  // null when it didn't open
  PortError error = PortError::none;
  std::string why;  // the system's words
};

// Opens a serial port for one user alone. Opening restarts many boards: the program starts again, after about a second
// in the bootloader.
OpenedPort open_serial(const std::string& path, std::uint32_t baud = sbp::BAUD);

// A line of this computer's own, for a program that stands in for a board: `port` is this end of a terminal, and the
// program opens the other, at `path`, which hangs up when `port` goes.
struct OpenedLine {
  std::unique_ptr<BoardPort> port;  // null: none could be made
  std::string path, why;            // why: the system's words
};
OpenedLine open_line();

// What a board says of itself.
struct BoardHello {
  std::uint8_t version = 0;  // of the protocol; with another than sbp::VERSION the rest is not read
  std::uint32_t program = 0, ran_ms = 0, ran_before_ms = 0;
  bool alone = false, stepping = false;
  bool pins = false;  // a model is behind the program's pins: their values travel over the line
  std::uint8_t why = sbp::RUNNING;
  std::uint8_t values = 0, signals = 0;
};

struct BoardSignals {
  std::uint32_t step = 0;
  std::uint16_t late = 0;
  std::uint16_t step_us = 0;  // the longest step since the signals before: how full a step is, of dt
  std::vector<float> values;
};

// After a step of a program with a model behind its pins.
struct BoardOuts {
  std::uint32_t step = 0;
  std::uint16_t late = 0;
  std::uint16_t step_us = 0;  // as BoardSignals'
  std::uint16_t waited = 0;   // steps that waited for the values of their pins
  std::vector<float> values;  // what the program writes on pins, then its signals
};

struct BoardStopped {
  std::uint8_t why = sbp::RUNNING;
  std::uint32_t step = 0;
};

// One connection to a board. The board speaks first: wait for its hello, or ask() once it had time to start.
class BoardLink {
 public:
  explicit BoardLink(BoardPort& port) : port_(port) {}

  std::function<void(const BoardHello&)> on_hello;
  std::function<void(const BoardSignals&)> on_signals;
  std::function<void(const BoardOuts&)> on_outs;
  std::function<void(const BoardStopped&)> on_stopped;
  std::function<void()> on_restarted;  // the board started again after it had stepped: this run is over

  // Reads what came and calls the functions above, keeps the board's run alive, and sends again what wasn't
  // answered. Call it at least every 100 ms. False when the port is gone.
  bool poll(std::chrono::milliseconds wait);

  void ask();                                 // for a hello
  void go(std::uint8_t every);                // start, and send the signals of every Nth step
  void set(std::uint8_t index, float value);  // a value of the running program
  void stop();                                // every output off
  // What a model gives the pins that the program reads, at step `step`. `clockless`: the steps run as their values
  // come, and not on the board's clock. Ask again for an answer that didn't come.
  void pins(std::uint32_t step, bool clockless, std::span<const float> values);
  bool settled() const { return unsure_.empty(); }  // every value set has been acknowledged
  bool unconfirmed(std::uint8_t index) const {      // the last value set for it hasn't been yet
    for (const Unsure& u : unsure_)
      if (u.index == index) return true;
    return false;
  }

 private:
  struct Unsure {
    std::uint8_t index, seq;
    float value;
    std::chrono::steady_clock::time_point sent;
  };
  void send(const std::uint8_t* body, std::uint16_t n);
  void send_set(Unsure& u);
  void take(const std::uint8_t* body, std::uint16_t n);
  void keep_up();

  BoardPort& port_;
  // the longest frame a board sends: what it wrote on its pins, 255 signals and the CRC
  sbp::Reader<11 + 4 * (sbp::MAX_PINS + 255) + 2> reader_;
  std::vector<Unsure> unsure_;
  std::uint8_t seq_ = 0, every_ = 0;
  bool going_ = false, heard_going_ = false, stopping_ = false, broken_ = false;
  std::chrono::steady_clock::time_point alive_{}, go_sent_{}, stop_sent_{};
};

// A USB serial port and its USB numbers, found without opening it: a board, or a serial chip that could have one
// behind it, or something else.
struct FoundBoard {
  std::string path;  // /dev/ttyACM0, /dev/cu.usbmodem…
  std::string usb;   // "1a86:7523", as a target lists its boards'
  std::string chip;  // what to call it; empty: no known serial chip, so only a target can name it
};

// The name of a USB serial chip with these numbers; empty: none known.
std::string serial_chip(std::uint16_t vendor, std::uint16_t product);

// Those plugged in now, by their paths. `sys_class_tty` and `dev` are for tests (Linux only).
std::vector<FoundBoard> find_boards(const std::filesystem::path& sys_class_tty = "/sys/class/tty",
                                    const std::filesystem::path& dev = "/dev");

}  // namespace paperboat::core
