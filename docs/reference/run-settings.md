# Run settings

{menu}`Run > Run settings…` sets how the next run goes. Each row shows the value that counts, and behind it the one of the station when the two differ. The last column here is the name of the setting in the flow file and in the files of a station.

[[guides/run/change-run-settings|Change the run settings]] says when to use which. A station whose flows are computed [[reference/station-files|once instead of along a time]] has only the section **Solver**.

## Target

This section is there when a board package is installed, such as [[guides/run/run-on-a-board|arduino]], or when the flow names a board.

| Setting | Values | At first | Name in a file |
| --- | --- | --- | --- |
| **Runs on** | **This computer**, a board, or its emulated one | This computer | `on`, such as `arduino/uno-r3`, and `emulated`, `true`, for the emulated one |
| **Port** | **Automatic**, or one of the ports with something plugged in. Not there for an emulated board | Automatic | `port` |

On a board, emulated or real, the run goes in real time with fixed steps, so **Speed** and the solvers with steps that vary are grey. **Clock step** is a whole number of milliseconds there, from 1 ms to 60 s. The section **Output** is gone, as the board sends what it measures once in each step.

What is behind the pins, the model of the station or the board's own, is chosen in the run controls: [[guides/run/try-against-a-model|Try a flow against a model]]. In a flow file it is `behind`. An emulated board has no real pins.

## Time

| Setting | Values | At first | Name in a file |
| --- | --- | --- | --- |
| **Length** | Seconds, more than 0. The key **∞** beside it: the run goes on until you stop it | 10 | `duration`, with 0 for **∞** |
| **Speed** | max, 0.1×, 0.5×, 1× (real time), 2×, 10× | max | `speed`, with 0 for max |
| **Clock step** | Seconds, more than 0 | 0.01 | `dt` |

With **max** the run goes as fast as the computer can, and you replay it afterwards. Four things need real time and make a run at **max** go at 1×: the length **∞**, a [[reference/blocks/base/key|Key]] or another block that you press, a [[reference/blocks/board/speaker|Speaker]], and a variable that is **tunable**.

The clock step says how often the blocks compute and the Scope takes a sample.

## Output

| Setting | Values | At first | Name in a file |
| --- | --- | --- | --- |
| **Refine** | A whole number from 1 to 1000 | 1 | `refine` |
| **Output step** | Seconds. 0 gives a point at each step of the solver | 0 | `output_step` |

**Refine** draws this many points in each step of the solver. **Output step** draws points at its multiples instead, and **Refine** is then grey. Neither changes what the run computes.

## Solver

The solver computes the blocks and station objects that change all the time, also between two ticks of the clock. A station object that says `discrete` works in steps instead.

| Setting | What it is | Name in a file |
| --- | --- | --- |
| **RK4** | The Runge–Kutta method of fourth order. This is the default | `rk4` |
| **RK45** | The method of Dormand and Prince, which picks its own steps to meet a tolerance | `rk45` |
| **RK2** | Heun's method, of second order | `rk2` |
| **Euler** | One slope for each step. An oscillation grows in it that would stay in reality | `euler` |
| **Discrete** | No integration. See below | `discrete` |
| **CVODE** | The solver of SUNDIALS for stiff systems, with steps and order of its own choice | `cvode` |
| **IDA** | The solver of SUNDIALS for equations of the form $0 = x' - f(x)$ | `ida` |

**Discrete** is for a flow in which nothing changes between two ticks. It is also the solver for a model in code that gives its next state, as a difference equation does: it takes what the model returns as the new value.

A flow with an Integrator, a PID or a motor needs one of the other solvers, and is refused with **Discrete**. With the object of a station Simplicial can't tell: an object that returns a rate of change runs, and its results are wrong.

## Options of the solver

The section shows the rows that the chosen solver reads.

| Setting | Read by | Values | At first | Name in a file |
| --- | --- | --- | --- | --- |
| **Relative tolerance** | RK45, CVODE, IDA | More than 0 | 0.000001 | `rtol` |
| **Absolute tolerance** | RK45, CVODE, IDA | 0 or more | 0.000000001 | `atol` |
| **Max step** | RK45, CVODE, IDA | Seconds. 0 stands for a fiftieth of the run | 0 | `max_step` |
| **Min step** | RK45, CVODE, IDA | Seconds. The run gives up when it would need a smaller step | 0 | `min_step` |
| **Max sub-steps** | RK45, CVODE, IDA | A whole number, 1 or more. The run gives up when one step needs more | 100000 | `max_steps` |
| **Sub-steps** | RK4, RK2, Euler | A whole number from 1 to 10000 | 1 | `sub_steps` |

The error that is allowed in a step is the absolute tolerance plus the relative tolerance times the value. The absolute one therefore counts near zero, and the relative one everywhere else.

**Sub-steps** divides the clock step for the solver only. The other blocks keep the clock step.

## Code

This section is there when **Runs on** is a board. It says what the program that goes to the board does.

| Setting | Values | At first | Name in a file |
| --- | --- | --- | --- |
| **Late step** | **Count**: a step that takes too long is counted, and the run goes on. **Stop**: it switches every output off | Count | `late` |
| **Keep the sketch** | On or off. It writes the program and the library that it calls into a folder beside the flow, with the name of the flow | Off | `keep` |

## In a flow file

A flow file holds only what differs from the station:

```json
"run": {
  "duration": 5,
  "solver": "rk45",
  "solver_options": { "rtol": 1e-8 },
  "refine": 4
}
```

**Reset to the station's** takes this part out of the flow again. How a station gives its own defaults depends on its language: see [[reference/station-files|Station files]] and the [[reference/cpp-api|C++ API]].

## When a run is refused or gives up

| Message | What to do |
| --- | --- |
| *Give a length above 0 s, or ∞ to run until cancelled* | Type a number above 0, or press **∞** |
| *the run's solver "discrete" doesn't integrate it: choose rk4, rk45, …* | Take one of the solvers it names. The block at the front of the message integrates its input |
| *more than 10 million clock steps (duration / dt)* | Make the run shorter, or the clock step larger |
| *more than 10 million output points (duration / output_step)* | Make the output step larger |
| *out of memory: the run needs more than a station gets; use a larger dt or a shorter duration* | Make the clock step larger, or the run shorter |
| *rk45 needed more than 100000 sub-steps in one clock step: the system is too stiff, or the tolerance too tight* | Take CVODE, or a larger tolerance |
| *cvode: … more than max_steps 100000 internal steps in one clock step* | Make the clock step or the tolerance larger |
| *rk45: the step size fell below min_step 0.5 at t = 1* | Make **Min step** smaller, or 0 |
| *rk45: the step size fell to nothing (a singularity?)* | Look for a value that grows without end, such as a division by something that reaches zero |
| *rk45: the equations returned a value that isn't a number* | Look for a square root of a negative number or a division by zero |

## See also

- **Topics:** [[guides/run/change-run-settings|Change the run settings]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Concepts:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Reference:** [[reference/formats|File formats]], [[reference/station-files|Station files]]
