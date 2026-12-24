# Getting started with Simplicial

Simplicial is the Paperboat app for control and simulation with block diagrams. You wire blocks into a flow, run it, and see its signals on plots in the same window.

On this page you run a first flow, build a speed controller for a motor, make it faster and save it. It takes about 15 minutes.

> [!note] Picture: simplicial-getting-started-window
> **Shows:** the whole window with the motor flow of this page after its last run: the flow above, the Board with the Scope below, the Variables card at the right.
> **State:** a folder `motor` with `motor-speed.psf` (beside this page) in it; that flow open, `kp` 0.4 and `ki` 0.8 set on the PID; the view **Commander**; run once with Ctrl R; the flow fitted into its panel; nothing selected; the pointer on the run controls, so that they are open.
> **Labels:** 1 the menu bar, 2 the folder's name, 3 the switch Navigator, Commander, Lookout, 4 the Flow panel, 5 the Board panel, 6 the Variables card, 7 the run controls
> **Crop:** the whole window.
> **Alt:** The Simplicial window with a flow of five blocks above, a plot of a motor's speed below it, and the run controls at the foot.
> **Caption:** The flow at the end of this page: a controller brings a motor to its speed.

## The Simplicial window

The numbers are those in the picture.

1. **Menu bar.** Every command, with its key.
2. **Folder.** The folder or [hub](pb:paperboat/concepts/hubs) you work in. Click it to open another one.
3. **Views.** **Navigator** shows one page at a time. **Commander** shows them together, as in the picture. **Lookout** gives the whole window to the Board.
4. **Flow.** The canvas with your blocks and wires.
5. **Board.** The plots and instruments of the flow.
6. **Variables.** Values with a name, for blocks to share.
7. **Run controls.** Run, stop and replay. They open when you point at them.

There is one more page, **Station**. It shows the objects a flow works on, such as a cart or a robot arm, in 3D. The flows on this page have none.

## Install and open Simplicial

In the Paperboat Launcher, choose **Apps** and press **Install** on the card of Simplicial. In a terminal, this does the same:

```sh
paperboat app install simplicial
```

Then press **Open** on the card. Simplicial asks for a *station*: the program that holds the blocks and computes the flow. A station can be a cart, a robot or your own code. The one called **scratchpad** is built in and has the blocks you need here, so choose that one in the list.

A flow with two blocks opens: a [[reference/blocks/signal/sine|Sine]] wired to a [[reference/blocks/board/graph|Graph]].

## Run a flow

1. Press {kbd}`Ctrl R`.
2. Choose **Commander** at the top right.

The run controls at the foot of the window say `10.0 s`: the flow ran for ten seconds of its own time, which takes the computer a moment. The Board shows the result, ten periods of a sine wave. A block that shows something, such as the Graph, has its instrument on the Board.

## Build a speed controller

Now build something of your own. A motor turns at 20 rad/s for each volt it gets, and it needs a moment to follow a change. You want it at 100 rad/s. The controller compares the wanted speed with the real one and sets the voltage from the difference.

![[motor-speed.psf]]

*The flow you build: the wanted speed, the difference, the controller, the motor and a Scope that plots both speeds.*

### Add the blocks

1. Click the canvas, press {kbd}`Ctrl A` and then {kbd}`Delete`. The canvas is empty.
2. Double-click the canvas at the left. A search opens.
3. Type `step` and press {kbd}`Enter`. The [[reference/blocks/signal/step|Step]] block stands where you clicked.
4. In the same way add a [[reference/blocks/math/sum|Sum]], a [[reference/blocks/continuous/pid|PID]], a [[reference/blocks/continuous/transfer_fn|Transfer function]] and a [[reference/blocks/board/scope|Scope]], each to the right of the one before.

### Set their values

Double-click a block to open its settings, type the value and press {kbd}`Enter`. Click the empty canvas when you are done.

| Block | Setting | Value | What it means |
| --- | --- | --- | --- |
| Step | `value` | `100` | The wanted speed in rad/s. It jumps there at 1 s |
| Sum | `signs` | `+-` | The first input minus the second |
| PID | `kp` | `0.1` | Volts for each rad/s that is missing |
| PID | `ki` | `0.2` | Volts that add up for as long as speed is missing |
| Transfer function | `num` | `400` | The motor, above the fraction bar |
| Transfer function | `den` | `1 12 20` | The motor, below the fraction bar: $s^2 + 12s + 20$ |

The Transfer function block now shows the motor as a formula:

$$G(s) = \frac{400}{s^2 + 12\,s + 20}$$

### Wire them

Drag from the output at the right of a block to an input at the left of another one. The input grows and shows its name while you are over it. The flow needs six wires:

| From | To | It carries |
| --- | --- | --- |
| Step | Sum, first input | The wanted speed |
| Sum | PID | The difference |
| PID | Transfer function | The voltage |
| Transfer function | Sum, second input | The speed, back to the start: this closes the loop |
| Step | Scope, first input | The wanted speed, for the plot |
| Transfer function | Scope, second input | The speed, for the plot |

One output can feed several inputs. A dot marks the place where a wire branches.

## Run it

Press {kbd}`Ctrl R` again. The Scope on the Board has two lines: the wanted speed, which jumps from 0 to 100 at 1 s, and the motor's speed, which follows it. The motor passes 90 rad/s after 0.47 s, goes over the mark by less than 2 rad/s, and stays at 100.

## Make it faster

Double-click the PID, set `kp` to `0.4` and `ki` to `0.8`, and run once more.

> [!note] Picture: simplicial-getting-started-result
> **Shows:** the Scope of the motor flow after the change: the speed shoots over the wanted 100 rad/s and settles.
> **State:** `motor-speed.psf` with `kp` 0.4 and `ki` 0.8 on the PID, run once, in **Lookout**; the Scope zoomed to 0 to 4 s.
> **Crop:** the Scope on the Board, with its keys.
> **Alt:** A Scope with two lines: a step to 100, and a speed that overshoots to about 126 before it settles.
> **Caption:** With four times the gain the motor answers sooner and overshoots.

The motor now passes 90 rad/s after 0.16 s, three times as soon. It also shoots over to 126 rad/s before it settles, and the controller asks for 40 V at the start where it asked for 10 V before. More gain buys speed and costs overshoot and voltage. [[tutorials/closed-loop-control|Tune a motor controller]] goes on from here and finds a setting between the two.

## Save the flow

Press {kbd}`Ctrl S`, choose a folder and call the flow `motor-speed.psf`. The file holds the blocks, their values, the wires and the layout of the Board. The folder you chose is now the one you work in, and its name stands beside the menus. Next time, open the flow with {menu}`File > Open file…`.

## Next steps

| To | Read |
| --- | --- |
| Go on with the motor | [[tutorials/closed-loop-control\|Tune a motor controller]] |
| Look at finished flows, from a thermostat to a robot | [[tutorials/index\|Tutorials and examples]] |
| Learn to build larger flows | [[guides/write/index\|Write flows]] |
| Simulate something of your own in Python, Julia or C++ | [[guides/stations/index\|Write stations]] |
| Understand what a station and a run are | [[concepts/index\|Concepts]] |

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
