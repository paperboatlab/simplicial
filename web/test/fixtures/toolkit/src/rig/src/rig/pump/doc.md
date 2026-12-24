Moves water into the tank at the rate you ask for.

## Description

The pump never runs faster than its `max`; the mode `pulse` runs it in bursts. The level that makes is what
[[tank_level|the gauge]] shows.

$$ flow = \min(rate,\ max) $$

## Examples

### Fill the tank

![[fill.psf]]

The tank fills at the pump's `max`.

![[fill.csv]]

## Inputs

- `rate`: the rate you ask for.
- `on`: the pump runs while this is above `0`.

## Outputs

- `flow`: the water it moves.

## Parameters

- `max` (above `0`): the fastest rate.
- `mode`: `smooth` for an even flow, `pulse` for bursts.

## Block characteristics

- Direct feedthrough: The rate acts from the next clock step on.
- States: none

## Tips

- Two pumps in one pipe: add their flows.

## See also

- **Topics:** [[guides/run/run-a-flow|Run a flow]]
- **Blocks:** [[valves]], [[pid|PID]]
