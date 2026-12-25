Turn an angle from radians into degrees.

## Description

The Rad to Deg block multiplies its input by $180/\pi$. Angles in a flow are usually in radians, and degrees are easier to read on a display or in a plot.

## Examples

### Show the angle of a shaft

A shaft turns at 0.5 rad/s, and the graph shows its angle in degrees.

![[rad_to_deg-angle.psf]]

The angle is 28.6° after 1 s, 57.3° after 2 s and 85.9° after 3 s.

### See some angles

| Radians | 0 | 0.5 | 1 | 1.571 | 3.142 | 6.283 |
| --- | --- | --- | --- | --- | --- | --- |
| Degrees | 0 | 28.6 | 57.3 | 90 | 180 | 360 |

## Inputs

- `u`: The angle in radians.

## Outputs

- `y`: The angle in degrees.

## See also

- **Blocks:** [[deg_to_rad]], [[wrap_angle]], [[atan2]], [[display]]
