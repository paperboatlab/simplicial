Jump from 0 to a value at a time.

## Description

The Step block gives 0, and `value` from the time `at` on. It is the usual way to try a system: switch something on, and see how fast the rest follows and whether it goes too far.

The solver ends a step at `at`, so the jump comes at that moment and not a step later.

## Examples

### Switch a motor on

A motor gets 12 V at 0.5 s. It makes 2 rad/s for each volt, with a time constant of 0.5 s.

![[step-motor.psf]]

The motor turns at 15.2 rad/s half a second later and comes close to 24 rad/s:

![[step-motor.csv]]

## Inputs

- `t`: A time that replaces the run's.

## Outputs

- `y`: 0 before the jump, `value` after it.

## Parameters

- `at`: Time of the jump, in seconds.
- `value`: Output from then on.

## Tips

- To jump from one value to another, add a [[constant]] with a [[sum]].

## See also

- **Topics:** [[tutorials/closed-loop-control|Tune a motor controller]]
- **Blocks:** [[ramp]], [[pulse]], [[constant]], [[transfer_fn]]
