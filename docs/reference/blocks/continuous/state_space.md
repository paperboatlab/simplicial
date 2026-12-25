---
help: ["simplicial.block.state-space"]
---

# State space

Model a linear system by its matrices, with several inputs and outputs.

![The State space block](state_space-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `state_space`

## Description

The State space block holds a list of states $x$ and says how they change:

$$
\dot{x} = A\,x + B\,u, \qquad y = C\,x + D\,u
$$

With `domain` at `z` it takes one step each clock step: $x_{k+1} = A\,x_k + B\,u_k$.

For $n$ states, $m$ inputs and $p$ outputs, `A` is $n \times n$, `B` is $n \times m$, `C` is $p \times n$ and `D` is $p \times m$. Write a matrix row by row, with spaces between the values and `;` between the rows, as in `-2 0; 1 0`.

With one input, `u` is a number. With several it is a vector with a value for each, and a [[reference/blocks/base/mux|Mux]] in front makes it. `y` and `x` are vectors in any case, and a [[reference/blocks/base/demux|Demux]] behind takes them apart.

## Examples

### Follow a motor's speed and angle

A motor turns at 2 rad/s for each volt, with a time constant of 0.5 s. Its states are the speed $\omega$ and the angle $\varphi$:

$$
\dot{\omega} = -2\,\omega + 4\,v, \qquad \dot{\varphi} = \omega
$$

So `A` is `-2 0; 1 0` and `B` is `4; 0`. With `1 0; 0 1` for `C`, the output has both states.

![[reference/blocks/continuous/state_space-motor.psf]]

The voltage goes from 0 V to 12 V at 0.5 s. The speed settles at 24 rad/s. The angle goes on growing, to 72 rad at 4 s:

![[reference/blocks/continuous/state_space-motor.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The inputs, one value for each column of `B`: a number for one, a vector for several. Not connected, they are 0. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | numbers | The outputs, one value for each row of `C`. |
| `x` | numbers | The states, one value for each row of `A`. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `A` | matrix | `0` | How the states act on each other: $n \times n$. |
| `B` | matrix | `1` | How the inputs act on the states: $n \times m$. |
| `C` | matrix | `1` | How the outputs follow from the states: $p \times n$. |
| `D` | matrix | `0` | How the inputs reach the outputs directly: $p \times m$. `0` is all zeros. |
| `x0` | matrix | empty | The states at the start. Empty or `0` is all zeros. |
| `domain` | `s`, `z` | `s` | `s` for a continuous system, `z` for one step each clock step. |
| `solver` | `auto`, `rk4`, `rk45`, `rk2`, `euler`, `discrete`, `cvode`, `ida` | `auto` | `auto` is the run's solver. Another one integrates this block alone, at the clock step. `discrete` does the same as `domain` at `z`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes, except where `D` is all zeros |
| Signals | A number or a vector in, two vectors out |
| Continuous states | 1 for each row of `A`; none in `z` |

## See also

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[reference/blocks/continuous/transfer_fn|Transfer function]], [[reference/blocks/continuous/zpk|Zero-pole-gain]], [[reference/blocks/continuous/integrator|Integrator]], [[reference/blocks/base/mux|Mux]]
