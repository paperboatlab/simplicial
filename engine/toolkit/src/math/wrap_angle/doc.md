Bring an angle back into one turn.

## Description

The Wrap Angle block takes full turns away from an angle, or adds them, until it lies between $-\pi$ and $\pi$ radians. The direction stays the same.

An angle that grows without end is hard to read and to compare. Wrapped, it starts again at $-\pi$ each time it passes $\pi$.

## Examples

### Watch a shaft turn

A shaft turns at 2 rad/s, and its angle grows by 12 rad in 6 s.

![[wrap_angle-motor.psf]]

The wrapped angle jumps from 3.14 to −3.14 at 1.57 s, and again one turn later:

![[wrap_angle-motor.csv]]

## Inputs

- `u`: An angle in radians.

## Outputs

- `y`: The same direction, between $-\pi$ and $\pi$.

## Tips

- To compare two angles, use [[angle_diff]]. It wraps the difference.

## See also

- **Blocks:** [[angle_diff]], [[deg_to_rad]], [[atan2]], [[map_range]]
