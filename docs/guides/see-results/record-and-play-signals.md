# Record and play back signals

One flow can write a signal to a file, and another flow can play it back. This lets you try a controller on the measurements of a real machine, reuse the end of a long run, or compare a new model with an old one on exactly the same signal. The file is a [[guides/see-results/save-results|results file]] (`.pbr`).

This page records the speed of the motor from [[getting-started|Getting started]]. The second flow plays it back beside a much simpler model, to see whether the two behave alike.

## Record a signal

![[guides/see-results/record-speed.psf]]

The last block, [[reference/blocks/base/to_series|To series]], takes the place of a Scope. Add it to the flow, wire the speed into it, and double-click it to open its card. Two parameters say where the signal goes:

| Parameter | Value | What it does |
| --- | --- | --- |
| `name` | `speed` | The name of the signal in the file |
| `file` | `speed.pbr` | The file, in the folder of the flow |

Save the flow and run it. At the end of the run, `speed.pbr` lies beside the flow, with the 501 samples of these five seconds. Each new run replaces it. When you leave `file` empty, the signal is recorded under its name in the results of the run, like the signals of a Scope.

To keep the file of a long run small, `every` at `10` takes one sample of ten, and `limit` at `1000` keeps the last thousand.

## Play it back

![[guides/see-results/play-speed.psf]]

In the second flow, a [[reference/blocks/base/from_series|From series]] block reads the file.

1. Add the block and double-click it.
2. Type `speed.pbr` into **file**. The card lists the signals of the file.
3. Click the signal `speed`.

> [!note] Picture: simplicial-record-and-play-signals-card
> **Shows:** the card of a From series block with the signals of its file and a plot of the one chosen.
> **State:** `play-speed.psf` with `speed.pbr` (both beside this page) in one folder, the flow open and zoomed in on the From series block; the block double-clicked, so that its card is open with the signal `speed` chosen.
> **Labels:** 1 the file, 2 the signals in it, 3 a plot of the signal
> **Crop:** the card.
> **Alt:** The card of a From series block with a list of signals and a small curve.
> **Caption:** The card shows what is in the file, so you can check that you have the right signal.

The Transfer function below it is the simple model: one block that stands for the whole control loop, with 40 above the line and s² + 10 s + 40 below. Both signals go to a Scope. Run the flow, and you see one curve, because the second lies exactly on the first: for this step, the motor and its controller behave like this one block.

Change `den` of the Transfer function to `1 12 40` and run again. Now the curves part, and at 1.46 s the model lags 8.4 rad/s behind the recording:

![[guides/see-results/play-speed.csv]]

*The recorded speed and that of the changed model, in rad/s.*

## Fit the recording to the run

A recording is seldom as long as the run. These parameters on the card of From series say what the block gives:

| Parameter | What it does |
| --- | --- |
| `offset` | The time in the run at which the recording begins |
| `before`, `after` | Outside the recording: its nearest value (`hold`), `zero`, or, after its end, the recording again (`repeat`) |
| `interpolation` | Between two samples: a straight line (`linear`) or the last value (`hold`) |

## Play a measurement

Data from a machine often comes as a CSV file, with the times in the first column. This command, in a terminal, turns it into a results file:

```sh
paperboat pbr convert bench.csv --out bench.pbr
```

In the card of From series, each column of the table is then a signal, under the name at its top. [Work with results files](pb:paperboat/guides/terminal/check-results) shows more of these commands, and [Save results](pb:julix/guides/share/save-results) how to do it in Julia.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *No signal … in this file: pick one.* | The file has other signals. Click one in the list. |
| *Save the flow to see its file here* | The block looks for the file from the folder of the flow, so the flow needs one. |
| *Outside this hub or folder: the run reads it, the page does not* | The file is somewhere else on your computer. Type the name of the signal into **signal**, or move the file beside the flow. |
| *larger than 20 MiB, too large to show here* | The run can still use the file. Type the name of the signal into **signal**. |

## See also

- **Topics:** [[guides/see-results/save-results|Save results to a file]], [[with-other-apps|Work with other apps]]
- **Blocks:** [[reference/blocks/base/to_series|To series]], [[reference/blocks/base/from_series|From series]]
- **Concepts:** [[concepts/runs-and-results|Runs and results]]
