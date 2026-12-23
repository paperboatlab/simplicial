Test whether at least one of several conditions holds.

## Description

The Or block holds when one of its inputs holds, or more than one. An input holds while it is above 0, so 1 and 0.2 hold, and 0 and −1 don't.

The block gives 1 while it holds and 0 while it doesn't.

| `a` | `b` | `y` |
| --- | --- | --- |
| 0 | 0 | 0 |
| 1 | 0 | 1 |
| 0 | 1 | 1 |
| 1 | 1 | 1 |

> [!warning] Known fault
> With `form` at `step` the block has no port where the path comes in, so it can't stand in the path of a step flow. Leave `form` at `signal` and wire the block to the `cond` of an [[if]] in its step form instead.

## Examples

### Stop a machine with either of two buttons

One button is pressed at 1 s and the other at 3 s, each for half a second.

![[or-stop.psf]]

The machine gets the signal to stop both times:

![[or-stop.csv]]

## Inputs

- `a`, `b`: The conditions. One that isn't connected doesn't hold.

## Outputs

- `y`: 1 while one of them holds, else 0.
- `yes`: The path leaves here when one of them holds.
- `no`: The path leaves here when none does.

## Parameters

- `form`: `signal` gives 1 or 0. `step` doesn't work: see the known fault above.
- `inputs` (whole number, `1` to `26`): How many conditions there are.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[and]], [[xor]], [[not]], [[compare]]
