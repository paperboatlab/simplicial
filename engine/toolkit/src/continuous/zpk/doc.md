Model a linear system by its zeros, poles and gain.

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

![[zpk-spring.psf]]

The push comes at 0.5 s. The platform swings to 1.35 one second later and settles at 1.

![[zpk-spring.csv]]

## Inputs

- `u`: The input of the system.

## Outputs

- `y`: Its response.

## Parameters

- `zeros`: Roots of the numerator. Empty for a system without zeros.
- `poles`: Roots of the denominator, such as `-2` or `-1+3j -1-3j`.
- `gain`: The factor $k$ in front of the roots.
- `domain`: `s` for a continuous system, `z` for a sampled one.
- `realize`: How a system in `s` is computed: integrated, or as a digital filter.
- `sample_time` (`0` or more): Time between two samples, for `z` and `tustin`. `0` is every clock step.
- `start`: `zero` starts at rest, `steady` in the steady state of the first input.
- `solver`: `auto` is the run's solver. Another one integrates this block alone, at the clock step. `discrete` does the same as `domain` at `z`.

## Block characteristics

- Signals: The run's solver integrates a number. A vector's elements are integrated once each clock step with their input held, which is less exact in a feedback loop.
- Direct feedthrough: except where there are more poles than zeros, `start` is `zero`, and neither `tustin` nor a `sample_time` is set
- Continuous states: 1 for each pole; none in `z` or with `tustin`

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Blocks:** [[transfer_fn]], [[state_space]], [[pid]]
