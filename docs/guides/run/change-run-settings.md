# Change the run settings

The run settings say how long a run lasts, how large its steps are, and which *solver* computes the blocks that change all the time, such as a motor or a tank. The defaults suit most flows: ten seconds, steps of 0.01 s, and a Runge–Kutta method of fourth order. Change them when a run should be longer, more exact or faster.

Choose {menu}`Run > Run settings…`, or press the solver's name in the run controls.

> [!note] Picture: simplicial-change-run-settings-dialog
> **Shows:** the Run settings with the solver RK45 chosen, so that its tolerances show.
> **State:** `motor-speed.psf` (beside [[getting-started]]); {menu}`Run > Run settings…` open; the solver RK45 chosen; nothing else changed.
> **Labels:** 1 Time, 2 Output, 3 Solver, 4 Reset to the station's
> **Place:** here. Also in reference/interface.md, section *Run settings*, with the same caption.
> **Crop:** the dialog.
> **Alt:** The Run settings with the sections Time, Output and Solver.
> **Caption:** The solver decides which rows stand below it: RK45 takes tolerances, RK4 a number of sub-steps.

A change counts from the next run on; only the speed also changes a run that is going on. The flow keeps your settings in its file. **Reset to the station's** takes all of them back.

## Set the length and the clock step

**Length** is the time a run covers. The key **∞** beside it makes a run that goes on until you stop it.

**Clock step** is the time between two ticks of the run's clock. At each tick the blocks compute and the Scope takes a sample, so ten seconds at 0.01 s give 1001 points. A larger step is faster and gives a coarser curve. A controller or a filter that works with samples also behaves differently when the step changes, so give it the step it will have in reality.

## Choose a solver

Between two ticks the solver follows the blocks that change all the time. How exactly it does so depends on the method:

| Solver | When to take it |
| --- | --- |
| **RK4** | For nearly everything. It takes fixed steps and is exact for its cost |
| **RK45** | When you would rather give an accuracy than a step. It takes long steps where little happens and short ones where much does |
| **CVODE**, **IDA** | When a flow has very fast and very slow parts, and RK45 takes too long. Such a system is called *stiff* |
| **RK2**, **Euler** | To compare with a program that uses them, for example on a microcontroller |
| **Discrete** | When nothing in the flow changes between two ticks. A flow with an Integrator or a motor in it is refused |

The motor of Getting started shows the difference. Its speed should peak at 101.73 rad/s. RK4 finds this with 1000 steps, and RK45 with 86. Euler with a clock step of 0.05 s gives 104.24.

For RK45, CVODE and IDA, **Relative tolerance** and **Absolute tolerance** set the accuracy: a smaller number is more exact and takes longer. For RK4, RK2 and Euler, **Sub-steps** divides each clock step for the solver only. With 10 sub-steps and a clock step of 0.01 s it integrates in steps of 0.001 s, while the other blocks keep theirs.

## Draw a smoother curve

RK45's few steps are exact, but a curve through 87 points has corners. **Refine** computes more points inside each step: with `4`, the Scope gets 345 of them. **Output step** gives points at even times instead, for example every 0.1 s, which is handy when the numbers go to a table. Both change what is drawn and saved, and neither changes what is computed.

![[guides/run/smoother.csv]]

*The motor speeds up: the curve through RK45's own points, and with **Refine** at 4.*

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *Give a length above 0 s, or ∞ to run until cancelled* | A run needs a length. For one without an end, press **∞**. |
| *the run's solver "discrete" doesn't integrate it* | The block that the message names integrates its input, and **Discrete** doesn't. Take another solver. |
| *More than 10 million clock steps*, or *output points* | The length is too large for the step. Shorten the run or enlarge the step. |
| *The system is too stiff, or the tolerance too tight* | RK45 needs too many steps. Take CVODE, or a larger tolerance. |
| The solver and its options are grey | In the last run no block changed between two ticks, so the solver had nothing to do. Only the clock step counts. |
| **Max step** has no effect | Some block computes at every tick, and the solver stops there anyway. Give a value below the clock step. |

## See also

- **Concepts:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]]
- **Reference:** [[reference/run-settings|Run settings]]
