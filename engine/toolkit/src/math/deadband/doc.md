Ignore a signal while it is close to 0.

## Description

The Deadband block gives 0 while its input is no larger than `width`, in either direction. Beyond that, it gives how far the input is outside the band:

$$
y = \begin{cases} u - w & u > w \\ 0 & -w \le u \le w \\ u + w & u < -w \end{cases}
$$

where $w$ is `width`. The output starts from 0 at the edge of the band, so it doesn't jump. It stays smaller than the input by `width`.

## Examples

### Hold a robot still when the joystick is let go

A joystick rarely comes back to exactly 0, and the robot would creep. Here the stick moves from one end to the other and back, and a `width` of 0.2 keeps the robot still around the middle.

![[deadband-joystick.psf]]

At its ends the stick gives 1 and −1, the command 0.8 and −0.8.

![[deadband-joystick.csv]]

## Inputs

- `u`: The signal.

## Outputs

- `y`: How far the signal is outside the band, with its sign.

## Parameters

- `width` (`0` or more): Half the width of the band, in the unit of `u`.

## Tips

- To get the full range back, multiply by 1 / (1 − `width`) with a [[gain]], here 1.25.

## See also

- **Blocks:** [[threshold]], [[saturation]], [[relay]], [[absolute]]
