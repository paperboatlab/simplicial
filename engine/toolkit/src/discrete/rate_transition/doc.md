Hand a signal on to a part that works at another rate.

## Description

The Rate transition block stands between two parts of a flow, such as a fast controller and a slow one. It takes its input every `sample_time` seconds and holds it in between.

With `mode` at `hold` it gives the value it has just taken, as a [[zoh]] does. With `delay` it gives the one before. The slower part then gets a value that is one sample old, as from a computer that hands its result over when its turn is up. In this mode the output doesn't depend on the input of the same moment, so a loop may pass through the block.

## Examples

### Hand a temperature over twice a second

A temperature starts at 10 °C and rises by 2 °C each second. The block works with `delay` and a `sample_time` of 0.5 s.

![[rate_transition-slow.psf]]

With `hold` the output takes the temperature at each sample. With `delay` it is one sample behind, and begins with `initial`, 10 °C here:

![[rate_transition-slow.csv]]

## Inputs

- `u`: The signal from the first part.

## Outputs

- `y`: The signal for the second part.

## Parameters

- `mode`: Whether the output is the newest sample or the one before.
- `initial`: The output until there is a sample to give: with `delay` until the second one, with `hold` until the first.
- `sample_time` (`0` or more): Time between two samples. `0` is every clock step.
- `sample_offset` (`0` or more): Time of the first sample. Until then the output is `initial`.

## Block characteristics

- Direct feedthrough: except with `mode` at `delay`

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[zoh]], [[unit_delay]], [[discrete_integrator]]
