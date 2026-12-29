Read a voltage on a pin of the board.

## Description

The Analog input block reads the voltage on an analog pin and gives it as a number from 0, at 0 V, to 1, at the board's highest voltage. Which pins there are, the board says: pick it under **Runs on** in **Run settings**.

## Examples

### Show what a knob is turned to

1. Add an Analog input block and set `pin` to the pin of the knob's middle leg.
2. Wire `y` into a [[graph]].
3. Press {kbd}`Ctrl R` and turn the knob.

## Inputs

- `sim`: In a simulation, what the pin reads, from 0 to 1.

## Outputs

- `y`: The voltage, from 0 to 1.

## Parameters

- `pin`: The analog pin.

## Tips

- A [[gain]] after the block gives the number in your sensor's unit.

## See also

- **Blocks:** [[digital_in]], [[pwm_out]]
