---
help: ["simplicial.block.lerp"]
---

# Lerp

Get a value between two others.

![The Lerp block](lerp-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `lerp`

## Description

The Lerp block goes from `a` to `b` on a straight line, and `t` says how far:

$$
y = a + t\,(b - a)
$$

At a `t` of 0 the output is `a`, at 0.5 it is halfway, at 1 it is `b`. A `t` outside 0 to 1 goes on along the same line. Put a [[reference/blocks/math/clamp|Clamp]] before `t` to stop at the ends.

## Examples

### Warm up slowly

An oven goes from 20 °C to 60 °C in 2 s. A [[reference/blocks/signal/ramp|Ramp]] counts the way from 0 to 1, and [[reference/blocks/signal/ease|Ease]] makes it start and end gently.

![[reference/blocks/math/lerp-setpoint.psf]]

The temperature wanted is 26 °C after 0.5 s, 40 °C after 1 s, and stays at 60 °C from 2 s on.

![[reference/blocks/math/lerp-setpoint.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | The value at a `t` of 0. |
| `b` | signal | The value at a `t` of 1. |
| `t` | signal | How far to go, usually from 0 to 1. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The value in between. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/signal/ease|Ease]], [[reference/blocks/math/map_range|Map Range]], [[reference/blocks/signal/ramp|Ramp]], [[reference/blocks/math/clamp|Clamp]]
