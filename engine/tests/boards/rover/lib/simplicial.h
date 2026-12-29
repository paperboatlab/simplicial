// May be copied, changed and passed on under any terms, as a start for your own board.
// The board's library of the Rover Mk2: what a written program calls (docs/technical/boards.md).
#pragma once
#include <math.h>
#include <stdint.h>

// the pins, by the names the target's file lists
const uint8_t D1 = 0, D2 = 1, D3 = 2, D4 = 3, D5 = 4, D6 = 5, D7 = 6, D8 = 7, D9 = 8, D10 = 9, D11 = 10, D12 = 11;
const uint8_t IN1 = 16, IN2 = 17, IN3 = 18;

// ---- time -------------------------------------------------------------------------------------------------------

const bool STOP_WHEN_LATE = true;

struct Timer {
  void every(float dt, bool stop_when_late = false);  // a step every dt seconds
  bool due();                                         // true when a step is due
  float seconds() const;                              // of the step that is due: its number times dt
};
extern Timer timer;

// ---- the computer -----------------------------------------------------------------------------------------------

const bool ALONE = true;

struct Computer {
  void begin(uint32_t program, float* const* values, uint8_t value_count, const float* signals, uint8_t signal_count,
             bool alone = false);
};
extern Computer computer;

// ---- pins -------------------------------------------------------------------------------------------------------

void inputPin(uint8_t pin, bool pullup);
void outputPin(uint8_t pin);
void pwmPin(uint8_t pin);

float analogIn(uint8_t pin);  // 0 to 1
bool digitalIn(uint8_t pin);
void digitalOut(uint8_t pin, bool on);
void pwmOut(uint8_t pin, float duty);  // 0 is off, 1 is full

class Encoder {
 public:
  Encoder(uint8_t a, uint8_t b, uint16_t pulses_per_turn);
  void begin();
  float angle() const;    // rad, from where it started
  float speed(float dt);  // rad/s since the call before; called once a step

 private:
  static void edge(void* self);
  uint8_t a_, b_;
  float per_count_;
  volatile int32_t count_;
  int32_t last_;
};

class Servo {
 public:
  explicit Servo(uint8_t pin);
  void begin();
  void write(float deg);  // 0 to 180

 private:
  uint8_t pin_;
};

class Distance {
 public:
  Distance(uint8_t trigger, uint8_t echo);
  void begin();
  float metres();  // the last echo; 0 before the first one

 private:
  uint8_t trigger_, echo_;
};
