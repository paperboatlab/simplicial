Turn a hobby servo to an angle.

## Description

The Servo block turns a hobby servo to the angle that its input says, from 0 to 180 degrees. An angle outside of that counts as the nearer end. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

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

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[pwm_out]]
