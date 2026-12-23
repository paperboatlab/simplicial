# Write a step flow

Use this when things happen one after another: wait, repeat, branch.

> [!note] Picture: simplicial-write-a-step-flow-running
> **Shows:** a step flow during its replay: the step that has the path is lit, the Console has the lines so far.
> **State:** `warning-light.psf` (beside this page) run once; the replay paused at about 1.2 s; the Console open below.
> **Labels:** 1 the step that is on, 2 the wire the path took, 3 the Console
> **Crop:** the Flow panel and the Console.
> **Alt:** A chain of step blocks, one of them lit, and two lines in the Console.
> **Caption:** One step has the path at a time. **Say** writes to the Console when the path passes.

1. Add a **Start** block.
2. Add the steps, for example **Say** and **Wait**.
3. Wire the step output of each to the next one.
4. Set the text of **Say** and the seconds of **Wait**.
5. End with **Stop** to end the whole run.
6. Press {kbd}`Ctrl R`.

The Console shows each line of **Say** as the path passes.

## Variations

- **When** starts a path each time its condition rises or falls, for example from a **Key**.
- **Repeat** leaves by `loop` a number of times, then by `done`. **While** loops while its condition holds.
- **If** branches the path on a condition. **Join** waits for paths to arrive.
- **Signal → Step** starts a path from a 0/1 signal. **Step → Signal** sets a signal when a path passes.
- A **story** group runs ordinary blocks for as long as the path is in it.

## If it doesn't work

- A run is refused by a run setting or a solver: check [[reference/run-settings]].
- The blocks are missing: they are in the built-in `step` toolkit.

## See also

- [[concepts/sample-times-and-solvers]]
- [[reference/blocks/step/index|The blocks of a step flow]]
