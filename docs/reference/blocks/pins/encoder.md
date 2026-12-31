---
help: ["simplicial.block.encoder"]
---

# Encoder

Read the angle and the speed of a shaft.

![The Encoder block](encoder-light.svg)

**Toolkit:** [[reference/blocks/pins/index|pins]] · **Type:** `encoder`

## Description

The Encoder block counts the pulses of a quadrature encoder on two pins and gives the shaft's angle since the start and its speed. Choose the board under **Runs on** in **Run settings** first: the block then offers its pins.

## Examples

### Watch a motor's speed

1. Add an Encoder block, set `a` and `b` to the encoder's two pins and `pulses` to its pulses for one turn.
2. Wire `speed` into a [[reference/blocks/board/graph|Graph]].
3. Press {kbd}`Ctrl R` and turn the shaft.

## Ports

### Inputs

| Port | Type | Unit | Description |
| --- | --- | --- | --- |
| `sim` | signal | rad/s | In a simulation, the shaft's speed, in rad/s. |

### Outputs

| Port | Type | Unit | Description |
| --- | --- | --- | --- |
| `angle` | signal | rad | How far the shaft has turned, in rad. |
| `speed` | signal | rad/s | How fast it turns, in rad/s. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `a` | text | empty | The encoder's first pin, one that can interrupt. |
| `b` | text | empty | Its second pin, any other digital pin. |
| `pulses` | number, from `1` to `65535` | `360` | Pulses for one turn of the shaft. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/run/run-on-a-board|Run a flow on an Arduino Uno]], [[guides/run/try-against-a-model|Try a flow against a model]]
- **Blocks:** [[reference/blocks/pins/pwm_out|PWM output]], [[reference/blocks/continuous/pid|PID]]
