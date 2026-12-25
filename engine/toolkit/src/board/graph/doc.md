Plot a signal over time.

## Description

The Graph block draws its input over the time of the run. The line always fills the instrument, from the least value to the greatest, and the latest value stands beside the name. A vector gives one line for each of its numbers.

A Graph has no axes. To read values off, to zoom or to compare signals, use a [[scope]].

A station can compute its flow once instead of over time. There the Graph draws a vector over the places of its numbers, and [[points]] with x across and y upwards.

## Examples

### See a motor speed up

The motor gets 12 V at 1 s. For each volt it turns with 10 rad/s, and its time constant is 0.5 s.

![[graph-motor.psf]]

The graph shows the speed. It rises towards 120 rad/s and has 118 rad/s at 3 s:

![[graph-motor.csv]]

## Inputs

- `in`: The signal. A vector gives several lines.

## Tips

- The run records every clock step, also when the screen shows fewer. [[guides/see-results/save-results|Save the results]] to work with the numbers.

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/see-results/save-results|Save results to a file]]
- **Blocks:** [[scope]], [[display]], [[to_series]], [[mux]]
