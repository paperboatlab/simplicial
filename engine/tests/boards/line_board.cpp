// A board for this computer with a model behind its pins, for pins_code_test.cpp: the side of the line that a board's
// core has, with simplicial_pins_line.cpp (boards/program) in the place of the pins. What the program reads comes from
// a table, a value a step, as the computer would send it; what it writes is printed after each step.
//   program <table> <steps>
// The table: a line for each value the program reads, in the program's order: "v <value of step 0> <of step 1> …".
// Printed: "setup …" lines as by host_board.cpp, then a line a step: sig<i>= and w<i>=, what the program wrote on its
// i-th pin.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

#include "simplicial.h"
#include "simplicial_protocol.h"

Timer timer;
Computer computer;

namespace {

std::size_t at = 0;  // the step
float step_length = 0;
const float* signals = nullptr;
int signal_count = 0;

[[noreturn]] void wrong(const char* what) {
  fprintf(stderr, "%s at step %zu\n", what, at);
  exit(3);
}

// The bytes of a PINS frame fed one at a time: what the file says as the last of them comes, and nothing before.
uint8_t feed(const std::vector<uint8_t>& frame) {
  for (std::size_t i = 0; i + 1 < frame.size(); ++i)
    if (sbp::pinsByte(frame[i]) != sbp::PINS_NONE) wrong("a frame's middle was taken for its end");
  return sbp::pinsByte(frame.back());
}

}  // namespace

void Timer::every(float dt, bool) {
  step_length = dt;
  printf("setup every %.9g\n", static_cast<double>(dt));
}
bool Timer::due() { return true; }
float Timer::seconds() const {
  const long microseconds = static_cast<long>(step_length * 1e6f + 0.5f);
  return static_cast<float>(static_cast<double>(at) * static_cast<double>(microseconds) / 1e6);
}
void Computer::begin(uint32_t, float* const*, uint8_t, const float* s, uint8_t n, bool) {
  signals = s;
  signal_count = n;
  printf("setup computer\n");
}
void sbp::waitMicroseconds(uint16_t) {}

void setup();
void loop();

int main(int argc, char** argv) {
  if (argc != 3) return 2;
  std::vector<std::vector<float>> table;
  FILE* file = fopen(argv[1], "r");
  if (!file) return 2;
  for (char mark[4]; fscanf(file, "%3s", mark) == 1;) {
    std::vector<float>& values = table.emplace_back();
    for (float v; fscanf(file, "%f", &v) == 1;) values.push_back(v);
  }
  fclose(file);
  setup();
  const long steps = atol(argv[2]);
  for (long k = 0; k <= steps; ++k) {
    at = static_cast<std::size_t>(k);
    std::vector<uint8_t> body = {sbp::PINS,
                                 static_cast<uint8_t>(k),
                                 static_cast<uint8_t>(k >> 8),
                                 0,
                                 0,
                                 static_cast<uint8_t>(k == 1 ? sbp::PINS_CLOCKLESS : 0)};
    for (const std::vector<float>& values : table) {
      if (at >= values.size()) wrong("the table is short");
      uint8_t bytes[4];
      memcpy(bytes, &values[at], 4);
      body.insert(body.end(), bytes, bytes + 4);
    }
    std::vector<uint8_t> frame(sbp::frame_size(static_cast<uint16_t>(body.size())));
    frame.resize(sbp::frame(body.data(), static_cast<uint16_t>(body.size()), frame.data()));
    if (feed(frame) != sbp::PINS_NEW) wrong("the values weren't taken");
    if (sbp::pinsClockless() != (k == 1)) wrong("the clock's flag is wrong");
    sbp::pinsUsed();
    loop();
    if (feed(frame) != sbp::PINS_AGAIN) wrong("a repeat wasn't seen as one");
    for (int i = 0; i < signal_count; ++i) printf("sig%d=%.9g ", i, static_cast<double>(signals[i]));
    uint8_t count = 0;
    const float* written = sbp::pinsWritten(&count);
    for (int i = 0; i < count; ++i) printf("w%d=%.9g ", i, static_cast<double>(written[i]));
    printf("\n");
  }
  return 0;
}
