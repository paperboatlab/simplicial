---
help: ["simplicial.block.pulse"]
---

# Pulse

Switch on for a part of each period.

![The Pulse block](pulse-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `pulse`

## Description

The Pulse block gives `amplitude` for the first part of each period, and 0 for the rest. `width` says how long that part is, in percent. The first period starts at `delay`, and before it the output is 0.

The solver ends a step at each edge, so a short pulse isn't missed.

## Examples

### Open a valve for a part of the time

A valve lets 2 l/s through. It opens every 2 s for a quarter of the time, first after 1 s: `amplitude` is 2, `period` 2, `width` 25 and `delay` 1.

![[reference/blocks/signal/pulse-valve.psf]]

Each time it is open for half a second and lets 1 l through. The [[reference/blocks/continuous/integrator|Integrator]] counts the litres, 4 after four times:

![[reference/blocks/signal/pulse-valve.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal | A time that replaces the run's. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | `amplitude` while the pulse is on, else 0. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `amplitude` | number | `1` |  | Output during a pulse. |
| `period` | number, more than `0` | `1` | s | Time from one pulse to the next. |
| `width` | number, from `0` to `100` | `50` | % | How long a pulse lasts. `0` is never on, `100` always. |
| `delay` | number | `0` | s | Time when the first pulse starts. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## Tips

- Pulses of different `width` control a heater or a motor that can only be on or off. The mean of the output is `amplitude` times the width.

## See also

- **Blocks:** [[reference/blocks/signal/square|Square]], [[reference/blocks/signal/step|Step]], [[reference/blocks/base/interval|Interval]], [[reference/blocks/discrete/relay|Relay]]
