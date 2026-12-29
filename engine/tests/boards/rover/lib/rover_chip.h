// May be copied, changed and passed on under any terms, as a start for your own board.
// The made-up chip of the Rover: on a real board this is the maker's kit, under the library.
#pragma once
#include <stdint.h>

enum ChipMode : uint8_t { CHIP_IN, CHIP_IN_PULLUP, CHIP_OUT, CHIP_PWM };

void chip_mode(uint8_t line, ChipMode mode);
bool chip_read(uint8_t line);
void chip_write(uint8_t line, bool high);
uint16_t chip_convert(uint8_t channel);               // 0 to 4095
void chip_compare(uint8_t line, uint16_t share);      // of 65535
void chip_pulse(uint8_t line, uint16_t microseconds);  // every 20 ms
uint32_t chip_milliseconds();
void chip_on_change(uint8_t line, void (*handler)(void*), void* about);
uint32_t chip_echo(uint8_t trigger, uint8_t echo);  // microseconds of the last echo, 0 before the first
