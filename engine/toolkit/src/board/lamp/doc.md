Light up when a value passes a limit.

## Description

The Lamp block compares `in` with `threshold` and lights while the condition holds. With the defaults it lights above 0.5, so a condition from a [[compare]] or an [[and]] lights it. `op` chooses another comparison.

With `latch` on, the lamp stays lit from the first time on until the run ends, however short that time was. It says *ARMED* before and *TRIPPED* after.

`y` is 1 while the lamp is lit, so the flow can act on it.

## Examples

### Watch for a hot motor

The temperature swings between 23 °C and 33 °C, once every 4 s. Both lamps light above 30 °C, and `ever` has `latch` on.

![[lamp-hot.psf]]

| Time | Temperature | `now` | `ever` |
|---|---|---|---|
| 0 s | 28 °C | *OFF* | *ARMED* |
| 1 s | 33 °C | *ON* | *TRIPPED* |
| 3 s | 23 °C | *OFF* | *TRIPPED* |

## Inputs

- `in`: The value to compare. Not connected, the lamp stays off.

## Outputs

- `y`: 1 while the lamp is lit, else 0.

## Parameters

- `threshold`: The limit. It can follow a tunable variable during the run.
- `op`: The comparison, with `in` on the left and `threshold` on the right.
- `latch`: When on, the lamp stays lit until the run ends.
- `label`: The name under the lamp. When it is empty, the block's own name stands there.
- `color`: `signal` lights in the colour of the app, `danger` in red.

## Tips

- To end a run when the lamp lights, lead `y` to a [[when]] and from there to a [[stop]]. This needs a step flow.

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/write/use-variables|Use variables]]
- **Blocks:** [[threshold]], [[compare]], [[in_range]], [[display]]
