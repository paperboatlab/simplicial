# Getting started with Simplicial

Install Simplicial, look round its window, then build and run a small control loop. It takes about 15 minutes.

## Install

```sh
paperboat app install simplicial
paperboat app open simplicial ~/flows
```

`app open` opens Simplicial in that folder. With no folder given, it opens the current one.

Simplicial runs on:

- Linux x86\_64: Ubuntu 24.04, Fedora 40 or newer (glibc 2.39, and the system's libstdc++ with GLIBCXX 3.4.33).
- macOS 14 or newer, on Apple silicon.

There is no Windows release.

Built-in blocks need nothing else. Python and Julia stations on a Mac run in containers, and building a C++ station on a Mac needs Podman or Docker: see [[guides/stations/index|Write a station]].

## The window

Simplicial has three pages, listed in the rail at the left:

| Page | What it holds | Key |
| --- | --- | --- |
| **Station** | the objects being simulated, in 3D or as a graph | {kbd}`Alt 1` |
| **Flow** | the blocks and wires | {kbd}`Alt 2` |
| **Board** | instruments and controls of a run | {kbd}`Alt 3` |

The **Variables** card holds the values that blocks and objects share. The run controls hold **Run**, the replay and the run's length and speed. The [[reference/interface|Interface]] reference names every panel and dialog.

> [!note] Picture: simplicial-getting-started-window
> **Shows:** the whole window with the control loop of this page, after its first run.
> **State:** a folder `motor` with `motor-speed.psf` (beside this page) in it; that flow open on the Flow page, in Navigator; run once with Ctrl R; nothing selected; the Variables card open; the pointer away from the run controls, so they are closed and show the finished run.
> **Labels:** 1 the menu bar, 2 the folder's name, 3 the pages Station, Flow and Board, 4 the canvas with the flow, 5 the Variables card, 6 the run controls
> **Crop:** the whole window.
> **Alt:** The Simplicial window with a flow of five blocks, the pages at the left, the Variables card at the right and the run controls at the bottom.
> **Caption:** The flow you build on this page: a controller brings a motor to its speed.

## One task: a control loop

You will drive a slow plant to a set value with a PID block. Only built-in blocks are used, so no station is needed.

1. Press {kbd}`Ctrl N`. A new flow opens.
2. Press {kbd}`Alt 2` to show the **Flow** page. It holds a **Sine** wired to a **Graph**: {kbd}`Ctrl` drag a box over both and press {kbd}`Delete`.
3. Press `/`, type `Step` and choose the **Step** block, the one that jumps to a value at a time.
4. Add a **Sum**, a **PID**, a **Transfer function** and a **Scope** the same way. Drag the blocks into a row in that order.
5. On the **Sum**, set `signs` to `+-`, so that it takes `b` away from `a`.
6. Drag from the output `y` of **Step** to the input `a` of **Sum**.
7. Wire **Sum** `y` to **PID** `e`, then **PID** `u` to **Transfer function** `u`.
8. Wire **Transfer function** `y` to the input `a` of **Scope**.
9. Drag from the output of **Transfer function** again, to the input `b` of **Sum**. This closes the loop.
10. Drag from the output of **Step** again, to the input `b` of **Scope**.
11. On the **Transfer function**, set `num` to `1` and `den` to `1 2 1`.
12. On the **PID**, set `kp` to `4` and `ki` to `2`.
13. Press {kbd}`Ctrl R`.

The Scope shows the set value stepping up at 1 s, and the plant's output rising towards it. The run is 10 s of simulated time, computed as fast as your computer can.

> [!note] Picture: simplicial-getting-started-result
> **Shows:** the Scope of the motor flow after the change at the end of the page: the speed shoots over the wanted 100 rad/s and settles.
> **State:** `motor-speed.psf` with `kp` 0.4 and `ki` 0.8 on the PID, run once; the Scope unfolded on the canvas, its axes on 0 to 3 s and 0 to 140.
> **Labels:** 1 the wanted speed, 2 the motor's speed
> **Crop:** the Scope block.
> **Alt:** A Scope with two traces: a step to 100 and a speed that overshoots to about 126 before it settles.
> **Caption:** With four times the gain the motor answers faster and overshoots.

## Try a change

1. Change `kp` to `12` and press {kbd}`Ctrl R` again. The answer overshoots more.
2. Drag the line in the run controls to replay the run.
3. Press {kbd}`Ctrl S` to save the flow as a `.psf` file.

## Next

- [[tutorials/closed-loop-control|Tune the loop with variables and the Board]].
- Open an example: press {kbd}`Ctrl K` and type `example`. See [[guides/write/open-an-example|Open an example]].

## If it doesn't work

- A block is missing from the search: the toolkit that has it is not installed. See [[guides/run/install-toolkits|Install a toolkit]].
- The run fails or does nothing: see [[troubleshooting|Troubleshooting]].

## Contents

### Introduction

```toctree
[[index]]
[[tutorials/index]]
[[concepts/index]]
```

### Topics

```toctree
[[guides/write/index]]
[[guides/run/index]]
[[guides/see-results/index]]
[[guides/stations/index]]
[[guides/organise/index]]
[[guides/share/index]]
[[with-other-apps]]
```

### Reference

```toctree
[[reference/blocks/index]]
[[reference/cpp-api]]
[[reference/python-julia-api]]
[[reference/station-files]]
[[reference/interface]]
[[reference/shortcuts]]
[[reference/commands]]
[[reference/settings]]
[[reference/run-settings]]
[[reference/formats]]
[[reference/messages]]
[[troubleshooting]]
[[release-notes]]
```

### For developers

```toctree
[[technical/index]]
```
