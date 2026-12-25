---
help: ["simplicial.block.transfer-fn"]
---

# Transfer function

Model a linear system by its transfer function.

![The Transfer function block](transfer_fn-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `transfer_fn`

## Description

The Transfer function block gives the response of a linear system, from the coefficients of its transfer function:

$$
H(s) = \frac{Y(s)}{U(s)} = \frac{b_m s^m + \dots + b_1 s + b_0}{a_n s^n + \dots + a_1 s + a_0}
$$

`num` and `den` hold the coefficients, highest power first, with spaces or commas between them: $\frac{2}{0.5\,s + 1}$ is `2` over `0.5 1`. Write a `0` for a power that is missing, so $s^2 + 4$ is `1 0 4`. The numerator's degree can't be higher than the denominator's.

With `domain` at `z` the block is a digital filter, and each output follows from the inputs and outputs before it: $H(z) = \frac{0.1}{z - 0.9}$ is $y_k = 0.9\,y_{k-1} + 0.1\,u_{k-1}$. It takes a sample each clock step, or once every `sample_time`, and holds its output in between.

`realize` says how a system in `s` is computed. With `solver` it is integrated. With `tustin` it is turned into a digital filter by the bilinear transform, as you would do to run it on a controller.

The block starts at rest. With `start` at `steady` it starts as if its first input had always been there, so a filter on a temperature of 80 °C starts at 80 °C instead of climbing there from 0.

## Examples

### Speed up a motor

A small motor turns at 2 rad/s for each volt, with a time constant of 0.5 s. Its transfer function is $\frac{2}{0.5\,s + 1}$.

![[reference/blocks/continuous/transfer_fn-motor.psf]]

The voltage goes from 0 V to 12 V at 0.5 s. After one time constant the speed is 15.2 rad/s, 63 % of the 24 rad/s where it settles.

![[reference/blocks/continuous/transfer_fn-motor.csv]]

### Average the last four samples

With `domain` at `z`, four times 0.25 over `1 0 0 0` is the mean of the last four samples. `sample_time` is 0.1 s here.

![[reference/blocks/continuous/transfer_fn-average.psf]]

The measured value goes from 0 to 1 at 0.3 s, and the average follows in four steps:

![[reference/blocks/continuous/transfer_fn-average.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The input of the system. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | Its response. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `num` | text | `1` |  | Coefficients of the numerator, highest power first. |
| `den` | text | `1 1` |  | Coefficients of the denominator, highest power first. The first can't be 0. |
| `domain` | `s`, `z` | `s` |  | `s` for a continuous system, `z` for a sampled one. |
| `realize` | `solver`, `tustin` | `solver` |  | How a system in `s` is computed: integrated, or as a digital filter. |
| `sample_time` | number, `0` or more | `0` | s | Time between two samples, for `z` and `tustin`. `0` is every clock step. |
| `start` | `zero`, `steady` | `zero` |  | `zero` starts at rest, `steady` in the steady state of the first input. |
| `solver` | `auto`, `rk4`, `rk45`, `rk2`, `euler`, `discrete`, `cvode`, `ida` | `auto` |  | `auto` is the run's solver. Another one integrates this block alone, at the clock step. `discrete` does the same as `domain` at `z`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out. The run's solver integrates a number. A vector's elements are integrated once each clock step with their input held, which is less exact in a feedback loop. |
| Direct feedthrough | Yes, except where `den` has the higher degree, `start` is `zero`, and neither `tustin` nor a `sample_time` is set |
| Continuous states | As many as the degree of `den`; none in `z` or with `tustin` |

## See also

- **Topics:** [[tutorials/closed-loop-control|Tune a motor controller]], [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/continuous/zpk|Zero-pole-gain]], [[reference/blocks/continuous/state_space|State space]], [[reference/blocks/continuous/integrator|Integrator]], [[reference/blocks/continuous/pid|PID]]
