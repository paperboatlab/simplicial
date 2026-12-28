// main() of a program built for this computer: `steps` steps, after them what went out, a line a step. After `steps`:
// pairs of a value's place in VALUES and a number, which a computer writes into it before the first step.
#include <stdio.h>
#include <stdlib.h>

#include "simplicial.h"

Timer timer;
Computer computer;

int main(int argc, char** argv) {
  if (argc < 2) return 2;
  setup();
  for (int i = 2; i + 1 < argc; i += 2) {
    const int at = atoi(argv[i]);
    if (at < 0 || at >= computer.value_count) return 2;
    *computer.values[at] = strtof(argv[i + 1], nullptr);
  }
  const long steps = atol(argv[1]);
  for (long k = 0; k <= steps; ++k) {
    timer.step = static_cast<uint32_t>(k);
    loop();
    for (int s = 0; s < computer.signal_count; ++s)
      printf(s ? " %.9g" : "%.9g", static_cast<double>(computer.signals[s]));
    printf("\n");
  }
  return 0;
}
