# Discrete blocks

Blocks that work in samples, as a computer does, and a switch with two levels.

A digital controller reads its sensors, computes, sets its outputs, and waits for the next turn. These blocks work the same way: they take their input every `sample_time` seconds and hold their output in between. With `sample_time` at 0 they take it at every clock step.

The run makes a step at each sample. It comes at the right moment even where the solver would take a longer step.

[[zoh]] samples a signal, [[unit_delay]] gives the sample before, and [[discrete_integrator]] adds samples up. [[rate_transition]] joins two parts that run at different rates.

[[relay]] works without samples. It follows its input all the time, and switches on and off at two different levels.

## Related information

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]], [[tutorials/closed-loop-control|Closed-loop control]]
- **Blocks:** [[toolkit:continuous|Continuous blocks]], [[toolkit:math|Math blocks]]
