Choose between two values, or between two ways in a step flow.

## Description

The If block looks at `cond`, which holds while it is above 0.

With `form` at `signal` the block passes on `a` while `cond` holds, and `b` while it doesn't. Both can be any value: a number, a vector, a text, an image.

With `form` at `step` the block stands in the path of a step flow. The path arrives at `in` and leaves at once, by `yes` when `cond` holds and by `no` when it doesn't.

## Examples

### Heat a room by day

The room gets 21 °C while `day` is 1, and 16 °C otherwise.

![[if-setpoint.psf]]

`day` is 1 from 2 s to 5 s, and the setpoint follows:

![[if-setpoint.csv]]

### Branch a step flow

A tank is full when its level is over 1.5 m. The level is 1.8 m here.

![[if-level.psf]]

The path leaves by `yes`, and the Console shows *The tank is full*.

## Inputs

- `cond`: The condition. It holds while it is above 0.
- `a`: What `y` gives while the condition holds.
- `b`: What `y` gives while it doesn't.
- `in`: The path comes in here.

## Outputs

- `y`: `a` or `b`, as it is. An input that isn't connected gives 0.
- `yes`: The path leaves here when the condition holds.
- `no`: The path leaves here when it doesn't.

## Parameters

- `form`: `signal` chooses a value, `step` a way for the path.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[compare]], [[signal_switch]], [[and]], [[while]]
