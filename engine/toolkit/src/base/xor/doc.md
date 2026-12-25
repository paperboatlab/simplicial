Test whether exactly one of two conditions holds.

## Description

The Xor block holds when one of its two inputs holds and the other doesn't. An input holds while it is above 0.

With `form` at `signal` the block gives 1 while it holds and 0 while it doesn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` or by `no`.

| `a` | `b` | `y` |
| --- | --- | --- |
| 0 | 0 | 0 |
| 1 | 0 | 1 |
| 0 | 1 | 1 |
| 1 | 1 | 0 |

## Examples

### Work one light from two switches

A light has a switch at the door and one at the bed. Flipping either of them changes the light.

![[xor-light.psf]]

The switch at the door turns the light on at 1 s, and the one at the bed turns it off at 2.5 s.

![[xor-light.csv]]

## Inputs

- `a`: The first condition.
- `b`: The second condition.
- `in`: The path comes in here.

## Outputs

- `y`: 1 while exactly one of them holds, else 0.
- `yes`: The path leaves here when exactly one of them holds.
- `no`: The path leaves here when both do, or none.

## Parameters

- `form`: `signal` gives 1 or 0, `step` branches the path of a step flow.

## See also

- **Blocks:** [[or]], [[and]], [[not]], [[switch]]
