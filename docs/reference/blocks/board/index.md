# board

The blocks the Board shows: monitors drawn as instruments, and controls the user works during a
run. See [Run](https://paperboatlab.org/apps/simplicial/user_manual.html#run) for how the Board follows a run.

## Monitors

`graph` plots `in` over time (a vector in a clock run as one trace per component, in a run-once
by index; a list of points in a run-once as y over x). `display` shows its latest number, text,
vector or list (a long list as its first values and its length). `scope` takes `a`, `b`… by
its `inputs` param (2–26), each a channel, a vector one per component. `view3d` has no wire of
its own: its instrument draws the Station's scene with the same view as the Station.

## Controls and indicators

A monitor that declares outputs runs as an ordinary block and is shown from its first output.
`switch` (0 or 1) is flipped by the user: `mode` `toggle` (a click flips it) or
`momentary` (on while held), `initial` its state at the start, `key` a keyboard key for it.
`lamp` is lit while `in` passes `threshold` by `op` (the default `> 0.5` lights on a
boolean); with `latch` it stays on from its first trip. Its output can end a run (a Step flow's
`when` → `stop`).

## Blocks

|  | Block | What it does |
| :---: | --- | --- |
| ![Choice](choice-light.svg) | [[reference/blocks/board/choice\|Choice]] | Pick one option on the Board; outputs its index and name. |
| ![Display](display-light.svg) | [[reference/blocks/board/display\|Display]] | Shows its latest value on the Board. |
| ![Graph](graph-light.svg) | [[reference/blocks/board/graph\|Graph]] | Plots its input over time on the Board. |
| ![Lamp](lamp-light.svg) | [[reference/blocks/board/lamp\|Lamp]] | Lights on the Board while its input passes a threshold; can latch until the run ends. |
| ![Scope](scope-light.svg) | [[reference/blocks/board/scope\|Scope]] | Plots several signals over time to study: axes, zoom, cursors, triggers. |
| ![Speaker](speaker-light.svg) | [[reference/blocks/board/speaker\|Speaker]] | Plays a control step's PCM vector through the browser's audio output. |
| ![Switch](switch-light.svg) | [[reference/blocks/board/switch\|Switch]] | A board switch: toggle (click to flip) or momentary (press and hold). |
| ![3D view](view3d-light.svg) | [[reference/blocks/board/view3d\|3D view]] | Shows the Station's 3D scene — its objects and meshes — on the Board. |

## Contents

### Blocks

```toctree
[[reference/blocks/board/choice]]
[[reference/blocks/board/display]]
[[reference/blocks/board/graph]]
[[reference/blocks/board/lamp]]
[[reference/blocks/board/scope]]
[[reference/blocks/board/speaker]]
[[reference/blocks/board/switch]]
[[reference/blocks/board/view3d]]
```
