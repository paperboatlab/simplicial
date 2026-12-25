---
help: ["simplicial.block.angle-diff"]
---

# Angle Diff

Get the shortest turn between two angles.

![The Angle Diff block](angle_diff-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `angle_diff`

## Description

The Angle Diff block gives `a` − `b` as a turn: from `b` to `a`, by the shorter way. The angles are in radians, and the result lies between $-\pi$ and $\pi$. It is negative when the turn goes against the direction in which angles grow.

A plain subtraction goes wrong where the angles pass a full turn. From 350° to 10° it gives −340°, but the turn is 20°. A controller that gets the plain difference turns a robot the long way round.

## Examples

### Turn a robot the short way

A robot faces 350° and has to face 10°. [[reference/blocks/math/deg_to_rad|Deg to Rad]] turns both angles into radians, and [[reference/blocks/math/rad_to_deg|Rad to Deg]] turns the result back into degrees.

![[reference/blocks/math/angle_diff-heading.psf]]

The display shows 20: the robot turns 20°, through 0°. From 10° to 350° the block gives −20°.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | The angle to turn to, in radians. |
| `b` | signal | The angle to turn from, in radians. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The turn from `b` to `a`, in radians. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- Wire the output into the `e` input of a [[reference/blocks/continuous/pid|PID]] to control an angle that goes round, such as a heading.

## See also

- **Blocks:** [[reference/blocks/math/wrap_angle|Wrap Angle]], [[reference/blocks/math/atan2|Atan2]], [[reference/blocks/math/deg_to_rad|Deg to Rad]], [[reference/blocks/math/sum|Sum]]
