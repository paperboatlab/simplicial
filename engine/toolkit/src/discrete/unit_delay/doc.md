Give the sample before.

## Description

The Unit delay block takes its input at each sample and gives it at the next one:

$$
y_k = u_{k-1}
$$

It takes a sample every `sample_time` seconds. With `sample_time` at 0 it takes one at every clock step. The first output is `initial`. Any value goes through: a number, a vector, a text.

The output doesn't depend on the input of the same moment. A loop of blocks that work in samples needs such a block, because a value that depends on itself can't be computed.

## Examples

### Count up

A count is the count before, plus 1. `before` keeps it for a second, and the [[sum]] adds 1.

![[unit_delay-counter.psf]]

The count starts at 1 and grows each second. `before` has the same values one second later:

![[unit_delay-counter.csv]]

## Inputs

- `u`: The value.

## Outputs

- `y`: The value of the sample before.

## Parameters

- `initial`: The first output, before there is a sample.
- `sample_time` (`0` or more): Time between two samples. `0` is every clock step.
- `sample_offset` (`0` or more): Time of the first sample, below `sample_time`. Until then the output is 0.

## Tips

- The input minus the output, divided by the sample time, is how fast a signal changes. [[derivative]] does that with a filter against noise.

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[transport_delay]], [[zoh]], [[discrete_integrator]], [[derivative]]
