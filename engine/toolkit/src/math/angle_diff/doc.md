Get the shortest turn between two angles.

## Description

The Angle Diff block gives `a` − `b` as a turn: from `b` to `a`, by the shorter way. The angles are in radians, and the result lies between $-\pi$ and $\pi$. It is negative when the turn goes against the direction in which angles grow.

A plain subtraction goes wrong where the angles pass a full turn. From 350° to 10° it gives −340°, but the turn is 20°. A controller that gets the plain difference turns a robot the long way round.

## Examples

### Turn a robot the short way

A robot faces 350° and has to face 10°. [[deg_to_rad]] turns both angles into radians, and [[rad_to_deg]] turns the result back into degrees.

![[angle_diff-heading.psf]]

The display shows 20: the robot turns 20°, through 0°. From 10° to 350° the block gives −20°.

## Inputs

- `a`: The angle to turn to, in radians.
- `b`: The angle to turn from, in radians.

## Outputs

- `y`: The turn from `b` to `a`, in radians.

## Tips

- Wire the output into the `e` input of a [[pid]] to control an angle that goes round, such as a heading.

## See also

- **Blocks:** [[wrap_angle]], [[atan2]], [[deg_to_rad]], [[sum]]
