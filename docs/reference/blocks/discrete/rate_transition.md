---
help: ["simplicial.block.rate-transition"]
---

# Rate transition

Hand a signal on to a part that works at another rate.

![The Rate transition block](rate_transition-light.svg)

**Toolkit:** [[reference/blocks/discrete/index|discrete]] · **Type:** `rate_transition`

## Description

The Rate transition block stands between two parts of a flow, such as a fast controller and a slow one. It takes its input every `sample_time` seconds and holds it in between.

With `mode` at `hold` it gives the value it has just taken, as a [[reference/blocks/discrete/zoh|Zero-order hold]] does. With `delay` it gives the one before. The slower part then gets a value that is one sample old, as from a computer that hands its result over when its turn is up. In this mode the output doesn't depend on the input of the same moment, so a loop may pass through the block.

## Examples

### Hand a temperature over twice a second

A temperature starts at 10 °C and rises by 2 °C each second. The block works with `delay` and a `sample_time` of 0.5 s.

![[reference/blocks/discrete/rate_transition-slow.psf]]

With `hold` the output takes the temperature at each sample. With `delay` it is one sample behind, and begins with `initial`, 10 °C here:

![[reference/blocks/discrete/rate_transition-slow.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The signal from the first part. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The signal for the second part. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `mode` | `hold`, `delay` | `hold` |  | Whether the output is the newest sample or the one before. |
| `initial` | number | `0` |  | The output until there is a sample to give: with `delay` until the second one, with `hold` until the first. |
| `sample_time` | number, `0` or more | `0.1` | s | Time between two samples. `0` is every clock step. |
| `sample_offset` | number, `0` or more | `0` | s | Time of the first sample. Until then the output is `initial`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes, except with `mode` at `delay` |

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/discrete/zoh|Zero-order hold]], [[reference/blocks/discrete/unit_delay|Unit delay]], [[reference/blocks/discrete/discrete_integrator|Discrete integrator]]
