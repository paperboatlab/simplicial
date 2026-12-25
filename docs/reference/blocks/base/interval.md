---
help: ["simplicial.block.interval"]
---

# Interval

Give a short pulse again and again.

![The Interval block](interval-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `interval`

## Description

The Interval block gives 1 for one clock step each time `interval` milliseconds have passed, and 0 in between. Use it to do something regularly: count, sample a value, start a path in a step flow.

The first pulse comes one interval after the start. `start` and `stop` turn the block on and off. With nothing connected to them, it runs from the beginning.

For pulses with a length of their own, use [[reference/blocks/signal/pulse|Pulse]].

## Examples

### Count twice a second

Each pulse adds 1 to the count. The Unit delay hands the last count back to the Sum. At 2.2 s the job is finished, and `stop` ends the pulses.

![[reference/blocks/base/interval-count.psf]]

![[reference/blocks/base/interval-count.csv]]

The count goes up at 0.5, 1, 1.5 and 2 s, and stays at 4.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `start` | signal | Starts the pulses when it rises above 0. Connected, the block waits for it. |
| `stop` | signal | Stops the pulses while it is above 0. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | 1 for one clock step at each pulse, else 0. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `interval` | number, `1` or more | `1000` | ms | Time between two pulses. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/signal/pulse|Pulse]], [[reference/blocks/base/timeout|Timeout]], [[reference/blocks/discrete/unit_delay|Unit delay]], [[reference/blocks/step/signal_step|Signal → Step]]
