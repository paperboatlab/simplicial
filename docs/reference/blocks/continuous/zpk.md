---
help: ["simplicial.block.zpk"]
---

# Zero-pole-gain

Model a linear system by its zeros, poles and gain.

![The Zero-pole-gain block](zpk-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `zpk`

## Description

The Zero-pole-gain block is a transfer function written by its roots:

$$
H(s) = k\,\frac{(s - z_1)(s - z_2)\cdots}{(s - p_1)(s - p_2)\cdots}
$$

The poles tell how the system behaves. One at `-2` dies out with a time constant of 1/2 s. A pair at `-1+3j` and `-1-3j` swings at 3 rad/s and dies out with a time constant of 1 s. One with a positive real part grows without end.

Write the roots with spaces or commas between them. Complex roots come in pairs, one with `+` and one with `-`. A system can't have more zeros than poles.

`gain` is the factor $k$. Where the output settles follows from it and the roots: a pole at `-2` with a `gain` of 4 settles at $4/2 = 2$ times its input.

With `domain` at `z` the roots are those of a digital filter. It is stable when every pole has a magnitude below 1.

## Examples

### Push a platform on springs

A platform swings at 3 rad/s and comes to rest with a time constant of 1 s, so its poles are `-1+3j` and `-1-3j`. A `gain` of 10 makes it settle at its input, because $1^2 + 3^2 = 10$.

![[reference/blocks/continuous/zpk-spring.psf]]

The push comes at 0.5 s. The platform swings to 1.35 one second later and settles at 1.

![[reference/blocks/continuous/zpk-spring.csv]]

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
| `zeros` | text | empty |  | Roots of the numerator. Empty for a system without zeros. |
| `poles` | text | `-1` |  | Roots of the denominator, such as `-2` or `-1+3j -1-3j`. |
| `gain` | number | `1` |  | The factor $k$ in front of the roots. |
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
| Direct feedthrough | Yes, except where there are more poles than zeros, `start` is `zero`, and neither `tustin` nor a `sample_time` is set |
| Continuous states | 1 for each pole; none in `z` or with `tustin` |

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/continuous/transfer_fn|Transfer function]], [[reference/blocks/continuous/state_space|State space]], [[reference/blocks/continuous/pid|PID]]
