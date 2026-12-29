// GPL-3.0-only, as Simplicial. Additional permission under section 7 of the GNU GPL version 3: what Simplicial writes
// for a board, this file included, may be used, changed and passed on under the terms of that board's package.
// The pins with a model behind them. It stands in a build for the files that a board's library names under `pins`:
// what a program reads comes from the computer, and what it writes goes there. No pin is set up, so what is wired to
// the board stays still.
#include <string.h>

#include "simplicial.h"
#include "simplicial_protocol.h"

// The program's: {n, the pins it reads…, m, the pins it writes…}, and their values in that order.
extern const uint8_t simplicial_pins[];
extern float simplicial_values[];

namespace {

sbp::Reader<1 + 4 + 1 + 4 * sbp::MAX_PINS + 2> reader;  // PINS and its CRC
uint32_t came, ran;  // the step of the values that came last, and of those a step has taken
bool any_ran, clockless;
uint8_t pulled_up[32];  // a bit a pin

// An encoder, a servo or a distance sensor, by its pins: what its class holds is the library's own business.
struct Object {
  const void* who;
  uint8_t pin, other;
};
Object objects[sbp::MAX_PINS];
uint8_t object_count;

void keep(const void* who, uint8_t pin, uint8_t other) {
  if (object_count < sbp::MAX_PINS) objects[object_count++] = {who, pin, other};
}

const Object& object(const void* who) {
  uint8_t i = 0;
  while (i + 1 < object_count && objects[i].who != who) ++i;
  return objects[i];
}

// Which of the values is `pin`'s, among what the program reads or what it writes: -1 when it names no such pin.
// (An index and not a pointer: avr-gcc 15.3 stops with an internal error on the pointer's test against null.)
int8_t value_of(uint8_t pin, bool written) {
  const uint8_t* list = simplicial_pins;
  uint8_t first = 0;
  if (written) first = list[0], list += 1 + list[0];
  for (uint8_t i = 0; i < list[0]; ++i)
    if (list[1 + i] == pin) return static_cast<int8_t>(first + i);
  return -1;
}

float seen(uint8_t pin) {
  const int8_t at = value_of(pin, false);
  return at < 0 ? 0.0f : simplicial_values[at];
}

void put(uint8_t pin, float x) {
  const int8_t at = value_of(pin, true);
  if (at >= 0) simplicial_values[at] = x;
}

}  // namespace

namespace sbp {

uint8_t pinsByte(uint8_t b) {
  const uint16_t n = reader.feed(b);
  const uint8_t count = simplicial_pins[0];
  // uint16_t is this chip's unsigned int, so the sum is made one too
  if (n != static_cast<uint16_t>(6 + 4 * count) || reader.body[0] != PINS) return PINS_NONE;
  uint32_t step;
  memcpy(&step, reader.body + 1, 4);
  if (any_ran && step == ran) return PINS_AGAIN;
  came = step;
  clockless = reader.body[5] & PINS_CLOCKLESS;
  memcpy(simplicial_values, reader.body + 6, 4 * count);
  return PINS_NEW;
}

bool pinsClockless() { return clockless; }

void pinsUsed() {
  ran = came;
  any_ran = true;
}

const float* pinsWritten(uint8_t* count) {
  const uint8_t reads = simplicial_pins[0];
  *count = simplicial_pins[1 + reads];
  return simplicial_values + reads;
}

}  // namespace sbp

void inputPin(uint8_t pin, bool pullup) {
  if (pullup) pulled_up[pin >> 3] |= static_cast<uint8_t>(1 << (pin & 7));
}
void outputPin(uint8_t) {}
void pwmPin(uint8_t) {}

float analogIn(uint8_t pin) {
#ifdef SIMPLICIAL_ANALOG_IN_US
  sbp::waitMicroseconds(SIMPLICIAL_ANALOG_IN_US);  // so that the step's time on the board is the real one
#endif
  return seen(pin);
}

// The computer sends what the block gives, 1 for on. With the pull-up, on is a switch that holds the pin low.
bool digitalIn(uint8_t pin) {
  const bool pull_up = (pulled_up[pin >> 3] & (1 << (pin & 7))) != 0;
  return (seen(pin) > 0.5f) != pull_up;
}
void digitalOut(uint8_t pin, bool on) { put(pin, on ? 1.0f : 0.0f); }
void pwmOut(uint8_t pin, float duty) { put(pin, duty >= 1.0f ? 1.0f : duty > 0.0f ? duty : 0.0f); }

// The computer works out the angle and the speed: the angle stands at A, the speed at B.
Encoder::Encoder(uint8_t a, uint8_t b, uint16_t) { keep(this, a, b); }
void Encoder::begin() {}
float Encoder::angle() const { return seen(object(this).pin); }
float Encoder::speed(float) { return seen(object(this).other); }

Servo::Servo(uint8_t pin) { keep(this, pin, pin); }
void Servo::begin() {}
void Servo::write(float deg) {
  if (deg == deg) put(object(this).pin, deg < 0.0f ? 0.0f : deg > 180.0f ? 180.0f : deg);
}

Distance::Distance(uint8_t trigger, uint8_t echo) { keep(this, trigger, echo); }
void Distance::begin() {}
float Distance::metres() { return seen(object(this).pin); }
