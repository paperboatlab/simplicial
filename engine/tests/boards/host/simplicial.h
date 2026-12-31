// What a written program calls, as a board's library declares it (docs/technical/boards.md), for this computer:
// pins_code_test.cpp builds a board's programs against it and host_board.cpp plays the board. The names of the board's
// pins come from its target, in pin_names.h.
#pragma once
#include <math.h>
#include <stdint.h>

#include "pin_names.h"

const bool STOP_WHEN_LATE = true;

struct Timer {
  void every(float dt, bool stop_when_late = false);
  bool due();
  float seconds() const;
};
extern Timer timer;

const bool ALONE = true;

struct Computer {
  void begin(uint32_t program, float* const* values, uint8_t value_count, const float* signals, uint8_t signal_count,
             bool alone = false);
};
extern Computer computer;

void inputPin(uint8_t pin, bool pullup);
void outputPin(uint8_t pin);
void pwmPin(uint8_t pin);

float analogIn(uint8_t pin);
bool digitalIn(uint8_t pin);
void digitalOut(uint8_t pin, bool on);
void pwmOut(uint8_t pin, float duty);

class Encoder {
 public:
  Encoder(uint8_t a, uint8_t b, uint16_t pulses_per_turn);
  void begin();
  float angle() const;
  float speed(float dt);
  uint8_t a, b;
  uint16_t pulses;
};

class Servo {
 public:
  explicit Servo(uint8_t pin);
  void begin();
  void write(float deg);
  uint8_t pin;
};

class Distance {
 public:
  Distance(uint8_t trigger, uint8_t echo);
  void begin();
  float metres();
  uint8_t trigger, echo;
};
