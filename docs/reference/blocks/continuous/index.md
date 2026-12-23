# Continuous

The continuous blocks, as Simulink's Continuous library: `integrator` (an initial value, optional
`limit` between `lower` and `upper`, and a `reset` input whose rising edge puts it back to
its initial value), `derivative` (filtered, s / (tau s + 1)), `transfer_fn`, `zpk` (zeros,
poles and gain), `state_space`, `pid` and `transport_delay`. They are built in and come with
every catalog.

On the run's solver (`auto`, the default) their states are the run's: it integrates them with the
station's Models in one solver and evaluates what they read at its minor steps, so the tolerances
decide their accuracy. A `realize` of `tustin` (the Derivative's default) makes a block discrete
instead, at the clock step. `transport_delay` takes its input at the clock step and interpolates
between those times, so a delay shorter than the clock step acts as one clock step.

They were the control toolkit's (0.2.0) under the same types and params, so a flow saved with those
blocks runs on these. A toolkit that still defines one of these types is skipped for that type, and
the station's log says so.

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Derivative](derivative-light.svg) | [[reference/blocks/continuous/derivative\|Derivative]] | The rate of change of its input, filtered: s / (tau s + 1). |
| ![Integrator](integrator-light.svg) | [[reference/blocks/continuous/integrator\|Integrator]] | Accumulates its input over time: y' = u from its initial value. Limit holds it between lower and upper; a rising reset puts it back to its initial value. A feedback loop may pass through it. |
| ![PID](pid-light.svg) | [[reference/blocks/continuous/pid\|PID]] | Drives an error to zero: proportional, integral and derivative terms. n filters the derivative; u\_min \< u\_max limits the output, with anti-windup (clamp or back\_calc with kt). Equal limits: none. |
| ![State space](state_space-light.svg) | [[reference/blocks/continuous/state_space\|State space]] | A state-space model: x' = A x + B u and y = C x + D u for s, or x\[k+1\] = A x + B u and y = C x + D u for z. A is n x n, B n x m, C p x n, D p x m, and x0 is the initial state. |
| ![Transfer function](transfer_fn-light.svg) | [[reference/blocks/continuous/transfer_fn\|Transfer function]] | A transfer function H(s) or H(z) from its numerator and denominator coefficients (descending powers). s: integrated (controllable canonical form) or discretized by Tustin; z: direct form II transposed. |
| ![Transport delay](transport_delay-light.svg) | [[reference/blocks/continuous/transport_delay\|Transport delay]] | Its input delay seconds ago (y = u(t − delay)), its initial value until then. |
| ![Zero-pole-gain](zpk-light.svg) | [[reference/blocks/continuous/zpk\|Zero-pole-gain]] | A transfer function from its zeros, poles and gain: k Π(s − z) / Π(s − p). Roots like -1 or -2+3j. |

## Contents

```toctree
[[reference/blocks/continuous/derivative]]
[[reference/blocks/continuous/integrator]]
[[reference/blocks/continuous/pid]]
[[reference/blocks/continuous/state_space]]
[[reference/blocks/continuous/transfer_fn]]
[[reference/blocks/continuous/transport_delay]]
[[reference/blocks/continuous/zpk]]
```
