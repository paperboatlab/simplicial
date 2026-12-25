---
help: ["simplicial.block.deg-to-rad"]
---

# Deg to Rad

Turn an angle from degrees into radians.

![The Deg to Rad block](deg_to_rad-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `deg_to_rad`

## Description

The Deg to Rad block multiplies its input by $\pi/180$. The blocks that work with angles take radians, and so do the functions `sin`, `cos` and `tan` of an [[reference/blocks/signal/function|f(t)]].

## Examples

### Find the height of a slope

A slope is 10 m long and rises at 30°. Its height is the length times the sine of the angle, and the sine needs radians.

![[reference/blocks/math/deg_to_rad-slope.psf]]

The display shows 5, in metres.

### See some angles

| Degrees | −90 | 0 | 30 | 45 | 90 | 180 | 360 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Radians | −1.571 | 0 | 0.524 | 0.785 | 1.571 | 3.142 | 6.283 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The angle in degrees. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The angle in radians. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/rad_to_deg|Rad to Deg]], [[reference/blocks/math/wrap_angle|Wrap Angle]], [[reference/blocks/math/angle_diff|Angle Diff]], [[reference/blocks/signal/function|f(t)]]
