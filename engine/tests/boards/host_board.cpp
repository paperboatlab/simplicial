// The board's functions for this computer, behind the board's own header, for code_test.cpp: what the pins and sensors
// give comes from a table, a value a step, and what goes out on them is printed after each step.
//   program <table> <steps>
// The table: lines of "<name> <value of step 0> <of step 1> …", names as what is printed: a14 (A0), d7 (pin 7),
// angle2 and speed2 (the encoder whose A is 2), metres12 (the sensor whose trigger is 12). Printed: a line "setup …"
// for each thing asked of the board before the first step, then a line a step: sig<i>=, what is on each pin written so
// far (p9= a PWM pin's share, d8= a digital pin, s10= a servo's degrees), and how often each input was read (read:a14=).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <map>
#include <string>
#include <vector>

#include "simplicial.h"

Timer timer;
Computer computer;

namespace {

std::map<std::string, std::vector<float>> fed;
std::map<std::string, float> on_pins;
std::map<std::string, int> reads;
std::size_t at = 0;  // the step
float step_length = 0;  // s, as timer.every was told
const float* signals = nullptr;
int signal_count = 0;

std::string named(const char* what, int pin) { return what + std::to_string(pin); }

float given(const std::string& name) {
  ++reads[name];
  const auto it = fed.find(name);
  if (it == fed.end() || at >= it->second.size()) {
    fprintf(stderr, "the table has no %s at step %zu\n", name.c_str(), at);
    exit(2);
  }
  return it->second[at];
}

}  // namespace

void Timer::every(float dt, bool) {
  step_length = dt;
  printf("setup every %.9g\n", static_cast<double>(dt));
}
bool Timer::due() { return true; }
// the due step's number times DT as the nearest float, as the board's
float Timer::seconds() const {
  const long microseconds = static_cast<long>(step_length * 1e6f + 0.5f);
  return static_cast<float>(static_cast<double>(at) * static_cast<double>(microseconds) / 1e6);
}
void Computer::begin(uint32_t, float* const*, uint8_t, const float* s, uint8_t n, bool) {
  signals = s;
  signal_count = n;
  printf("setup computer\n");
}

void inputPin(uint8_t pin, bool pullup) { printf("setup input %d %s\n", pin, pullup ? "pullup" : "floating"); }
void outputPin(uint8_t pin) { printf("setup output %d\n", pin); }
void pwmPin(uint8_t pin) { printf("setup pwm %d\n", pin); }
float analogIn(uint8_t pin) { return given(named("a", pin)); }
bool digitalIn(uint8_t pin) { return given(named("d", pin)) != 0.0f; }
void digitalOut(uint8_t pin, bool on) { on_pins[named("d", pin)] = on ? 1.0f : 0.0f; }
void pwmOut(uint8_t pin, float duty) { on_pins[named("p", pin)] = duty; }

Encoder::Encoder(uint8_t a, uint8_t b, uint16_t pulses_per_turn)
    : a_(a), b_(b), a_mask_(0), b_mask_(0), b_in_(nullptr), per_count_(pulses_per_turn), count_(0), last_(0) {}
void Encoder::begin() { printf("setup encoder %d %d %d\n", a_, b_, static_cast<int>(per_count_)); }
float Encoder::angle() const { return given(named("angle", a_)); }
float Encoder::speed(float dt) {
  if (dt != step_length) {
    fprintf(stderr, "speed() was told a step of %g s\n", static_cast<double>(dt));
    exit(2);
  }
  return given(named("speed", a_));
}

Servo::Servo(uint8_t pin) : pin_(pin), index_(0) {}
void Servo::begin() { printf("setup servo %d\n", pin_); }
void Servo::write(float deg) { on_pins[named("s", pin_)] = deg; }

Distance::Distance(uint8_t trigger, uint8_t echo)
    : trigger_(trigger), echo_(echo), high_(false), asked_ms_(0), rose_us_(0), echo_us_(0), next_(nullptr) {}
void Distance::begin() { printf("setup distance %d %d\n", trigger_, echo_); }
float Distance::metres() { return given(named("metres", trigger_)); }

void setup();
void loop();

int main(int argc, char** argv) {
  if (argc != 3) return 2;
  FILE* table = fopen(argv[1], "r");
  if (!table) return 2;
  for (char name[32]; fscanf(table, "%31s", name) == 1;) {
    std::vector<float>& values = fed[name];
    for (float v; fscanf(table, "%f", &v) == 1;) values.push_back(v);
  }
  fclose(table);
  setup();
  const long steps = atol(argv[2]);
  for (long k = 0; k <= steps; ++k) {
    at = static_cast<std::size_t>(k);
    reads.clear();
    loop();
    for (int i = 0; i < signal_count; ++i) printf("sig%d=%.9g ", i, static_cast<double>(signals[i]));
    for (const auto& [name, value] : on_pins) printf("%s=%.9g ", name.c_str(), static_cast<double>(value));
    for (const auto& [name, count] : reads) printf("read:%s=%d ", name.c_str(), count);
    printf("\n");
  }
  return 0;
}
