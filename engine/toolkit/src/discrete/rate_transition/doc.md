Hand a signal on to a part that works at another rate.

## Description

The Rate transition block stands between two parts of a flow, such as a fast controller and a slow one. It takes its input every `sample_time` seconds and holds it in between.

With `mode` at `hold` it gives the value it has just taken, as a [[zoh]] does. With `delay` it gives the one before. The slower part then gets a value that is one sample old, as from a computer that hands its result over when its turn is up. In this mode the output doesn't depend on the input of the same moment, so a loop may pass through the block.

## Examples

### Hand a temperature over twice a second

A temperature starts at 10 °C and rises by 2 °C each second. The block works with `delay` and a `sample_time` of 0.5 s.

![[rate_transition-slow.psf]]

The output is one sample behind:

![[rate_transition-slow.csv]]

The two modes give, in °C:

| Time (s) | 0 | 0.5 | 1 | 1.5 | 2 |
| --- | --- | --- | --- | --- | --- |
| `hold` | 10 | 11 | 12 | 13 | 14 |
| `delay`, with `initial` at 10 | 10 | 10 | 11 | 12 | 13 |

## Inputs

- `u`: The signal from the first part.

## Outputs

- `y`: The signal for the second part.

## Parameters

- `mode`: Whether the output is the newest sample or the one before.
- `initial`: The first output with `delay`. `hold` doesn't use it.
- `sample_time` (`0` or more): Time between two samples. `0` is every clock step.
- `sample_offset` (`0` or more): Time of the first sample. Until then the output is 0.

## Block characteristics

- Direct feedthrough: except with `mode` at `delay`

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[zoh]], [[unit_delay]], [[discrete_integrator]]
