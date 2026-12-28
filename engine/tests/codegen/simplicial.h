// The board's side of a program, for this computer, as codegen_test.cpp builds one: the steps come one after another
// with nothing waited for, and main() (board.cpp) prints what goes out after each.
#pragma once

#include <stdint.h>

const bool STOP_WHEN_LATE = true;
const bool ALONE = true;

struct Timer {
  float dt;
  uint32_t step;  // the due one's number, from 0
  void every(float seconds, bool = false) { dt = seconds; }
  bool due() { return true; }
  // the due step's number times DT as the nearest float, never a clock's reading
  float seconds() const {
    const long microseconds = static_cast<long>(dt * 1e6f + 0.5f);
    return static_cast<float>(static_cast<double>(step) * static_cast<double>(microseconds) / 1e6);
  }
};

struct Computer {
  float* const* values;
  const float* signals;
  int value_count, signal_count;
  void begin(uint32_t, float* const* v, int nv, const float* s, int ns, bool = false) {
    values = v;
    value_count = nv;
    signals = s;
    signal_count = ns;
  }
};

// What a block for hardware calls, here doing nothing.
inline void outputPin(uint8_t) {}
inline void digitalOut(uint8_t, bool) {}
inline float analogIn(uint8_t) { return 0.25f; }
inline void pwmOut(uint8_t, float) {}

extern Timer timer;
extern Computer computer;
void setup();
void loop();
