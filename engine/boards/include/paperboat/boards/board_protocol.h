// GPL-3.0-only, as Simplicial. Additional permission under section 7 of the GNU GPL version 3: what Simplicial writes
// for a board, this file included, may be used, changed and passed on under the terms of that board's package.
// The line between the computer and a board. A board's library includes it as "simplicial_protocol.h": every build of a
// program writes it there, and so does a kept sketch. A change comes with a new VERSION.
// A library says in HELLO the number of the line it was written for, kept as a constant of its own: this file is the
// building Simplicial's, so its VERSION is the computer's number and nothing about the library.
//
// A frame is COBS(type, payload, CRC-16) and a zero byte. COBS leaves no zero inside a frame, so a reader that
// missed bytes finds its feet at the next zero. The CRC (CCITT, start 0xFFFF) throws away what noise changed.
// Numbers are little-endian; a float is IEEE 754 single.
#pragma once
#include <stdint.h>

namespace sbp {

const uint8_t VERSION = 1;
// The speed of the line, and the most signals a program sends, are the board's: its file says them (`baud` and
// `signals`), and the copy of this file that Simplicial writes for a board begins with them. A copy made without them
// has the speed that a file which says none means, and as many signals as HELLO can count.
#ifndef SBP_BAUD
#define SBP_BAUD 500000
#endif
#ifndef SBP_SIGNALS
#define SBP_SIGNALS 255
#endif
const uint32_t BAUD = SBP_BAUD;

// board to computer
const uint8_t HELLO = 'H';  // u8 version, u32 program, u32 ran_ms, u32 ran_before_ms, u8 flags, u8 why, u8 values,
// u8 signals
const uint8_t SIGNALS = 'S';  // u32 step, u16 late steps, u16 the longest step in µs since the last one, f32 × signals
const uint8_t STOPPED = 'E';  // u8 why, u32 step
const uint8_t ACK = 'A';  // u8 seq
const uint8_t OUTS = 'O';  // after a step, in place of SIGNALS, from a program with a model behind its pins: u32 step,
// u16 late steps, u16 the longest step in µs since the last one, u16 steps that waited for their values,
// f32 × what the program writes on pins, f32 × signals
// computer to board
const uint8_t ASK = '?';  // say hello
const uint8_t GO = 'G';  // u8 every: start stepping, and send the signals of every Nth step (0: none)
const uint8_t SET = 'V';  // u8 seq, u8 index, f32 value
const uint8_t STOP = 'X';  // every output off
const uint8_t ALIVE = 'L';  // the computer is there
const uint8_t PINS = 'P';  // to a program with a model behind its pins: u32 step, u8 flags, f32 × what it reads

// A model behind the pins: a program written for it names the pins it reads and writes, and their values travel in
// that order. Until GO the board answers each PINS with OUTS at once, so that the computer can time the line. After
// GO, a step runs when its values are there: on the board's clock at its tick, or with PINS_CLOCKLESS as they come.
// A PINS with the step that ran last is answered with its OUTS again.
const uint8_t PINS_CLOCKLESS = 1;  // in PINS' flags
const uint8_t MAX_PINS = 32;  // values each way

// why the board is not stepping
const uint8_t RUNNING = 0, BY_COMPUTER = 1, LATE = 2, LOST = 3, BY_PROGRAM = 4;

const uint8_t FLAG_ALONE = 1, FLAG_STEPPING = 2, FLAG_PINS = 4;  // FLAG_PINS: a model is behind this program's pins

const uint16_t LOST_MS = 500;  // a run switches everything off when it hasn't heard the computer this long
const uint16_t ALIVE_EVERY_MS = 100;
const uint8_t MAX_SIGNALS = SBP_SIGNALS;

// The CRC a byte at a time, without a table: a few shifts, which a small chip does quickly too.
inline uint16_t crc_add(uint16_t crc, uint8_t b) {
  uint8_t x = static_cast<uint8_t>((crc >> 8) ^ b);
  x = static_cast<uint8_t>(x ^ (x >> 4));
  return static_cast<uint16_t>((crc << 8) ^ (static_cast<uint16_t>(x) << 12) ^ (static_cast<uint16_t>(x) << 5) ^ x);
}

// Writes the frame of `body` (type and payload) into `out`, which holds `frame_size(n)` bytes. Returns its length.
inline uint16_t frame_size(uint16_t n) { return static_cast<uint16_t>(n + 2 + (n + 2) / 254 + 2); }

inline uint16_t frame(const uint8_t* body, uint16_t n, uint8_t* out) {
  uint16_t crc = 0xFFFF;
  for (uint16_t i = 0; i < n; ++i) crc = crc_add(crc, body[i]);
  const uint8_t tail[2] = {static_cast<uint8_t>(crc & 0xFF), static_cast<uint8_t>(crc >> 8)};
  uint16_t code_at = 0, at = 1;
  uint8_t code = 1;
  for (uint16_t i = 0; i < n + 2; ++i) {
    const uint8_t b = i < n ? body[i] : tail[i - n];
    if (b != 0) {
      out[at++] = b;
      ++code;
    }
    if (b == 0 || code == 0xFF) {
      out[code_at] = code;
      code_at = at++;
      code = 1;
    }
  }
  out[code_at] = code;
  out[at++] = 0;
  return at;
}

// Takes the line's bytes one at a time. `feed` returns the length of `body` (type and payload) when a good frame
// ends, and 0 otherwise. A frame longer than N is dropped whole.
template <uint16_t N>
struct Reader {
  uint8_t body[N];
  uint16_t at = 0;
  uint8_t left = 0;  // bytes left in this COBS block
  bool zero = false, skip = false;

  uint16_t feed(uint8_t b) {
    if (b == 0) {
      uint16_t n = 0;
      if (!skip && left == 0 && at >= 3) {
        uint16_t crc = 0xFFFF;
        for (uint16_t i = 0; i + 2 < at; ++i) crc = crc_add(crc, body[i]);
        if (body[at - 2] == (crc & 0xFF) && body[at - 1] == (crc >> 8)) n = static_cast<uint16_t>(at - 2);
      }
      at = 0, left = 0, zero = false, skip = false;
      return n;
    }
    if (skip) return 0;
    if (left == 0) {  // b is a block's code
      if (zero) push(0);
      left = static_cast<uint8_t>(b - 1);
      zero = b != 0xFF;
    } else {
      push(b);
      --left;
    }
    return 0;
  }

  void push(uint8_t b) {
    if (at < N) body[at++] = b;
    else skip = true;
  }
};

#ifdef __GNUC__
// What a library's core and simplicial_pins_line.cpp share. That file stands in a build for the library's pins' files,
// for a model behind the pins, and defines these; in a build with the pins they aren't there. So a core asks
// `if (sbp::pinsByte)` before it calls one.
const uint8_t PINS_NONE = 0, PINS_NEW = 1, PINS_AGAIN = 2;
__attribute__((weak)) uint8_t pinsByte(uint8_t b);  // every byte of the line; NEW or AGAIN as a PINS ends
__attribute__((weak)) bool pinsClockless();  // the last PINS had PINS_CLOCKLESS
__attribute__((weak)) void pinsUsed();  // a step starts, with the values that came last
__attribute__((weak)) const float* pinsWritten(uint8_t* count);  // what OUTS begins with
// The core's: returns after `us` microseconds. The file waits as long as a real analog reading takes, where
// simplicial.h says it: #define SIMPLICIAL_ANALOG_IN_US.
void waitMicroseconds(uint16_t us);
#endif

}  // namespace sbp
