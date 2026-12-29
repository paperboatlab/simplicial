Switch a light or a relay.

## Description

The Digital output block holds a pin high while its input is above 0.5, and low otherwise. Which pins there are, the board says: pick it under **Runs on** in **Run settings**.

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

- **Blocks:** [[digital_in]], [[pwm_out]]
