# Continuous blocks

Systems that change all the time, such as motors, tanks and springs, and the controllers that drive them.

A continuous block holds a state, for example a speed or a level, and an equation says how fast it changes. The run's solver integrates the states of all these blocks together, so a loop through them is as accurate as the solver.

Write a system the way you know it. From its equations, use one [[integrator]] for each state. From a transfer function, use [[transfer_fn]], or [[zpk]] when you have its roots. [[state_space]] takes matrices, for several inputs and outputs at once.

[[pid]] is a whole controller in one block. [[derivative]] makes a speed from a position, and [[transport_delay]] holds a signal back for a time. A filter or controller that works in samples, as a computer does, belongs to the [[toolkit:discrete|discrete blocks]].

## Related information

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]], [[tutorials/closed-loop-control|Closed-loop control]]
- **Reference:** [[reference/run-settings|Run settings]]
