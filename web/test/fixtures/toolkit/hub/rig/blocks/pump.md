# Pump

Moves water into the tank at the rate you ask for.

![The Pump block](pump-light.svg)

**Toolkit:** [[rig/index|rig]] · **Type:** `pump`

## Description

The pump never runs faster than its `max`; the mode `pulse` runs it in bursts. The level that makes is what
[[rig/blocks/tank_level|the gauge]] shows.

$$ flow = \min(rate,\ max) $$

## Examples

### Fill the tank

![[rig/blocks/fill.psf]]

The tank fills at the pump's `max`.

![[rig/blocks/fill.csv]]

## Ports

### Inputs

| Port | Type | Unit | Description |
| --- | --- | --- | --- |
| `rate` | signal | L/s | the rate you ask for. |
| `on` | signal |  | the pump runs while this is above `0`. |

### Outputs

| Port | Type | Unit | Description |
| --- | --- | --- | --- |
| `flow` | signal | L/s | the water it moves. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `max` | number, above `0` | `2.5` | L/s | the fastest rate. |
| `mode` | `smooth`, `pulse` | `smooth` |  | `smooth` for an even flow, `pulse` for bursts. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | No: a feedback loop may pass through the block. The rate acts from the next clock step on. |
| States | none |

## Tips

- Two pumps in one pipe: add their flows.

## See also

- **Topics:** [Run a flow](pb:simplicial/guides/run/run-a-flow)
- **Blocks:** [[rig/blocks/valves|Valves]], [PID](pb:simplicial/reference/blocks/continuous/pid)
