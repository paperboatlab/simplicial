Give a short pulse again and again.

## Description

The Interval block gives 1 for one clock step each time `interval` milliseconds have passed, and 0 in between. Use it to do something regularly: count, sample a value, start a path in a step flow.

The first pulse comes one interval after the start. `start` and `stop` turn the block on and off. With nothing connected to them, it runs from the beginning.

For pulses with a length of their own, use [[pulse]].

## Examples

### Count twice a second

Each pulse adds 1 to the count. The Unit delay hands the last count back to the Sum. At 2.2 s the job is finished, and `stop` ends the pulses.

![[interval-count.psf]]

![[interval-count.csv]]

The count goes up at 0.5, 1, 1.5 and 2 s, and stays at 4.

## Inputs

- `start`: Starts the pulses when it rises above 0. Connected, the block waits for it.
- `stop`: Stops the pulses while it is above 0.

## Outputs

- `y`: 1 for one clock step at each pulse, else 0.

## Parameters

- `interval` (`1` or more): Time between two pulses, in milliseconds.

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[pulse]], [[timeout]], [[unit_delay]], [[signal_step]]
