---
help: ["simplicial.block.digital-in"]
---

# Digital input

Read a button or a switch.

![The Digital input block](digital_in-light.svg)

**Toolkit:** [[reference/blocks/pins/index|pins]] · **Type:** `digital_in`

## Description

The Digital input block gives 1 while a button or a switch on a pin is on, and 0 while it is off. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

## Examples

### Light a lamp while a button is pressed

1. Add a Digital input block and set `pin` to the button's pin. Wire the button's other leg to ground.
2. Add a [[reference/blocks/pins/digital_out|Digital output]] block, set `pin` to the lamp's pin, and wire `y` into its `u`.
3. Press {kbd}`Ctrl R` and press the button.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `sim` | signal | In a simulation, the switch: on above 0.5. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | 1 while on, else 0. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `pin` | text | empty | The digital pin. |
| `pull_up` | on, off | on | On, the board holds the pin high, and a switch to ground gives 1 while it is closed. Off, the block gives 1 while the pin is high. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[reference/blocks/pins/digital_out|Digital output]], [[reference/blocks/pins/analog_in|Analog input]]
