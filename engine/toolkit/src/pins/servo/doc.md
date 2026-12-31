Turn a hobby servo to an angle.

## Description

The Servo block turns a hobby servo to the angle that its input says, from 0 to 180 degrees. An angle outside of that counts as the nearer end. Which pins there are, the board says: pick it under **Runs on** in **Run settings**.

## Examples

### Point a servo with a knob

1. Add an [[analog_in]] block for the knob and a [[gain]] of 180 after it.
2. Add a Servo block, set `pin` to the servo's pin, and wire the gain into `u`.
3. Press {kbd}`Ctrl R` and turn the knob.

## Inputs

- `u`: The angle, in degrees.

## Outputs

- `sim`: In a simulation, the angle the servo is told.

## Parameters

- `pin`: The digital pin of the servo's signal wire.

## See also

- **Blocks:** [[pwm_out]]
