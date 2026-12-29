// May be copied, changed and passed on under any terms, as a start for your own board.
// The made-up chip does nothing: enough for a program to build.
#include "rover_chip.h"

void chip_mode(uint8_t, ChipMode) {}
bool chip_read(uint8_t) { return false; }
void chip_write(uint8_t, bool) {}
uint16_t chip_convert(uint8_t) { return 0; }
void chip_compare(uint8_t, uint16_t) {}
void chip_pulse(uint8_t, uint16_t) {}
uint32_t chip_milliseconds() {
  static uint32_t now = 0;
  return now++;
}
void chip_on_change(uint8_t, void (*)(void*), void*) {}
uint32_t chip_echo(uint8_t, uint8_t) { return 0; }
