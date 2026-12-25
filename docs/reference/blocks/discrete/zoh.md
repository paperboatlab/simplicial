---
help: ["simplicial.block.zoh"]
---

# Zero-order hold

Take samples of a signal and hold each until the next.

![The Zero-order hold block](zoh-light.svg)

**Toolkit:** [[reference/blocks/discrete/index|discrete]] · **Type:** `zoh`

## Description

The Zero-order hold block reads its input every `sample_time` seconds and keeps that value until it reads again. This is how a digital controller sees a sensor, and how its output reaches a motor.

A long `sample_time` makes a control loop slow to react, and a loop that was calm can start to swing. Put this block into a loop to see how many samples a second a controller needs.

## Examples

### See what a controller sees

A sensor's signal swings once in 2 s. A controller reads it every 0.2 s.

![[reference/blocks/discrete/zoh-controller.psf]]

The controller works with steps. At 0.3 s it still has the value from 0.2 s, 0.59, while the signal is at 0.81.

![[reference/blocks/discrete/zoh-controller.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The signal. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | Its last sample. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `sample_time` | number, more than `0` | `0.1` | s | Time between two samples. |
| `sample_offset` | number, `0` or more | `0` | s | Time of the first sample, below `sample_time`. Until then the output is 0. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/discrete/rate_transition|Rate transition]], [[reference/blocks/discrete/unit_delay|Unit delay]], [[reference/blocks/continuous/transport_delay|Transport delay]], [[reference/blocks/continuous/pid|PID]]
