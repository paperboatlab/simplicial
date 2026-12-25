# Signal blocks

Waves, steps, ramps and pulses, a block for your own formula, and a spectrum.

A signal flow often starts with one of these. A [[step]] shows how a motor or a controller answers to a sudden change, a [[sine]] how it follows a wave, and a [[ramp]] raises a value slowly. Each gives one number as a function of the time.

The time is that of the run, in seconds. When something is connected to `t`, that takes its place, so a signal can also follow a movement from its start to its end. [[ease]] is made for that.

[[function]] takes any formula. Other names in it become inputs, so one block can do the work of several math blocks.

[[fft]] goes the other way. It takes a signal and finds the frequencies in it.

## Blocks

### Sources

- `step`, `sine`, `ramp`, `square`, `pulse`, `clock`

### Formulas and curves

- `function`, `ease`

### Spectrum

- `fft`

## Related information

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]], [[guides/see-results/plot-with-the-scope|Plot with the Scope]], [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[constant]], [[random_number]], [[from_series]]
