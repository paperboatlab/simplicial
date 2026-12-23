# Getting started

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

> [!note] Screenshot placeholder: simplicial-getting-started-window
> **Shows:** the whole Simplicial window in Navigator, on the Flow page.
>
> **State:** the control loop of this page built and run once.
>
> **Label:** 1 the menu bar, 2 the page rail, 3 the Flow canvas, 4 Add block, 5 the Variables card, 6 the run controls.
>
> **Crop:** whole window 1440x900. Light and dark.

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

> [!note] Screenshot placeholder: simplicial-getting-started-result
> **Shows:** the Flow page with the finished loop and the Scope's two traces.
>
> **State:** the flow of this page, run once.
>
> **Label:** 1 the set value trace, 2 the output trace, 3 the feedback wire.
>
> **Crop:** whole window 1440x900. Light and dark.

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

## All the documentation

```toctree
[[index]]
[[tutorials/index]]
[[guides/write/index]]
[[guides/run/index]]
[[guides/see-results/index]]
[[guides/organise/index]]
[[guides/share/index]]
[[guides/stations/index]]
[[concepts/index]]
[[reference/index]]
[[with-other-apps]]
[[troubleshooting]]
[[release-notes]]
[[technical/index]]
```

## See also

- [[concepts/flows-and-stations|Flows and stations]]
- [[reference/shortcuts|Keyboard shortcuts]]
- [[reference/blocks|Blocks]]
