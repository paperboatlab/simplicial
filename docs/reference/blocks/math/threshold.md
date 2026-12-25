---
help: ["simplicial.block.threshold"]
---

# Threshold

Tell when a signal is above a level.

![The Threshold block](threshold-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `threshold`

## Description

The Threshold block gives 1 while its input is above `level`, and 0 at the level and below it.

A noisy signal near the level makes the output jump back and forth. A [[reference/blocks/discrete/relay|Relay]] avoids that, with one level to switch on and a lower one to switch off.

## Examples

### Switch a fan on

The temperature in a cabinet swings between 23 °C and 33 °C, once in 10 s. A fan runs above 30 °C.

![[reference/blocks/math/threshold-fan.psf]]

The fan runs from 0.7 s to 4.3 s:

![[reference/blocks/math/threshold-fan.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The signal. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | 1 above the level, else 0. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `level` | number | `0.5` | The level, in the unit of `u`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/discrete/relay|Relay]], [[reference/blocks/base/compare|Compare]], [[reference/blocks/math/signal_switch|Signal switch]], [[reference/blocks/base/in_range|In Range]]
