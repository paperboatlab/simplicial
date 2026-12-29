---
help: ["simplicial.block.digital-out"]
---

# Digital output

Switch a light or a relay.

![The Digital output block](digital_out-light.svg)

**Toolkit:** [[reference/blocks/pins/index|pins]] · **Type:** `digital_out`

## Description

The Digital output block holds a pin high while its input is above 0.5, and low otherwise. Which pins there are, the board says: pick it under **Runs on** in **Run settings**.

## Examples

### Blink a light

1. Add a [[reference/blocks/signal/pulse|Pulse]] block with a `period` of 1.
2. Add a Digital output block, set `pin` to the light's pin, and wire the pulse into `u`.
3. Press {kbd}`Ctrl R`.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | On above 0.5. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `sim` | signal | In a simulation, what the pin is: 1 or 0. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `pin` | text | empty | The digital pin. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/pins/digital_in|Digital input]], [[reference/blocks/pins/pwm_out|PWM output]]
