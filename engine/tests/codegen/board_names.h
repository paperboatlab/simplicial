// What stands before a program's first line on a board and a block's name could run into: macros, types and functions
// of a small board's C++. Put in front of each program the test builds (-include).
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.1415926535897932384626433832795
#define HALF_PI 1.5707963267948966192313216916398
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define HIGH 0x1
#define LOW 0x0
#define INPUT 0x0
#define OUTPUT 0x1
#define DEC 10
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define abs(x) ((x) > 0 ? (x) : -(x))
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define round(x) ((x) >= 0 ? (long)((x) + 0.5) : (long)((x) - 0.5))
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)
#define sq(x) ((x) * (x))
#define bit(b) (1UL << (b))
#define word(...) makeWord(__VA_ARGS__)
#define F(string_literal) (string_literal)
#define PORTB (*(volatile uint8_t*)0x25)
#define PINB (*(volatile uint8_t*)0x23)
#define SREG (*(volatile uint8_t*)0x5F)
#define ADC (*(volatile uint16_t*)0x78)
#define interrupts() sei()
typedef uint8_t byte;
typedef bool boolean;
static const uint8_t A0 = 14;
void pinMode(uint8_t, uint8_t);
unsigned long millis(void);
void delay(unsigned long);
