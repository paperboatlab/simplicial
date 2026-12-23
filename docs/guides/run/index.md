# Run flows

A run computes the flow over time and records what its monitors see. These pages cover running, replaying, choosing how it is computed and adding the blocks it needs.

> [!note] Picture: simplicial-run-running
> **Shows:** the run controls, open, while a run goes at the speed of a clock.
> **State:** `motor-speed.psf` with a length of 60 s and the speed 1×; running for about 12 s; the pointer on the run controls.
> **Labels:** 1 Stop, 2 the time so far, 3 the speed, 4 the solver
> **Crop:** the run controls and a little of the canvas above them.
> **Alt:** The run controls with a Stop key, the time 12 s, the speed 1× and the solver RK4.
> **Caption:** The run controls sit at the bottom of every page and open when you point at them.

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

**Concepts**

- [[concepts/sample-times-and-solvers|Sample times and solvers]]: when each block runs.
- [[concepts/trust-and-starting-stations|Starting stations]]: why a station may wait for you.

**Reference**

- [[reference/run-settings|Run settings]]: every setting and default.

## See also

- [[concepts/sample-times-and-solvers]]
- [[concepts/trust-and-starting-stations]]
- [[reference/run-settings]]
