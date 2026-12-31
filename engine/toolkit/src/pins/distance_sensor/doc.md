Measure a distance with an ultrasonic sensor.

## Description

The Distance sensor block asks an HC-SR04 sensor on two pins how far away the nearest thing is. It gives 0 before the first answer. Which pins there are, the board says: pick it under **Runs on** in **Run settings**.

## Examples

### Light a lamp when something comes near

1. Add a Distance sensor block and set `trigger` and `echo` to the sensor's pins.
2. Add a [[compare]] block that is true below 0.2, and a [[digital_out]] after it.
3. Press {kbd}`Ctrl R` and hold a hand before the sensor.

## Inputs

- `sim`: In a simulation, the distance, in m.

## Outputs

- `y`: The distance, in m.

## Parameters

- `trigger`: The pin that asks.
- `echo`: The pin that answers.

## See also

- **Blocks:** [[analog_in]]
