// May be copied, changed and passed on under any terms, as a start for your own board.
// What touches the pins: the pins themselves, Encoder, Servo and Distance.
#include "rover_chip.h"
#include "simplicial.h"
#include "simplicial_board.h"

void outputs_off() {
  for (uint8_t line = D1; line <= D12; ++line) chip_mode(line, CHIP_IN);
}

void inputPin(uint8_t pin, bool pullup) { chip_mode(pin, pullup ? CHIP_IN_PULLUP : CHIP_IN); }
void outputPin(uint8_t pin) {
  chip_write(pin, false);
  chip_mode(pin, CHIP_OUT);
}
void pwmPin(uint8_t pin) {
  chip_compare(pin, 0);
  chip_mode(pin, CHIP_PWM);
}

float analogIn(uint8_t pin) { return static_cast<float>(chip_convert(pin - IN1)) / 4095.0f; }
bool digitalIn(uint8_t pin) { return chip_read(pin); }
void digitalOut(uint8_t pin, bool on) { chip_write(pin, on); }
void pwmOut(uint8_t pin, float duty) {
  const float share = duty > 0.0f ? (duty < 1.0f ? duty : 1.0f) : 0.0f;
  chip_compare(pin, static_cast<uint16_t>(share * 65535.0f + 0.5f));
}

Encoder::Encoder(uint8_t a, uint8_t b, uint16_t pulses_per_turn)
    : a_(a), b_(b), per_count_(6.2831853f / (2.0f * static_cast<float>(pulses_per_turn))), count_(0), last_(0) {}
void Encoder::begin() {
  chip_mode(a_, CHIP_IN_PULLUP);
  chip_mode(b_, CHIP_IN_PULLUP);
  chip_on_change(a_, edge, this);
}
void Encoder::edge(void* self) {
  Encoder& e = *static_cast<Encoder*>(self);
  e.count_ = e.count_ + (chip_read(e.a_) != chip_read(e.b_) ? 1 : -1);
}
float Encoder::angle() const { return static_cast<float>(count_) * per_count_; }
float Encoder::speed(float dt) {
  const int32_t now = count_, moved = now - last_;
  last_ = now;
  return static_cast<float>(moved) * per_count_ / dt;
}

Servo::Servo(uint8_t pin) : pin_(pin) {}
void Servo::begin() { chip_mode(pin_, CHIP_OUT); }
void Servo::write(float deg) {
  const float angle = deg > 0.0f ? (deg < 180.0f ? deg : 180.0f) : 0.0f;
  chip_pulse(pin_, static_cast<uint16_t>(544.0f + angle * (2400.0f - 544.0f) / 180.0f + 0.5f));
}

Distance::Distance(uint8_t trigger, uint8_t echo) : trigger_(trigger), echo_(echo) {}
void Distance::begin() {
  outputPin(trigger_);
  chip_mode(echo_, CHIP_IN);
}
float Distance::metres() { return static_cast<float>(chip_echo(trigger_, echo_)) * 343.0e-6f / 2.0f; }
