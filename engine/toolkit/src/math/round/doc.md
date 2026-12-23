Round a number to a whole one.

## Description

The Round block gives a whole number close to its input. `mode` says which: the nearest, the one below, the one above, or the one towards 0. In the mode `round`, a number halfway between two goes away from 0.

## Examples

### Count full turns

A wheel makes 0.8 turns each second. `mode` is `floor`, so a turn counts when it is complete.

![[round-turns.psf]]

The count goes up at 1.25 s, 2.5 s and 3.75 s:

![[round-turns.csv]]

### Compare the modes

| `u` | `round` | `floor` | `ceil` | `truncate` |
| --- | --- | --- | --- | --- |
| −1.5 | −2 | −2 | −1 | −1 |
| −0.4 | 0 | −1 | 0 | 0 |
| 0.5 | 1 | 0 | 1 | 0 |
| 1.2 | 1 | 1 | 2 | 1 |
| 2.5 | 3 | 2 | 3 | 2 |

## Inputs

- `u`: Any number.

## Outputs

- `y`: A whole number.

## Parameters

- `mode`: `round` is the nearest, `floor` below, `ceil` above, `truncate` towards 0.

## Tips

- To round to a step of 0.1, multiply by 10 before the block and by 0.1 after it.

## See also

- **Blocks:** [[absolute]], [[gain]], [[to_text]], [[zoh]]
