// May be copied, changed and passed on under any terms, as a start for your own board.
// The clock, the steps and the line to the computer. Nothing here touches a pin.
#include "rover_chip.h"
#include "simplicial.h"
#include "simplicial_board.h"

Timer timer;
Computer computer;

// the pins' half's, or this: with a model behind the pins that half isn't built, and nothing is to switch off
__attribute__((weak)) void outputs_off() {}

namespace {

uint32_t period_ms = 0, started_ms = 0, step = 0;
bool stop_late = false, running = false, stopped = false;

void stop() {  // no more steps, and every output off
  stopped = true;
  outputs_off();
}

}  // namespace

void Timer::every(float dt, bool stop_when_late) {
  period_ms = static_cast<uint32_t>(dt * 1000.0f + 0.5f);
  stop_late = stop_when_late;
}

bool Timer::due() {
  if (stopped) return false;
  const uint32_t now = chip_milliseconds();
  if (!running) {
    running = true;
    started_ms = now;
    return true;
  }
  if (now - started_ms < period_ms) return false;
  started_ms += period_ms;
  ++step;
  if (now - started_ms >= period_ms && stop_late) stop();
  return !stopped;
}

float Timer::seconds() const { return static_cast<float>(step * period_ms) / 1000.0f; }

// The line to the computer: a real board answers it here, as simplicial_protocol.h says.
void Computer::begin(uint32_t, float* const*, uint8_t, const float*, uint8_t, bool) {}
