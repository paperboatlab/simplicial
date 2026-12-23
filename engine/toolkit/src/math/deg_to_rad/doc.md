Turn an angle from degrees into radians.

## Description

The Deg to Rad block multiplies its input by $\pi/180$. The blocks that work with angles take radians, and so do the functions `sin`, `cos` and `tan` of an [[function]].

## Examples

### Find the height of a slope

A slope is 10 m long and rises at 30°. Its height is the length times the sine of the angle, and the sine needs radians.

![[deg_to_rad-slope.psf]]

The display shows 5, in metres.

### See some angles

| Degrees | −90 | 0 | 30 | 45 | 90 | 180 | 360 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Radians | −1.571 | 0 | 0.524 | 0.785 | 1.571 | 3.142 | 6.283 |

## Inputs

- `u`: The angle in degrees.

## Outputs

- `y`: The angle in radians.

## See also

- **Blocks:** [[rad_to_deg]], [[wrap_angle]], [[angle_diff]], [[function]]
