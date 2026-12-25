---
help: ["simplicial.block.rad-to-deg"]
---

# Rad to Deg

Turn an angle from radians into degrees.

![The Rad to Deg block](rad_to_deg-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `rad_to_deg`

## Description

The Rad to Deg block multiplies its input by $180/\pi$. Angles in a flow are usually in radians, and degrees are easier to read on a display or in a plot.

## Examples

### Show the angle of a shaft

A shaft turns at 0.5 rad/s, and the graph shows its angle in degrees.

![[reference/blocks/math/rad_to_deg-angle.psf]]

The angle is 28.6° after 1 s, 57.3° after 2 s and 85.9° after 3 s.

### See some angles

| Radians | 0 | 0.5 | 1 | 1.571 | 3.142 | 6.283 |
| --- | --- | --- | --- | --- | --- | --- |
| Degrees | 0 | 28.6 | 57.3 | 90 | 180 | 360 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The angle in radians. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The angle in degrees. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/deg_to_rad|Deg to Rad]], [[reference/blocks/math/wrap_angle|Wrap Angle]], [[reference/blocks/math/atan2|Atan2]], [[reference/blocks/board/display|Display]]
