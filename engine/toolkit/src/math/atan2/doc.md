Get the direction of a point from its coordinates.

## Description

The Atan2 block gives the angle at which the point (`x`, `y`) lies, seen from the origin. The angle is in radians. It counts from the x axis towards the y axis and lies between $-\pi$ and $\pi$.

The arctangent of `y` divided by `x` can't tell a direction from its opposite, and has no value where `x` is 0. This block looks at the signs of both.

## Examples

### Find the direction of a drone

A drone flies 3 m/s to the east and 3 m/s to the south. East is `x` and north is `y`, so its speed to the north is −3 m/s.

![[atan2-drone.psf]]

The display shows −45: the direction is 45° from east towards south.

### See the angles all around

| `x` | `y` | Output (rad) | In degrees |
| --- | --- | --- | --- |
| 1 | 0 | 0 | 0 |
| 1 | 1 | 0.785 | 45 |
| 0 | 1 | 1.571 | 90 |
| −1 | 1 | 2.356 | 135 |
| −1 | 0 | 3.142 | 180 |
| −1 | −1 | −2.356 | −135 |
| 0 | −1 | −1.571 | −90 |
| 0 | 0 | 0 | 0 |

## Inputs

- `y`: The coordinate along the y axis. It is the first input, as in the formula.
- `x`: The coordinate along the x axis.

## Outputs

- `y`: The angle, in radians.

## Tips

- [[hypot]] gives the distance of the same point. The two together turn x and y into an angle and a length.

## See also

- **Blocks:** [[hypot]], [[rad_to_deg]], [[angle_diff]], [[wrap_angle]]
