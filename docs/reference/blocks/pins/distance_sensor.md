---
help: ["simplicial.block.distance-sensor"]
---

# Distance sensor

Measure a distance with an ultrasonic sensor.

![The Distance sensor block](distance_sensor-light.svg)

**Toolkit:** [[reference/blocks/pins/index|pins]] · **Type:** `distance_sensor`

## Description

The Distance sensor block asks an HC-SR04 sensor on two pins how far away the nearest thing is. It gives 0 before the first answer. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

## Examples

### Light a lamp when something comes near

1. Add a Distance sensor block and set `trigger` and `echo` to the sensor's pins.
2. Add a [[reference/blocks/base/compare|Compare]] block that is true below 0.2, and a [[reference/blocks/pins/digital_out|Digital output]] after it.
3. Press {kbd}`Ctrl R` and hold a hand before the sensor.

## Ports

### Inputs

| Port | Type | Unit | Description |
| --- | --- | --- | --- |
| `sim` | signal | m | In a simulation, the distance, in m. |

### Outputs

| Port | Type | Unit | Description |
| --- | --- | --- | --- |
| `y` | signal | m | The distance, in m. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `trigger` | text | empty | The pin that asks. |
| `echo` | text | empty | The pin that answers. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[reference/blocks/pins/analog_in|Analog input]]
