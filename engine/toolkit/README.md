# toolkit

Reusable C++20 block and station-object packages for the [Simplicial](../../README.md) engine.
Built-in packages (`base`, `continuous`, `discrete`, `signal`, `math`, `string`, `list`, `board`, `pins`, `step`, `group`)
ship with the engine; optional toolkits (`control`, `optimization`, `opencv`, `meshop`) install into
`engine/toolkit/<name>/` in a checkout, or `$PAPERBOAT_HOME/toolkits/<name>/` as plugins in an installed app.

**Docs:** [Blocks](../../docs/reference/blocks/index.md) (a page for each block, which `npm run docs:blocks` makes from
its catalog and its folder's `doc.md`, one for each package, from `src/<package>/docs/index.md`, and links to the
optional toolkits' docs) and [Write stations](https://paperboatlab.org/docs/simplicial/next/guides/stations/index.html)
(sources in [`docs/guides/stations/`](../../docs/guides/stations/index.md)).

## Layout

Each built-in package lives in `src/<package>/` with a `toolkit.toml` manifest and one directory per
block (`<block>/<block>.cpp`, `doc.md`, optional `icon.hpp`, `web/` and the `.psf` and `.csv` files of its example):

```text
src/
  base/        constants, logic, comparisons, timers, mux/demux and key inputs
  continuous/  integrator, derivative, PID, transfer function, state space and transport delay
  discrete/    unit delay, holds, discrete integrator, relay and rate transition
  signal/      waves, ramps, noise and signal generators
  math/        arithmetic, trigonometry, vectors, matrices and FFT
  string/      string formatting and parsing
  list/        array and point-list operations
  board/       Display, Graph, Scope, Lamp, Switch, Choice and Speaker monitors
  step/        Step-flow sequencing blocks
  group/       Subsystems, frames and port blocks
```

## Check

List all registered templates and validate descriptors from the engine build directory:

```sh
../build/tools/paperboat-catalog --templates
ctest --test-dir ../build -R toolkit --output-on-failure
```
