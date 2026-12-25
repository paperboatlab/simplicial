Turn a condition round.

## Description

The Not block holds when its input doesn't. The input holds while it is above 0, so the block turns 1 into 0, and 0 or a negative number into 1.

With `form` at `signal` it gives 1 or 0. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` when the input doesn't hold, and by `no` when it does.

## Examples

### Heat only while the door is closed

The door is open from 1 s to 2.5 s.

![[not-heater.psf]]

The heater is off for as long as the door is open:

![[not-heater.csv]]

## Inputs

- `u`: The condition. Not connected, it doesn't hold, and the block gives 1.
- `in`: The path comes in here.

## Outputs

- `y`: 1 while the input doesn't hold, else 0.
- `yes`: The path leaves here when the input doesn't hold.
- `no`: The path leaves here when it does.

## Parameters

- `form`: `signal` gives 1 or 0, `step` branches the path of a step flow.

## See also

- **Blocks:** [[and]], [[or]], [[xor]], [[compare]]
