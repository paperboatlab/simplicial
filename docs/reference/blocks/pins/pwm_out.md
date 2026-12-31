---
help: ["simplicial.block.pwm-out"]
---

# PWM output

Drive a motor driver, a heater or a light by a share of the time.

![The PWM output block](pwm_out-light.svg)

**Toolkit:** [[reference/blocks/pins/index|pins]] · **Type:** `pwm_out`

## Description

The PWM output block switches a pin on and off fast: it is on for the share of the time that the input says, from 0, never, to 1, always. An input outside of that counts as the nearer end. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

## Examples

### Dim a light with a knob

1. Add an [[reference/blocks/pins/analog_in|Analog input]] block for the knob.
2. Add a PWM output block, set `pin` to the light's pin, and wire the knob into `u`.
3. Press {kbd}`Ctrl R` and turn the knob.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The share of the time, from 0 to 1. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `sim` | signal | In a simulation, the share that goes out, for a model of what the pin drives. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `pin` | text | empty | A pin with PWM. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[reference/blocks/pins/digital_out|Digital output]], [[reference/blocks/pins/servo|Servo]]
