# Board blocks

See values on the Board while a flow runs, and work the flow by hand.

Each of these blocks has an instrument on the **Board**. A [[reference/blocks/board/display|Display]] shows the latest value, a [[reference/blocks/board/graph|Graph]] its course, and a [[reference/blocks/board/scope|Scope]] compares several signals with axes, zoom and cursors. A [[reference/blocks/board/lamp|Lamp]] lights when a value passes a limit, a [[reference/blocks/board/speaker|Speaker]] plays sound, and a [[reference/blocks/board/view3d|3D view]] keeps the station in sight.

A [[reference/blocks/board/switch|Switch]] and a [[reference/blocks/board/choice|Choice]] go the other way. You work them during a run, and their outputs carry what you chose into the flow.

A run with a Switch, a Choice or a Speaker goes in real time: a second of the run takes a second. The others leave the run as fast as it can be, and you watch it in the replay.

What the instruments show is recorded, and you can save it after the run.

## Blocks

### Instruments

|  | Block | What it does |
| :---: | --- | --- |
| ![Display](display-light.svg) | [[reference/blocks/board/display\|Display]] | Show the latest value of a signal. |
| ![Graph](graph-light.svg) | [[reference/blocks/board/graph\|Graph]] | Plot a signal over time. |
| ![Scope](scope-light.svg) | [[reference/blocks/board/scope\|Scope]] | Compare signals over time, with axes, zoom and cursors. |
| ![Lamp](lamp-light.svg) | [[reference/blocks/board/lamp\|Lamp]] | Light up when a value passes a limit. |
| ![Speaker](speaker-light.svg) | [[reference/blocks/board/speaker\|Speaker]] | Play a signal as sound. |
| ![3D view](view3d-light.svg) | [[reference/blocks/board/view3d\|3D view]] | Show the station's scene on the Board. |

### Controls

|  | Block | What it does |
| :---: | --- | --- |
| ![Switch](switch-light.svg) | [[reference/blocks/board/switch\|Switch]] | Switch something on and off by hand during a run. |
| ![Choice](choice-light.svg) | [[reference/blocks/board/choice\|Choice]] | Pick one of several options by hand during a run. |

## Related information

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]], [[guides/see-results/save-results|Save results]]
- **Blocks:** [[reference/blocks/signal/index|Signal blocks]], [[reference/blocks/base/index|Basic blocks]]

## Contents

### Instruments

```toctree
[[reference/blocks/board/display]]
[[reference/blocks/board/graph]]
[[reference/blocks/board/scope]]
[[reference/blocks/board/lamp]]
[[reference/blocks/board/speaker]]
[[reference/blocks/board/view3d]]
```

### Controls

```toctree
[[reference/blocks/board/switch]]
[[reference/blocks/board/choice]]
```
