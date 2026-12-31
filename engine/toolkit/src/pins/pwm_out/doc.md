Drive a motor driver, a heater or a light by a share of the time.

## Description

The PWM output block switches a pin on and off fast: it is on for the share of the time that the input says, from 0, never, to 1, always. An input outside of that counts as the nearer end. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

## Examples

### Dim a light with a knob

1. Add an [[analog_in]] block for the knob.
2. Add a PWM output block, set `pin` to the light's pin, and wire the knob into `u`.
3. Press {kbd}`Ctrl R` and turn the knob.

## Inputs

- `u`: The share of the time, from 0 to 1.

## Outputs

- `sim`: In a simulation, the share that goes out, for a model of what the pin drives.

## Parameters

- `pin`: A pin with PWM.

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[digital_out]], [[servo]]
