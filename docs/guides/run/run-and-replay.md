# Run and replay a flow

A run computes what a flow does over time, as fast as your computer can. Afterwards you play it back at any speed, stop where something interesting happens, and read every signal at that moment. This page uses the motor of [[getting-started|Getting started]].

![The run controls after a run, with the replay at 1.8 s.](../../shots/simplicial-run-and-replay-controls-light.webp)

*The run controls stand at the foot of the window. After a run they play it back.*

## Run a flow

Press {kbd}`Ctrl R`. You can also point at the run controls at the foot of the window, which open, and press **Run** (1).

The ten seconds of the motor take a small fraction of a second to compute. The controls then show a tick and the length of the run, and the Scope on the Board ({kbd}`Alt 3`) shows the whole curve. {kbd}`Esc` or **Stop** ends a run early; what was computed until then stays.

## Play the run back

Press the play key (2) beside **Run** to see the run at the speed of a real motor. The curves on the Board are drawn as they arose, and numbers, lamps and the 3D scene move with them. On the canvas, each [[reference/blocks/board/display|Display]] shows the value of the same moment. The list (4) beside the line sets the speed of the replay, from a tenth of real time to ten times as fast. **Custom…** takes any speed up to 100×.

To go to one moment, drag the point on the line (3). At 1.8 s, for example, the motor is at its highest speed, 101.7 rad/s. After a click on the line, these keys work too:

| Key | What it does |
| --- | --- |
| {kbd}`←` {kbd}`→` | Go back or forward by one sample |
| {kbd}`Home` {kbd}`End` | Go to the beginning or to the end |
| {kbd}`Space` | Play or pause |
| {kbd}`Esc` | Leave the replay and show the end of the run again |

**Loop the replay**, in the menu {menu}`⋮` of the run controls, starts again at the beginning each time the end is reached.

## Watch a flow while it runs

Choose a speed before you run, for example **1×**, and the run keeps pace with the clock on the wall. You can change the speed while it goes, and **max** computes the rest at once.

Some flows run in real time without being asked, because a person takes part:

- a flow with a [[reference/blocks/board/switch|Switch]], a [[reference/blocks/board/choice|Choice]], a [[reference/blocks/board/slider|Slider]] or a [[reference/blocks/board/knob|Knob]], which you work on the Board, with a [[reference/blocks/base/key|Key]], which you press, or with a [[reference/blocks/board/speaker|Speaker]];
- a flow with a [[guides/write/use-variables|tunable variable]], which you can change during the run;
- a flow that runs until you stop it.

The [Console](pb:paperboat/reference/interface) then says why, for example *running live, in real time: the flow has interactive blocks (Switch)*.

## Set how long it runs

Open {menu}`⋮` (6) in the run controls and type the seconds after **for**. The key **∞** beside it makes a run that goes on until you stop it. The flow keeps the length in its file, together with the other [[guides/run/change-run-settings|run settings]], which open when you press the solver (5).

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| **Run** is grey | Point at it to read why. Often the flow is empty, has no station, or has a block that its station doesn't know. |
| The run controls say that a block failed | Open the Console. It names the block and the reason; a click on the name shows the block on the canvas. The replay goes up to the moment of the failure. |
| *… is no longer finite. The run stopped at … s.* | A state grew past every number, or became none, first in the block or object that the message names. Make the clock step smaller, or take RK45 in the [[guides/run/change-run-settings\|run settings]]. In a block without a state, such as a Gain or a division, look at what it computes. |
| There is no replay key | The run recorded nothing. Wire the signal to a [[reference/blocks/board/scope\|Scope]] and run again. |
| The 3D scene moves in jumps in the replay of a long run | The replay keeps 20 000 pictures of the scene at most, spread over the whole run. Run a shorter time. |
| The controls say **Queued** | In a shared hub, somebody else's run comes first. Yours starts after it, or press **Cancel**. |

## See also

- **Topics:** [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]], [[guides/run/change-run-settings|Change the run settings]], [[guides/see-results/save-results|Save results to a file]]
- **Concepts:** [[concepts/runs-and-results|Runs and results]]
- **Reference:** [[reference/shortcuts|Keyboard shortcuts]]
