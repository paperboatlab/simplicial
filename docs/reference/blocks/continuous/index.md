# Continuous blocks

Systems that change all the time, such as motors, tanks and springs, and the controllers that drive them.

A continuous block holds a state, for example a speed or a level, and an equation says how fast it changes. The run's solver integrates the states of all these blocks together, so a loop through them is as accurate as the solver.

Write a system the way you know it. From its equations, use one [[reference/blocks/continuous/integrator|Integrator]] for each state. From a transfer function, use [[reference/blocks/continuous/transfer_fn|Transfer function]], or [[reference/blocks/continuous/zpk|Zero-pole-gain]] when you have its roots. [[reference/blocks/continuous/state_space|State space]] takes matrices, for several inputs and outputs at once.

[[reference/blocks/continuous/pid|PID]] is a whole controller in one block. [[reference/blocks/continuous/derivative|Derivative]] makes a speed from a position, and [[reference/blocks/continuous/transport_delay|Transport delay]] holds a signal back for a time. A filter or controller that works in samples, as a computer does, belongs to the [[reference/blocks/discrete/index|discrete blocks]].

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Derivative](derivative-light.svg) | [[reference/blocks/continuous/derivative\|Derivative]] | Get the rate of change of a signal. |
| ![Integrator](integrator-light.svg) | [[reference/blocks/continuous/integrator\|Integrator]] | Add up a signal over time. |
| ![PID](pid-light.svg) | [[reference/blocks/continuous/pid\|PID]] | Drive an error to zero with proportional, integral and derivative action. |
| ![State space](state_space-light.svg) | [[reference/blocks/continuous/state_space\|State space]] | Model a linear system by its matrices, with several inputs and outputs. |
| ![Transfer function](transfer_fn-light.svg) | [[reference/blocks/continuous/transfer_fn\|Transfer function]] | Model a linear system by its transfer function. |
| ![Transport delay](transport_delay-light.svg) | [[reference/blocks/continuous/transport_delay\|Transport delay]] | Hold a signal back for a fixed time. |
| ![Zero-pole-gain](zpk-light.svg) | [[reference/blocks/continuous/zpk\|Zero-pole-gain]] | Model a linear system by its zeros, poles and gain. |

## Related information

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]], [[tutorials/closed-loop-control|Closed-loop control]]
- **Reference:** [[reference/run-settings|Run settings]]

## Contents

### Blocks

```toctree
[[reference/blocks/continuous/derivative]]
[[reference/blocks/continuous/integrator]]
[[reference/blocks/continuous/pid]]
[[reference/blocks/continuous/state_space]]
[[reference/blocks/continuous/transfer_fn]]
[[reference/blocks/continuous/transport_delay]]
[[reference/blocks/continuous/zpk]]
```
