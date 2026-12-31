Measure a distance with an ultrasonic sensor.

## Description

The Distance sensor block asks an HC-SR04 sensor on two pins how far away the nearest thing is. It gives 0 before the first answer. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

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

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[analog_in]]
