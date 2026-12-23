# Run flows

Run a flow, play the run back, and choose how it is computed.

A run takes the flow through time. At each step of its clock every block computes its outputs from its inputs, and a *solver* integrates the blocks that have a continuous state, such as a motor or a tank. Ten seconds of a flow are usually computed in a fraction of a second. Simplicial then plays the run back, so you can watch it at any speed and go to any moment. When a person or a machine takes part while the flow runs, you slow the run to the speed of a clock instead.

The run settings say how long a run lasts, how large its steps are and which solver computes them. The defaults suit most flows: ten seconds, steps of 0.01 s, a fourth-order Runge–Kutta method. The blocks you can use come in *toolkits*. Nine are built in, and more can be installed.

> [!note] Picture: simplicial-run-running
> **Shows:** the run controls, open, while a run goes at the speed of a clock.
> **State:** `motor-speed.psf` with a length of 60 s and the speed 1×; running for about 12 s; the pointer on the run controls.
> **Labels:** 1 Stop, 2 the time so far, 3 the speed, 4 the solver
> **Crop:** the run controls and a little of the canvas above them.
> **Alt:** The run controls with a Stop key, the time 12 s, the speed 1× and the solver RK4.
> **Caption:** The run controls at the foot of the window: stop the run (1), see its time (2) and speed (3), and open its settings (4).

## Topics

### Run

```toctree
[[guides/run/run-and-replay]]
[[guides/run/change-run-settings]]
[[guides/run/run-from-the-command-line]]
```

### Add blocks

```toctree
[[guides/run/install-toolkits]]
```

## Commands

| Command | Description |
| --- | --- |
| `simplicial run <flow.psf>` | Run a flow without a window |
| `simplicial toolkit install <name>` | Install a toolkit |
| `paperboat open <flow.psf>` | Open a flow in a window |

[[reference/commands|Commands]] has all of them.

## Related information

- [[concepts/sample-times-and-solvers|Sample times and solvers]]: when each block computes, and how large the error is
- [[reference/run-settings|Run settings]]: every setting, with its default
- [[guides/see-results/index|See results]]: the next step
