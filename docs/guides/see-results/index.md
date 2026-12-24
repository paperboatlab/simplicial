# See results

Plot the signals of a run, put instruments on the Board, watch the station move, and keep the data.

A run records what its *monitor blocks* see: wire a signal to a Scope, a Graph or a Display and it is recorded. Each monitor block has an instrument on the *Board*, the page beside the flow, where you arrange plots, numbers and lamps as you like. The Station page shows the same run in 3D, if the station has a scene. All of them follow one replay: move its line to 3 s and every plot, number and object shows the run at 3 s.

A run stays in the window until the next one. To keep it, save it to a results file (`.pbr`). [Julix](pb:julix/index) reads that file, and so does Julia code in a [Malachite](pb:malachite/index) note. A flow can play a signal from it back.

> [!note] Picture: simplicial-see-results-board
> **Shows:** the Board of the example 10 Train Pantograph, filling the window.
> **State:** the example 10 Train Pantograph in the view Lookout, run once, the replay at its end.
> **Crop:** the Board panel.
> **Alt:** A Board with plots of the contact force, numbers and lamps.
> **Caption:** The Board of the example Train Pantograph: the force between a train's pantograph and its wire.

## Topics

### Plots and instruments

```toctree hidden
[[guides/see-results/plot-with-the-scope]]
[[guides/see-results/use-the-board]]
[[guides/see-results/watch-the-station]]
```

- [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]]: compare signals, measure with cursors, and find the frequencies in a signal
- [[guides/see-results/use-the-board|Arrange the Board]]: put plots, numbers, lamps and switches where you want them
- [[guides/see-results/watch-the-station|Watch the station]]: see the objects move in 3D, and look at any moment from any side

### Results files

```toctree hidden
[[guides/see-results/save-results]]
[[guides/see-results/record-and-play-signals]]
```

- [[guides/see-results/save-results|Save results to a file]]: keep a run with everything that led to it, for Julix, for a note or for later
- [[guides/see-results/record-and-play-signals|Record and play back signals]]: feed a measurement, or the signal of another run, into a flow

## Blocks

| Block | Description |
| --- | --- |
| [[reference/blocks/board/scope\|Scope]] | A plot of one signal or many, with cursors and zoom |
| [[reference/blocks/board/graph\|Graph]] | A small plot of one signal |
| [[reference/blocks/board/display\|Display]] | A number |
| [[reference/blocks/board/lamp\|Lamp]] | A light that is on or off |
| [[reference/blocks/base/to_series\|To series]] | Records a signal in the results without showing it |
| [[reference/blocks/base/from_series\|From series]] | Plays a recorded signal back into a flow |

## Related information

- [[concepts/runs-and-results|Runs and results]]: what a run keeps, and for how long
- [[reference/formats|File formats]]: what is in a results file
- [[guides/run/run-and-replay|Run and replay a flow]]
