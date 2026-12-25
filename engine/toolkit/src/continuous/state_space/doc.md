Model a linear system by its matrices, with several inputs and outputs.

## Description

The State space block holds a list of states $x$ and says how they change:

$$
\dot{x} = A\,x + B\,u, \qquad y = C\,x + D\,u
$$

With `domain` at `z` it takes one step each clock step: $x_{k+1} = A\,x_k + B\,u_k$.

For $n$ states, $m$ inputs and $p$ outputs, `A` is $n \times n$, `B` is $n \times m$, `C` is $p \times n$ and `D` is $p \times m$. Write a matrix row by row, with spaces between the values and `;` between the rows, as in `-2 0; 1 0`.

With one input, `u` is a number. With several it is a vector with a value for each, and a [[mux]] in front makes it. `y` and `x` are vectors in any case, and a [[demux]] behind takes them apart.

## Examples

### Follow a motor's speed and angle

A motor turns at 2 rad/s for each volt, with a time constant of 0.5 s. Its states are the speed $\omega$ and the angle $\varphi$:

$$
\dot{\omega} = -2\,\omega + 4\,v, \qquad \dot{\varphi} = \omega
$$

So `A` is `-2 0; 1 0` and `B` is `4; 0`. With `1 0; 0 1` for `C`, the output has both states.

![[state_space-motor.psf]]

The voltage goes from 0 V to 12 V at 0.5 s. The speed settles at 24 rad/s. The angle goes on growing, to 72 rad at 4 s:

![[state_space-motor.csv]]

## Inputs

- `u`: The inputs, one value for each column of `B`: a number for one, a vector for several. Not connected, they are 0.

## Outputs

- `y`: The outputs, one value for each row of `C`.
- `x`: The states, one value for each row of `A`.

## Parameters

- `A`: How the states act on each other: $n \times n$.
- `B`: How the inputs act on the states: $n \times m$.
- `C`: How the outputs follow from the states: $p \times n$.
- `D`: How the inputs reach the outputs directly: $p \times m$. `0` is all zeros.
- `x0`: The states at the start. Empty or `0` is all zeros.
- `domain`: `s` for a continuous system, `z` for one step each clock step.
- `solver`: `auto` is the run's solver. Another one integrates this block alone, at the clock step. `discrete` does the same as `domain` at `z`.

## Block characteristics

- Signals: A number or a vector in, two vectors out
- Direct feedthrough: except where `D` is all zeros
- Continuous states: 1 for each row of `A`; none in `z`

## See also

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[transfer_fn]], [[zpk]], [[integrator]], [[mux]]
