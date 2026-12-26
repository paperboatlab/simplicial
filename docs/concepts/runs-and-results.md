# Runs and results

A run computes a flow once, from its start to its end, and records what happened. This page explains the two speeds of a run, what it records, and how long you can get at it.

## Computing first, watching later

A flow has its own time. Ten seconds of the motor in [[getting-started|Getting started]] take a computer a few milliseconds, so by default a run doesn't wait for the clock on the wall: it computes as fast as it can and shows you where the flow ended. Then you play the run back at the speed you like, stop it, or go back to the moment where something went wrong. The computer doesn't compute anything again for that.

Some runs can't be computed ahead, because something in them happens while you watch:

- the flow has a Switch, a Choice or a Key that you work, or a Speaker that you hear;
- it has a tunable variable, which you may move at any moment;
- it runs until you stop it.

Such a run keeps pace with real time by itself, and the Console says why: *running live, in real time*. You can also ask for it by choosing a speed before the run.

## What a run records

A run records what the *monitor blocks* of the flow get: Scope, Graph, Display, Lamp and To series. A signal that goes to none of them is gone when the run ends. When you wonder afterwards what the voltage did, wire it to the Scope and run again.

Every sample is kept, at every step of the run. The plot on the screen shows fewer points when there are more than it has pixels for; the results still have them all. With the samples go the settings the run had: variables, params, the solver and its step, the seeds of the random blocks, and the versions of what computed it.

## Where the results are

![[diagrams/runs-and-results-1.diagram.svg]]

*A run goes to the window and to disk. Only a file you save stays.*

- **In the window**, a run stays until the next one starts.
- **On disk**, Simplicial keeps a run while it goes and as long as a window shows it, and the last three of all others. **Save results…** asks Paperboat for a copy from there. A run that ends in a crash is there too, up to the moment it stopped.
- **In a file you saved**, it stays for good. The file has the ending `.pbr`. A note in [Malachite](pb:malachite/index) draws it, code in [Julix](pb:julix/index) reads it, and another flow plays its signals.

## The same run again

Running a flow twice gives the same numbers. That holds for random blocks as well once you give them a seed. With the seed 0, a block draws a different one for each run and writes it into the results. Copy that number into the block, and the run that surprised you comes back.

A station that is written in C++ computes the same numbers on every computer, down to the last digit, because it runs as a [module](pb:paperboat/develop/stations) that doesn't depend on the machine. The results of such a run carry the word *guaranteed*. On the scratchpad, on a station in Python or Julia, and in a run you worked by hand, small differences between computers are possible.

## See also

- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]], [[guides/see-results/save-results|Save results to a file]], [[guides/see-results/record-and-play-signals|Record and play back signals]]
- **Blocks:** [[reference/blocks/math/random_number|Random Number]], [[reference/blocks/base/to_series|To series]]
- **Reference:** [[reference/formats|File formats]]
