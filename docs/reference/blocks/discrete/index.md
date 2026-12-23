# Discrete blocks

Blocks that work in samples, as a computer does, and a switch with two levels.

A digital controller reads its sensors, computes, sets its outputs, and waits for the next turn. These blocks work the same way: they take their input every `sample_time` seconds and hold their output in between. With `sample_time` at 0 they take it at every clock step.

The run makes a step at each sample. It comes at the right moment even where the solver would take a longer step.

[[reference/blocks/discrete/zoh|Zero-order hold]] samples a signal, [[reference/blocks/discrete/unit_delay|Unit delay]] gives the sample before, and [[reference/blocks/discrete/discrete_integrator|Discrete integrator]] adds samples up. [[reference/blocks/discrete/rate_transition|Rate transition]] joins two parts that run at different rates.

[[reference/blocks/discrete/relay|Relay]] works without samples. It follows its input all the time, and switches on and off at two different levels.

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Discrete integrator](discrete_integrator-light.svg) | [[reference/blocks/discrete/discrete_integrator\|Discrete integrator]] | Add up samples over time. |
| ![Rate transition](rate_transition-light.svg) | [[reference/blocks/discrete/rate_transition\|Rate transition]] | Hand a signal on to a part that works at another rate. |
| ![Relay](relay-light.svg) | [[reference/blocks/discrete/relay\|Relay]] | Switch on at one level and off at another. |
| ![Unit delay](unit_delay-light.svg) | [[reference/blocks/discrete/unit_delay\|Unit delay]] | Give the sample before. |
| ![Zero-order hold](zoh-light.svg) | [[reference/blocks/discrete/zoh\|Zero-order hold]] | Take samples of a signal and hold each until the next. |

## Related information

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]], [[tutorials/closed-loop-control|Closed-loop control]]
- **Blocks:** [[reference/blocks/continuous/index|Continuous blocks]], [[reference/blocks/math/index|Math blocks]]

## Contents

### Blocks

```toctree
[[reference/blocks/discrete/discrete_integrator]]
[[reference/blocks/discrete/rate_transition]]
[[reference/blocks/discrete/relay]]
[[reference/blocks/discrete/unit_delay]]
[[reference/blocks/discrete/zoh]]
```
