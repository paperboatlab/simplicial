Take samples of a signal and hold each until the next.

## Description

The Zero-order hold block reads its input every `sample_time` seconds and keeps that value until it reads again. This is how a digital controller sees a sensor, and how its output reaches a motor.

A long `sample_time` makes a control loop slow to react, and a loop that was calm can start to swing. Put this block into a loop to see how many samples a second a controller needs.

## Examples

### See what a controller sees

A sensor's signal swings once in 2 s. A controller reads it every 0.2 s.

![[zoh-controller.psf]]

The controller works with steps. At 0.3 s it still has the value from 0.2 s, 0.59, while the signal is at 0.81.

![[zoh-controller.csv]]

## Inputs

- `u`: The signal.

## Outputs

- `y`: Its last sample.

## Parameters

- `sample_time` (more than `0`): Time between two samples.
- `sample_offset` (`0` or more): Time of the first sample, below `sample_time`. Until then the output is 0.

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[rate_transition]], [[unit_delay]], [[transport_delay]], [[pid]]
