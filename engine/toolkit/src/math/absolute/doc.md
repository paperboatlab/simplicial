Get the size of a number, without its sign.

## Description

The Absolute block gives $|u|$: a number below 0 comes out positive, any other as it is.

The output has a corner where `u` crosses 0. The solver ends a step there and starts the next one after the corner, so no step runs across it.

## Examples

### Measure how far a pendulum is from the middle

A pendulum swings 2 cm to either side, once in 2 s. Its distance from the middle has no sign.

![[absolute-pendulum.psf]]

The distance is 2 cm at both ends of the swing, and 0 each time the pendulum passes the middle:

![[absolute-pendulum.csv]]

## Inputs

- `u`: Any number.

## Outputs

- `y`: Its size, 0 or more.

## See also

- **Blocks:** [[threshold]], [[deadband]], [[hypot]], [[round]]
