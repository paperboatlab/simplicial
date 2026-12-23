# Sample times and solvers

A run advances a clock and computes every block at the times that block needs. Which times those are is its **sample time**, as in Simulink:

> [!note] Picture: simplicial-sample-times-and-solvers-colours
> **Shows:** the flow of this page with the sample time of every block shown.
> **State:** `digital-motor.psf` (beside this page); {menu}`View > Sample times` switched on.
> **Labels:** 1 a continuous block, 2 a block with a sample time of its own, 3 the list of the times
> **Crop:** the Flow panel.
> **Alt:** A flow whose blocks have colours for their sample times.
> **Caption:** Colours tell the blocks that run at 0.1 s from those the solver integrates.

- **Continuous**: Models, blocks with continuous states, sources of time such as Sine or Step, and simple blocks fed by any of them. The solver integrates their states and evaluates them at its own steps.
- **Discrete**: blocks with a state, clock, keys or randomness of their own, and objects that step themselves. They run at every clock step.
- **Discrete at its own rate**: a block with a `sample_time` above 0 runs at `sample_offset` + k × `sample_time` only, and holds its output between.
- **Constant**: a Number, a Matrix, and simple blocks fed only by constants.
- **Inherited**: a simple block takes its inputs' sample time.

A flow with only rates of its own steps from hit to hit, and each hit is a step of the run. The Console lists what runs at which time. A story's **until** ends a step where it turns positive, and the path leaves the story there.

This is why a loop through continuous blocks is as accurate as the solver's tolerances, while a digital controller sees only its samples. {menu}`View > Sample times` colours each block: continuous black, discrete red, constant magenta, own rates red, green, blue.

With nothing discrete, the solver chooses the run's steps, and a tighter tolerance draws a finer trace. With no continuous state, tolerances have nothing to control. A step flow's story runs for its **seconds** and its blocks are integrated only while a path is in it. A loop of blocks without a state in it fails the run, naming it. Steps end exactly at switching points, such as a Relay's, and at known jumps, such as a Step's.

## See also

- [[reference/run-settings]]
- [[guides/run/change-run-settings]]
