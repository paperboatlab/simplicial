Test whether all of several conditions hold.

## Description

The And block holds when every one of its inputs holds. An input holds while it is above 0, so 1 and 0.2 hold, and 0 and −1 don't.

With `form` at `signal` the block gives 1 while it holds and 0 while it doesn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` when all of them hold, and by `no` when one doesn't.

| `a` | `b` | `y` |
| --- | --- | --- |
| 0 | 0 | 0 |
| 1 | 0 | 0 |
| 0 | 1 | 0 |
| 1 | 1 | 1 |

## Examples

### Fill a tank while there is room

A pump runs when it is switched on and the tank has room. The level rises by 0.5 m each second, and the tank is full at 2 m.

![[and-pump.psf]]

The pump is switched on at 1 s, and stops at 4 s because the tank is full.

![[and-pump.csv]]

## Inputs

- `in`: The path comes in here.
- `a`, `b`: The conditions. One that isn't connected doesn't hold.

## Outputs

- `y`: 1 while all of them hold, else 0.
- `yes`: The path leaves here when all of them hold.
- `no`: The path leaves here when one of them doesn't.

## Parameters

- `form`: `signal` gives 1 or 0, `step` branches the path of a step flow.
- `inputs` (whole number, `1` to `26`): How many conditions there are.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[or]], [[not]], [[xor]], [[compare]]
