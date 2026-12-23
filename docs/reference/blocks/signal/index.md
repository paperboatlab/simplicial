# Signal blocks

Waves, steps, ramps and pulses, a block for your own formula, and a spectrum.

A signal flow often starts with one of these. A [[reference/blocks/signal/step|Step]] shows how a motor or a controller answers to a sudden change, a [[reference/blocks/signal/sine|Sine]] how it follows a wave, and a [[reference/blocks/signal/ramp|Ramp]] raises a value slowly. Each gives one number as a function of the time.

The time is that of the run, in seconds. When something is connected to `t`, that takes its place, so a signal can also follow a movement from its start to its end. [[reference/blocks/signal/ease|Ease]] is made for that.

[[reference/blocks/signal/function|f(t)]] takes any formula. Other names in it become inputs, so one block can do the work of several math blocks.

[[reference/blocks/signal/fft|FFT]] goes the other way. It takes a signal and finds the frequencies in it.

## Blocks

### Sources

|  | Block | What it does |
| :---: | --- | --- |
| ![Step](step-light.svg) | [[reference/blocks/signal/step\|Step]] | Jump from 0 to a value at a time. |
| ![Sine](sine-light.svg) | [[reference/blocks/signal/sine\|Sine]] | Make a smooth wave. |
| ![Ramp](ramp-light.svg) | [[reference/blocks/signal/ramp\|Ramp]] | Rise steadily from a time on. |
| ![Square](square-light.svg) | [[reference/blocks/signal/square\|Square]] | Change back and forth between two values. |
| ![Pulse](pulse-light.svg) | [[reference/blocks/signal/pulse\|Pulse]] | Switch on for a part of each period. |
| ![Clock](clock-light.svg) | [[reference/blocks/signal/clock\|Clock]] | Give the time of the run. |

### Formulas and curves

|  | Block | What it does |
| :---: | --- | --- |
| ![f(t)](function-light.svg) | [[reference/blocks/signal/function\|f(t)]] | Compute any formula you type. |
| ![Ease](ease-light.svg) | [[reference/blocks/signal/ease\|Ease]] | Make a movement start and end gently. |

### Spectrum

|  | Block | What it does |
| :---: | --- | --- |
| ![FFT](fft-light.svg) | [[reference/blocks/signal/fft\|FFT]] | Find the frequencies in a signal. |

## Related information

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]], [[guides/see-results/plot-with-the-scope|Plot with the Scope]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/base/constant|Number]], [[reference/blocks/math/random_number|Random Number]], [[reference/blocks/base/from_series|From series]]

## Contents

### Sources

```toctree
[[reference/blocks/signal/step]]
[[reference/blocks/signal/sine]]
[[reference/blocks/signal/ramp]]
[[reference/blocks/signal/square]]
[[reference/blocks/signal/pulse]]
[[reference/blocks/signal/clock]]
```

### Formulas and curves

```toctree
[[reference/blocks/signal/function]]
[[reference/blocks/signal/ease]]
```

### Spectrum

```toctree
[[reference/blocks/signal/fft]]
```
