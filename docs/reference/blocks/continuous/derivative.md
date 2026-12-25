---
help: ["simplicial.block.derivative"]
---

# Derivative

Get the rate of change of a signal.

![The Derivative block](derivative-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `derivative`

## Description

The Derivative block gives the slope of its input, smoothed by a filter with the time constant `tau`:

$$
\frac{Y(s)}{U(s)} = \frac{s}{\tau s + 1}
$$

An exact derivative would turn every small jump of a measurement into a spike. The filter takes about the time `tau` to follow a change: a short one follows faster, a long one lets less noise through.

With `realize` at `tustin` the block works in samples: it takes its input at each clock step, or once every `sample_time`, and holds its output in between. With `solver` the run's solver integrates the filter between the clock steps too.

## Examples

### Measure a motor's speed from its angle

An encoder gives the angle of a motor. The Derivative block makes the speed from it, with a `tau` of 0.1 s.

![[reference/blocks/continuous/derivative-speed.psf]]

The motor gets 12 V at 0.5 s and settles at 24 rad/s. At 1 s it turns at 15.2 rad/s, and the block gives 13.0 rad/s: it is about 0.1 s behind. With a `tau` of 0.5 s it is much further behind:

![[reference/blocks/continuous/derivative-speed.csv]]

With a `tau` of 0.01 s the block gives 15.0 rad/s at 1 s, almost the motor's own speed.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The signal. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | Its rate of change, in units of `u` for each second. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `tau` | number, more than `0` | `0.01` | s | Time constant of the filter. Shorter follows faster and lets more noise through. |
| `realize` | `solver`, `tustin` | `tustin` |  | `tustin` works in samples, `solver` lets the solver integrate the filter. |
| `sample_time` | number, `0` or more | `0` | s | Time between two samples with `tustin`. `0` is every clock step. |
| `start` | `zero`, `steady` | `zero` |  | `zero` starts from an input of 0, `steady` from the first input. |
| `solver` | `auto`, `rk4`, `rk45`, `rk2`, `euler`, `discrete`, `cvode`, `ida` | `auto` |  | With `realize` at `solver`: `auto` is the run's solver. Don't choose `discrete`: the output is wrong with it. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
| Continuous states | None with `tustin`, 1 with `solver` |

## Tips

- A signal that doesn't start at 0 gives a spike in the first moment. Set `start` to `steady` to avoid it.
- Where the signal comes out of an [[reference/blocks/continuous/integrator|Integrator]], take the Integrator's input: it is the exact derivative, without a filter.

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/continuous/integrator|Integrator]], [[reference/blocks/continuous/transfer_fn|Transfer function]], [[reference/blocks/continuous/pid|PID]], [[reference/blocks/discrete/unit_delay|Unit delay]]
