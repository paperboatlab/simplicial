# Simplicial for Simulink users

If you know Simulink, you know most of Simplicial already: blocks, wires, subsystems, solvers and scopes work as you expect. This page says what each thing is called here, and what is different.

## What is what

| In Simulink | In Simplicial |
| --- | --- |
| Model (`.slx`) | A [[concepts/flows-and-stations\|flow]] (`.psf`), a text file you can compare in git |
| Plant subsystem, S-Function | A [[guides/stations/index\|station]] with objects and blocks in C++, Python or Julia |
| Simscape model | A [Modelica model](pb:articula/index), exported from Articula [[guides/stations/make-a-station-from-modelica\|as a station]] |
| CAD geometry in a 3D view | A station that [[guides/stations/draw-a-cad-part\|draws its parts]] from STL, OBJ, PLY, GLB or glTF files |
| Library Browser | **Add block** on the canvas; the same double-click and typing |
| Subsystem with a mask | A [[guides/write/group-blocks\|subsystem group]] and its params |
| Linked library block | A [[guides/write/save-a-subsystem\|subsystem file]] (`.pss`) |
| Comment out, comment through | **Comment out** {kbd}`Ctrl /`, **Bypass** {kbd}`Ctrl Shift Y` |
| Workspace variables | The [[guides/write/use-variables\|Variables card]], and the variables of a Julix session |
| Dashboard blocks | The [[guides/see-results/use-the-board\|Board]] |
| Stateflow chart, for a sequence of steps | A [[guides/write/write-a-step-flow\|step flow]] |
| Model settings, solver pane | [[guides/run/change-run-settings\|Run settings]] |
| PID Tuner | **Tune** on a PID: [[guides/run/tune-a-pid\|Tune a PID]] |
| Sample time colours | {menu}`View > Sample times` |
| To Workspace, From Workspace | [[guides/see-results/record-and-play-signals\|To series and From series]], with a results file |
| `sim("model")` | `paperboat run` in a terminal: [[guides/run/run-from-the-command-line\|Run a flow from the terminal]] |
| Toolbox | [[guides/run/install-toolkits\|Toolkit]] |

## Blocks

Most blocks have the name you know. These are called something else:

| In Simulink | In Simplicial |
| --- | --- |
| Transfer Fcn, Zero-Pole, State-Space | [[reference/blocks/continuous/transfer_fn\|Transfer function]], [[reference/blocks/continuous/zpk\|Zero-pole-gain]], [[reference/blocks/continuous/state_space\|State space]] |
| PID Controller | [[reference/blocks/continuous/pid\|PID]] |
| Constant, String Constant | [[reference/blocks/base/constant\|Constant]]. Its type says whether it holds a number, a matrix, a text or a boolean |
| Product, Divide | [[reference/blocks/math/arithmetic\|Arithmetic]] |
| Dead Zone | [[reference/blocks/math/deadband\|Deadband]] |
| Switch | [[reference/blocks/math/signal_switch\|Signal switch]]. The block [[reference/blocks/board/switch\|Switch]] is one you click on the Board |
| Relational Operator | [[reference/blocks/base/compare\|Compare]] |
| Fcn | [[reference/blocks/signal/function\|f(t)]], for any formula of its inputs |

## Solvers

| In Simulink | In Simplicial |
| --- | --- |
| ode4 | RK4, the default |
| ode45 | RK45 |
| ode2 | RK2 |
| ode1 | Euler |
| ode15s | CVODE |
| Fixed-step size | **Clock step** |

One solver computes the whole flow: no block and no station object has its own.

## What is different

**The plant is usually outside the flow.** In Simulink a model holds everything. Here the thing you control can be a program of its own, the station, and many flows share it. A flow on built-in blocks alone works as well: it runs on the scratchpad. The [[tutorials/index#control-examples|control examples]] are finished loops to compare with.

**A run is computed first and played back afterwards.** It doesn't move on the screen while it computes, unless you choose a speed. After the run you go back and forth in it, and the plots, the Board and the 3D scene follow. [[concepts/runs-and-results|Runs and results]] says more.

**Numbers are numbers.** Every signal is computed in double precision. There are no data types or dimensions to set: a block takes a vector as soon as you wire one to it.

**A param changes during a run only if you say so.** Put its value in a variable and mark that *tunable*.

**There is no editor for code.** You write a station's code in the editor you like, and Simplicial runs it. For a line of mathematics there is the block f(t).

## See also

- **Topics:** [[getting-started|Getting started with Simplicial]], [[guides/write/add-and-wire-blocks|Add and wire blocks]]
- **Concepts:** [[concepts/sample-times-and-solvers|Sample times and solvers]], [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Reference:** [[reference/blocks/index|Blocks]], [[reference/shortcuts|Keyboard shortcuts]]
