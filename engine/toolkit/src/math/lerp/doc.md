Get a value between two others.

## Description

The Lerp block goes from `a` to `b` on a straight line, and `t` says how far:

$$
y = a + t\,(b - a)
$$

At a `t` of 0 the output is `a`, at 0.5 it is halfway, at 1 it is `b`. A `t` outside 0 to 1 goes on along the same line. Put a [[clamp]] before `t` to stop at the ends.

## Examples

### Warm up slowly

An oven goes from 20 °C to 60 °C in 2 s. A [[ramp]] counts the way from 0 to 1, and [[ease]] makes it start and end gently.

![[lerp-setpoint.psf]]

The temperature wanted is 26 °C after 0.5 s, 40 °C after 1 s, and stays at 60 °C from 2 s on.

![[lerp-setpoint.csv]]

## Inputs

- `a`: The value at a `t` of 0.
- `b`: The value at a `t` of 1.
- `t`: How far to go, usually from 0 to 1.

## Outputs

- `y`: The value in between.

## See also

- **Blocks:** [[ease]], [[map_range]], [[ramp]], [[clamp]]
