---
help: ["simplicial.block.servo"]
---

# Servo

Turn a hobby servo to an angle.

![The Servo block](servo-light.svg)

**Toolkit:** [[reference/blocks/pins/index|pins]] · **Type:** `servo`

## Description

The Servo block turns a hobby servo to the angle that its input says, from 0 to 180 degrees. An angle outside of that counts as the nearer end. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

## Examples

### Point a servo with a knob

1. Add an [[reference/blocks/pins/analog_in|Analog input]] block for the knob and a [[reference/blocks/math/gain|Gain]] of 180 after it.
2. Add a Servo block, set `pin` to the servo's pin, and wire the gain into `u`.
3. Press {kbd}`Ctrl R` and turn the knob.

## Ports

### Inputs

| Port | Type | Unit | Description |
| --- | --- | --- | --- |
| `u` | signal | deg | The angle, in degrees. |

### Outputs

| Port | Type | Unit | Description |
| --- | --- | --- | --- |
| `sim` | signal | deg | In a simulation, the angle the servo is told. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `pin` | text | empty | The digital pin of the servo's signal wire. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[reference/blocks/pins/pwm_out|PWM output]]
