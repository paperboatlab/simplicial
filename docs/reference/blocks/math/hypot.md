---
help: ["simplicial.block.hypot"]
---

# Hypot

Get the length of the long side from the two short ones.

![The Hypot block](hypot-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `hypot`

## Description

The Hypot block gives the long side of a right-angled triangle:

$$
y = \sqrt{a^2 + b^2}
$$

It is the distance of a point from its two coordinates, and the size of a speed or a force from its two parts.

## Examples

### Measure a distance

A robot stands 3 m east and 4 m north of its dock.

![[reference/blocks/math/hypot-distance.psf]]

The display shows 5: the robot is 5 m away.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | One side, or one coordinate. |
| `b` | signal | The other one. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The length, 0 or more. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- For three coordinates, put a second Hypot behind the first: its `a` takes the first length, its `b` the third coordinate.

## See also

- **Blocks:** [[reference/blocks/math/atan2|Atan2]], [[reference/blocks/math/absolute|Absolute]], [[reference/blocks/math/arithmetic|Arithmetic]], [[reference/blocks/signal/function|f(t)]]
