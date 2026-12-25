---
help: ["simplicial.block.unit-delay"]
---

# Unit delay

Give the sample before.

![The Unit delay block](unit_delay-light.svg)

**Toolkit:** [[reference/blocks/discrete/index|discrete]] · **Type:** `unit_delay`

## Description

The Unit delay block takes its input at each sample and gives it at the next one:

$$
y_k = u_{k-1}
$$

It takes a sample every `sample_time` seconds. With `sample_time` at 0 it takes one at every clock step. The first output is `initial`. Any value goes through: a number, a vector, a text.

The output doesn't depend on the input of the same moment. A loop of blocks that work in samples needs such a block, because a value that depends on itself can't be computed.

## Examples

### Count up

A count is the count before, plus 1. `before` keeps it for a second, and the [[reference/blocks/math/sum|Sum]] adds 1.

![[reference/blocks/discrete/unit_delay-counter.psf]]

The count starts at 1 and grows each second. `before` has the same values one second later:

![[reference/blocks/discrete/unit_delay-counter.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | any | The value. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | any | The value of the sample before. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `initial` | number | `0` |  | The first output, before there is a sample. |
| `sample_time` | number, `0` or more | `0` | s | Time between two samples. `0` is every clock step. |
| `sample_offset` | number, `0` or more | `0` | s | Time of the first sample, below `sample_time`. Until then the output is 0. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | No: a feedback loop may pass through the block |

## Tips

- The input minus the output, divided by the sample time, is how fast a signal changes. [[reference/blocks/continuous/derivative|Derivative]] does that with a filter against noise.

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/continuous/transport_delay|Transport delay]], [[reference/blocks/discrete/zoh|Zero-order hold]], [[reference/blocks/discrete/discrete_integrator|Discrete integrator]], [[reference/blocks/continuous/derivative|Derivative]]
