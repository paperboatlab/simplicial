---
help: ["simplicial.block.wrap-angle"]
---

# Wrap Angle

Bring an angle back into one turn.

![The Wrap Angle block](wrap_angle-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `wrap_angle`

## Description

The Wrap Angle block takes full turns away from an angle, or adds them, until it lies between $-\pi$ and $\pi$ radians. The direction stays the same.

An angle that grows without end is hard to read and to compare. Wrapped, it starts again at $-\pi$ each time it passes $\pi$.

## Examples

### Watch a shaft turn

A shaft turns at 2 rad/s, and its angle grows by 12 rad in 6 s.

![[reference/blocks/math/wrap_angle-motor.psf]]

The wrapped angle jumps from 3.14 to −3.14 at 1.57 s, and again one turn later:

![[reference/blocks/math/wrap_angle-motor.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | An angle in radians. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The same direction, between $-\pi$ and $\pi$. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- To compare two angles, use [[reference/blocks/math/angle_diff|Angle Diff]]. It wraps the difference.

## See also

- **Blocks:** [[reference/blocks/math/angle_diff|Angle Diff]], [[reference/blocks/math/deg_to_rad|Deg to Rad]], [[reference/blocks/math/atan2|Atan2]], [[reference/blocks/math/map_range|Map Range]]
