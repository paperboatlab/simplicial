Switch a light or a relay.

## Description

The Digital output block holds a pin high while its input is above 0.5, and low otherwise. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

## Examples

### Blink a light

1. Add a [[pulse]] block with a `period` of 1.
2. Add a Digital output block, set `pin` to the light's pin, and wire the pulse into `u`.
3. Press {kbd}`Ctrl R`.

## Inputs

- `u`: On above 0.5.

## Outputs

- `sim`: In a simulation, what the pin is: 1 or 0.

## Parameters

- `pin`: The digital pin.

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[digital_in]], [[pwm_out]]
