---
help: ["simplicial.block.absolute"]
---

# Absolute

Get the size of a number, without its sign.

![The Absolute block](absolute-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `absolute`

## Description

The Absolute block gives $|u|$: a number below 0 comes out positive, any other as it is.

The output has a corner where `u` crosses 0. The solver ends a step there and starts the next one after the corner, so no step runs across it.

## Examples

### Measure how far a pendulum is from the middle

A pendulum swings 2 cm to either side, once in 2 s. Its distance from the middle has no sign.

![[reference/blocks/math/absolute-pendulum.psf]]

The distance is 2 cm at both ends of the swing, and 0 each time the pendulum passes the middle:

![[reference/blocks/math/absolute-pendulum.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | Any number. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | Its size, 0 or more. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/threshold|Threshold]], [[reference/blocks/math/deadband|Deadband]], [[reference/blocks/math/hypot|Hypot]], [[reference/blocks/math/round|Round]]
