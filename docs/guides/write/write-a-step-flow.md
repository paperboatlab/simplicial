# Write a step flow

A step flow does one thing after another: it acts, waits, asks, repeats. Use it for a sequence, such as the steps of a machine or of a test. A signal flow computes all its blocks at every moment; in a step flow a *path* goes from block to block.

![[crossing.psf]]

*The light of a pedestrian crossing, as a step flow.*

A flow with a step block in it is a step flow. Its paths follow the thick wires between the square ports, and they stay in a block until the block has finished.

## Build the path

1. Add a [[reference/blocks/step/start|Start]]. A path begins here when the run starts.
2. Add what happens, in order: a [[reference/blocks/step/say|Say]] with the text *Walk*, a [[reference/blocks/step/wait|Wait]] with 5 seconds, a second Say with *Don't walk*, and a [[reference/blocks/step/stop|Stop]].
3. Wire `next` of each block to `in` of the following one.
4. Press {kbd}`Ctrl R`, then {kbd}`` Ctrl ` `` to open the Console.

Each Say writes its line into the Console when the path arrives: *Walk* at the start and *Don't walk* five seconds later.

To watch the path move, set the speed in the run controls to **1×** and run the flow again.

> [!note] Picture: simplicial-write-a-step-flow-running
> **Shows:** a step flow during a run in real time, with the block that has the path marked.
> **State:** `crossing.psf` (beside this page) in Navigator; speed 1×; about 2.5 s into the run, while the path is in the Wait; the run controls open; the minimap switched off.
> **Labels:** 1 the block that has the path, 2 the speed
> **Crop:** the Flow panel with the run controls.
> **Alt:** Five blocks in a row, the one in the middle outlined in colour and marked running.
> **Caption:** The block the path is in is marked *running* (1). At speed 1× (2) you can follow it.

## End the run

| The run ends | Console |
| --- | --- |
| when a path reaches a **Stop**. All other paths end with it | *stopped by stop at t = 5.00 s* |
| when every path has ended and no block can start another | *every path ended at t = 5.00 s* |
| when its length is over | *stopped after 10 s* |

A run lasts 10 s at most unless you give it another length. A longer sequence needs a longer one: [[guides/run/change-run-settings|Change the run settings]].

## Start on an event

[[reference/blocks/step/when|When]] starts a path during the run, each time its input rises above 0. To give the crossing a button:

1. Replace the Start with a **When**, and delete the Stop.
2. Add a [[reference/blocks/board/switch|Switch]] and set its `mode` to **momentary**. Wire it to `cond` of the When.
3. Open {menu}`⋮` in the run controls and press **∞**, so that the run goes on until you stop it.

Run the flow and press the Switch on the Board. It is *Walk* for five seconds, every time.

A press while the light still says *Walk* is ignored. Set `running` of the When to **restart**, and the path begins again from the top. With `on` set to **fall**, a path starts when the input drops back.

Any signal can start a path in this way, for example a measurement that passes a [[reference/blocks/math/threshold|Threshold]].

## Let a signal decide

Signal blocks work in a step flow too. They run all the time, beside the paths.

![[oven.psf]]

*An oven that warms up. Every tenth of a second the path asks whether it is warm.*

Two blocks connect the path with the signals:

- [[reference/blocks/step/step_signal|Step → Signal]] gives its output a value when the path arrives, and holds it. Here it sets the heating to 200 °C.
- [[reference/blocks/base/if|If]], with its `form` set to **step**, reads a signal when the path arrives, and sends the path out by `yes` or by `no`.

The Transfer function stands for the oven, which needs its time to get warm. The Threshold gives 1 above 190 °C. Until then the answer is *no*: the path waits 0.1 s and asks again. After 6 s it is *yes*, and the Console says *The oven is warm*.

## Repeat

| Block | Sends the path round |
| --- | --- |
| [[reference/blocks/step/repeat\|Repeat]] | a number of times, `times`. Its output `count` is the lap |
| [[reference/blocks/step/while\|While]] | as long as its input `cond` is above 0 |

Wire `loop` to the first block of the loop, and the last one back to `in`. When it is over, the path leaves by `done`.

A loop must contain a block that takes time, such as a Wait.

## Do two things at once

Every Start and every When has a path of its own, and the paths run side by side. A step output leads to one block only, so a path can't split. To start a second path from the first, let it pass a **Step → Signal**, and wire that to a **When**.

Where the two should wait for each other, wire both to a [[reference/blocks/step/join|Join]]. It goes on when `paths` of them have arrived.

## Run signal blocks as one step

Some steps are a small computation, such as a ramp or a controller that is on for a while. Select its signal blocks and choose **Group**, then **Story**. They become one block of the path.

When a path arrives, the blocks inside run for as long as **seconds** says, or once if it is 0. Afterwards their outputs hold the last values. With **fresh** on, they begin from their initial values each time; with it off, they go on where they stopped. [[tutorials/filling-sequence|Run a filling sequence]] builds one.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *a Step flow needs a Start or When block* | No block starts a path. Add one of the two. |
| *a path went round a loop at … without a block that takes time* | The loop would run for ever in one moment. Put a **Wait** into it. |
| *stopped after 10 s*, before the end of the sequence | The run is shorter than the sequence. Give it a longer length. |
| A signal is late by one clock step | Signal blocks see the output of a step at the next clock step. |

## See also

- **Topics:** [[guides/write/group-blocks|Group blocks]], [[guides/run/change-run-settings|Change the run settings]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]]
- **Blocks:** [[reference/blocks/step/index|The blocks of a step flow]]
- **Tutorial:** [[tutorials/filling-sequence|Run a filling sequence]]
