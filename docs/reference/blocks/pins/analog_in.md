---
help: ["simplicial.block.analog-in"]
---

# Analog input

Read a voltage on a pin of the board.

![The Analog input block](analog_in-light.svg)

**Toolkit:** [[reference/blocks/pins/index|pins]] · **Type:** `analog_in`

## Description

The Analog input block reads the voltage on an analog pin and gives it as a number from 0, at 0 V, to 1, at the board's highest voltage. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

## Examples

### Show what a knob is turned to

1. Add an Analog input block and set `pin` to the pin of the knob's middle leg.
2. Wire `y` into a [[reference/blocks/board/graph|Graph]].
3. Press {kbd}`Ctrl R` and turn the knob.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `sim` | signal | In a simulation, what the pin reads, from 0 to 1. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The voltage, from 0 to 1. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `pin` | text | empty | The analog pin. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes |

## Tips

- A [[reference/blocks/math/gain|Gain]] after the block gives the number in your sensor's unit.

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[reference/blocks/pins/digital_in|Digital input]], [[reference/blocks/pins/pwm_out|PWM output]]
