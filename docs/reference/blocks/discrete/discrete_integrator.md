---
help: ["simplicial.block.discrete-integrator"]
---

# Discrete integrator

Add up samples over time.

![The Discrete integrator block](discrete_integrator-light.svg)

**Toolkit:** [[reference/blocks/discrete/index|discrete]] · **Type:** `discrete_integrator`

## Description

The Discrete integrator block does in samples what an [[reference/blocks/continuous/integrator|Integrator]] does all the time: it turns a speed into a distance, or a flow into an amount. At each sample it adds its input times the time between two samples, $T$.

`method` says which input counts for the time between two samples:

| `method` | Input | Added at sample $k$ |
| --- | --- | --- |
| `forward` | At the start | $T\,u_{k-1}$ |
| `backward` | At the end | $T\,u_k$ |
| `trapezoid` | The mean of both | $T\,(u_{k-1} + u_k)/2$ |

With `lower` below `upper` the sum stays between these two. While `reset` is above 0.5, the output is `initial`, and the sum starts from there again.

## Examples

### Get a distance from a speed

A car gets faster by 2 m/s each second. The block takes its speed every 0.5 s and gives the distance.

![[reference/blocks/discrete/discrete_integrator-distance.psf]]

After 3 s the car has gone 9 m, and `trapezoid` gives exactly that. `forward` gives 7.5 m and `backward` 10.5 m:

![[reference/blocks/discrete/discrete_integrator-distance.csv]]

With a shorter `sample_time` the three come closer to each other.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The number to add up, for each second. |
| `reset` | signal | Above 0.5, the sum goes back to `initial`. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The sum. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `method` | `forward`, `backward`, `trapezoid` | `forward` |  | Which input counts between two samples. |
| `sample_time` | number, `0` or more | `0` | s | Time between two samples. `0` is every clock step. |
| `lower` | number | `0` |  | Lowest sum, used when it is below `upper`. |
| `upper` | number | `0` |  | Highest sum. Equal to `lower`, the sum isn't limited. |
| `initial` | number | `0` |  | The sum at the start and after a reset. |
| `sample_offset` | number, `0` or more | `0` | s | Time of the first sample, below `sample_time`. Until then the output is 0. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- In a feedback loop put a [[reference/blocks/discrete/unit_delay|Unit delay]] behind this block, with `forward` too. Without it the run stops with an error about an *algebraic loop*. A loop through a motor or another [[reference/blocks/continuous/transfer_fn|Transfer function]] doesn't need one.

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/continuous/integrator|Integrator]], [[reference/blocks/discrete/unit_delay|Unit delay]], [[reference/blocks/discrete/zoh|Zero-order hold]], [[reference/blocks/continuous/pid|PID]]
