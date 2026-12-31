# Change the run settings

The run settings say how long a run lasts, how large its steps are, and which *solver* computes the blocks that change all the time, such as a motor or a tank. The defaults suit most flows: ten seconds, steps of 0.01 s, and a Runge–Kutta method of fourth order. Change them when a run should be longer, more exact or faster.

Choose {menu}`Run > Run settings…`, or press the solver's name in the run controls.

![The Run settings with the sections Time, Output and Solver.](../../shots/simplicial-change-run-settings-dialog-light.webp)

*The solver decides which rows stand below it: RK45 takes tolerances, RK4 a number of sub-steps.*

A change counts from the next run on; only the speed also changes a run that is going on. The flow keeps your settings in its file. **Reset to the station's** (4) takes all of them back.

With the package of a board installed, a section **Target** stands above these, for [[guides/run/run-on-a-board|running the flow on the board]] or on an [[guides/run/run-on-a-board#run-on-an-emulated-board|emulated one]].

## Set the length and the clock step

**Length**, under **Time** (1), is the time a run covers. The key **∞** beside it makes a run that goes on until you stop it.

**Clock step** is the time between two ticks of the run's clock. At each tick the blocks compute and the Scope takes a sample, so ten seconds at 0.01 s give 1001 points. A larger step is faster and gives a coarser curve. A controller or a filter that works with samples also behaves differently when the step changes, so give it the step it will have in reality.

## Choose a solver

Between two ticks the solver follows the blocks that change all the time. A run has one solver for every block and station object. How exactly it follows them depends on the method that you choose under **Solver** (3):

| Solver | When to take it |
| --- | --- |
| **RK4** | For nearly everything. It takes fixed steps and is exact for its cost |
| **RK45** | When you would rather give an accuracy than a step. It takes long steps where little happens and short ones where much does |
| **CVODE**, **IDA** | When a flow has very fast and very slow parts, and RK45 takes too long. Such a system is called *stiff* |
| **RK2**, **Euler** | To compare with a program that uses them, for example on a microcontroller |
| **Discrete** | When nothing in the flow changes between two ticks. A flow with an Integrator or a motor in it is refused |

The motor of Getting started shows the difference. Its speed should peak at 101.73 rad/s. RK4 finds this with 1000 steps, and RK45 with 86. Euler with a clock step of 0.05 s gives 104.24.

For RK45, CVODE and IDA, **Relative tolerance** and **Absolute tolerance** set the accuracy: a smaller number is more exact and takes longer. For RK4, RK2 and Euler, **Sub-steps** divides each clock step for the solver only. With 10 sub-steps and a clock step of 0.01 s it integrates in steps of 0.001 s, while the other blocks keep theirs.

## Flows and stations that choose a solver

Only the run settings choose a solver. Derivative, Integrator, State space, Transfer function and Zero-pole-gain have no `solver` setting, and Derivative, Transfer function and Zero-pole-gain have no `realize` or `start`. In `s` the run's solver integrates these blocks, in `z` they take a sample every `sample_time`, and all start at rest, the Derivative from its first input.

A flow that was saved with one of these settings opens and runs, and a notification says once what it had. For two blocks it reads *2 blocks may compute otherwise now*, with *Integrator (int) had solver = euler; Transfer function (tf) had realize = z, sample_time = 0.1.* Run the flow, look at what those blocks give, and save it. The saved flow is without the settings.

Two blocks can compute differently and get no notification, so look at them too:

- A Derivative that was saved with none of the three settings. The run's solver integrates it.
- A Transfer function or Zero-pole-gain in `s` that is only a gain. It takes no samples, also with a `sample_time`.

A station's object can't choose a solver either. It can say that it works in steps, `discrete`, and nothing else. The run of a station that names a solver, `auto` too, fails with *the run's solver integrates it now: delete the word "rk4"*. Delete the word in the code and build the station again. C++ code that calls `set_solver()` or `solve::param()` doesn't compile: take the call out.

## Draw a smoother curve

RK45's few steps are exact, but a curve through 87 points has corners. **Refine**, under **Output** (2), computes more points inside each step: with `4`, the Scope gets 345 of them. **Output step** gives points at even times instead, for example every 0.1 s, which is handy when the numbers go to a table. Both change what is drawn and saved, and neither changes what is computed.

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
