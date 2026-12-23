# Run and replay a flow

Use this to compute a flow and look back over the run.

1. Press {kbd}`Ctrl R`, or **Run** in the run controls.
2. Wait for the run line to finish.
3. Press play on the run line, or drag the line.
4. Press {kbd}`Esc` to leave the replay.

By default the run goes as fast as it can. The Scope, the Board and the Station then show where it ended, and the replay plays it back.

> [!note] Picture: simplicial-run-and-replay-controls
> **Shows:** the run controls, open, after a run, with the replay paused.
> **State:** `motor-speed.psf` run once; the replay paused at 2 s of 10 s; the pointer on the run controls.
> **Labels:** 1 Run, 2 the replay key, 3 the line of the replay, 4 the replay's speed, 5 the solver, 6 More
> **Crop:** the run controls.
> **Alt:** The run controls after a run, with the replay at 2 s.
> **Caption:** After a run the same controls play it back.

## Variations

- In a replay, {kbd}`←` and {kbd}`→` step one sample, {kbd}`Home` and {kbd}`End` jump to the ends, {kbd}`Space` plays.
- Choose the replay speed: 0.1× to 10×, or **Custom…** from 0.1× to 100×. **Loop the replay** is under **More**.
- To watch a run as it goes, set the speed to 0.1×, 0.5×, **1× (real time)**, 2× or 10×. A new speed applies at once.
- Set the length under **More**. ∞ runs until cancelled.
- A run is paced in real time even at **max** when it must be worked or heard: a **Key**, **Key Hold**, **Switch**, **Choice** or **Speaker** block, a tunable variable, or an endless run. The Console says why.
- A flow with no Scope replays the Station's moves. A long run keeps them within 20 000 frames or about 64 MB, thinned evenly; **More** says so.
- The replay speed and loop you pick stay for the next replay.

## If it doesn't work

- {kbd}`Esc` cancels a run.
- A run that failed says why in the run controls. It replays up to where it stopped.
- *Queued* means another run is using a shared station. **Cancel** takes yours out of the queue.
- *This station waits for you to start it*: see [[concepts/trust-and-starting-stations]].
- The reason can be a block, a run setting the station refused, or a station that ran out of memory.
- A run that plotted nothing and moved nothing has nothing to replay.

## See also

- [[guides/see-results/plot-with-the-scope]]
- [[guides/run/change-run-settings]]
