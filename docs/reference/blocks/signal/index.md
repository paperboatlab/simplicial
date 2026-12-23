# signal

Signals f(t). `t` is the block's input `t` when wired (a step's `progress`, so the signal
follows the step's own time), else the run clock. All output `y` except `clock` (out `t`).

## Generators

In C++ there are `clock`, `fft` and `generator`, the abstract parent: f is an expression
(config `f`) over `t` and the definition's number params. The rest are defined on it in TOML
(`engine/toolkit/src/signal/blocks.toml`), and a descriptor defines more the same way:

```toml
[[blocks]]
use = "signal/generator"
type = "sine"
label = "Sine"
params = { amplitude = 1, frequency = 1, phase = 0, offset = 0 }
config = { f = "offset + amplitude * sin(2 * pi * frequency * t + phase)" }
```

## Expressions

Numbers, names, `+ - * / % ^`, comparisons (1 or 0), `&& || !`, `c ? a : b`, `pi`, `e` and
`sin cos tan asin acos atan atan2 sinh cosh tanh exp log log10 sqrt abs floor ceil round sign
frac min max clamp mod pow`.

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Clock](clock-light.svg) | [[reference/blocks/signal/clock\|Clock]] | The run's time, in seconds. |
| ![FFT](fft-light.svg) | [[reference/blocks/signal/fft\|FFT]] | The amplitude spectrum of the last N samples of u (pocketfft), and its strongest frequency. rate 0 reads the run clock's. |
| ![Pulse](pulse-light.svg) | [[reference/blocks/signal/pulse\|Pulse]] | A pulse train: amplitude for width % of each period, from delay on. |
| ![Sine](sine-light.svg) | [[reference/blocks/signal/sine\|Sine]] | A smooth wave: amplitude, frequency, phase. |
| ![Step](step-light.svg) | [[reference/blocks/signal/step\|Step]] | Jumps to a value at a time. |
| ![Ramp](ramp-light.svg) | [[reference/blocks/signal/ramp\|Ramp]] | Rises steadily from a start. |
| ![Square](square-light.svg) | [[reference/blocks/signal/square\|Square]] | Flips between plus and minus its amplitude. |
| ![Ease](ease-light.svg) | [[reference/blocks/signal/ease\|Ease]] | Shapes a 0–1 progress into a smooth curve. |
| ![f(t)](function-light.svg) | [[reference/blocks/signal/function\|f(t)]] | Any f(t) you type. |

## Contents

### Blocks

```toctree
[[reference/blocks/signal/clock]]
[[reference/blocks/signal/fft]]
[[reference/blocks/signal/pulse]]
[[reference/blocks/signal/sine]]
[[reference/blocks/signal/step]]
[[reference/blocks/signal/ramp]]
[[reference/blocks/signal/square]]
[[reference/blocks/signal/ease]]
[[reference/blocks/signal/function]]
```
