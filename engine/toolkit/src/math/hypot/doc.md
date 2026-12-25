Get the length of the long side from the two short ones.

## Description

The Hypot block gives the long side of a right-angled triangle:

$$
y = \sqrt{a^2 + b^2}
$$

It is the distance of a point from its two coordinates, and the size of a speed or a force from its two parts.

## Examples

### Measure a distance

A robot stands 3 m east and 4 m north of its dock.

![[hypot-distance.psf]]

The display shows 5: the robot is 5 m away.

## Inputs

- `a`: One side, or one coordinate.
- `b`: The other one.

## Outputs

- `y`: The length, 0 or more.

## Tips

- For three coordinates, put a second Hypot behind the first: its `a` takes the first length, its `b` the third coordinate.

## See also

- **Blocks:** [[atan2]], [[absolute]], [[arithmetic]], [[function]]
