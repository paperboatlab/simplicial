# Simplicial overview

Control and simulation with block diagrams: the flow, what it controls and the results in one window.

A *flow* is a block diagram that runs: blocks for signals, controllers, filters and plots, joined by wires. It runs on a *station*, the program that brings the blocks and the thing you work on: a cart with a pole, a tank, a robot, a camera. Stations come with the examples and with packages. You can also write one in Python, Julia or C++, or make one from a model in [Articula](pb:articula/index). While a flow runs you see the station move and its signals on plots. What you keep goes on to the other apps: [Julix](pb:julix/index) reads the results, and a [Malachite](pb:malachite/index) note shows them.

![Simplicial with a cart and its pole in 3D at the left, a block diagram at the right and plots below.](shots/simplicial-overview-window-light.webp)

*The example Cart-Pole: the station at the left, the flow that keeps the pole upright, and the Board with its plots.*

## Topics

| Topic | What you do there |
| --- | --- |
| [[guides/write/index\|Write flows]] | Add blocks, wire them, give them values and variables, and group them |
| [[guides/run/index\|Run flows]] | Run and replay a flow, choose how it is computed, and add toolkits with more blocks |
| [[guides/see-results/index\|See results]] | Read plots, arrange the Board, watch the station move, and keep the data |
| [[guides/stations/index\|Write stations]] | Make blocks and objects of your own in Python, Julia or C++, or from a Modelica model, and draw them from CAD files |
| [[guides/organise/index\|Organise your work]] | Keep flows with their stations, in folders and hubs |
| [[guides/share/index\|Share flows]] | Work on a flow together, and pass on flows, blocks and stations as packages |
| [[with-other-apps\|Work with other apps]] | Run a model from Articula, tune a controller in Julix, show a flow in a note |

## Featured examples

| ![A control loop of nine blocks, and two plots: a motor's speed that reaches 100 without overshoot, and its voltage.](shots/simplicial-closed-loop-control-board-plain-light.webp) | ![A water tank in 3D, a flow with a PID and a block called Tank, and a plot in which the level reaches 0.6.](shots/simplicial-python-tank-station-flow-plain-light.webp) | ![A step flow with the block that is running outlined, and a Board with a button, a lamp and a plot that climbs in steps.](shots/simplicial-filling-sequence-result-plain-light.webp) |
| --- | --- | --- |
| **[[tutorials/closed-loop-control\|Tune a motor controller]]** | **[[tutorials/python-tank-station\|Make a tank station in Python]]** | **[[tutorials/filling-sequence\|Run a filling sequence]]** |
| Make a motor fast and calm with the voltage its battery has, and let it hold its speed under a load. | Write a water tank of your own, with a picture in 3D, and control its level. | Fill bottles portion by portion, one bottle for each press of a button. |

[[tutorials/index|Tutorials and examples]] has all of them, with the examples that come with Paperboat: ten stations, among them a cart that balances a pole, a robot, a wind tunnel and a synthesizer, and five examples on methods of control.

## Related information

- [[getting-started|Getting started with Simplicial]]
- [[concepts/index|Concepts]]: what a flow, a station and a run are
- [[reference/blocks/index|Blocks]]: every block, by toolkit
- [Paperboat overview](pb:paperboat/index): what all the apps have in common
