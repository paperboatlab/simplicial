# Tutorials and examples

Worked tutorials to build along with, and finished examples to open, run and change.

A tutorial builds one thing from start to end, and its picture shows the result. Each takes 20 to 30 minutes. Do [[getting-started|Getting started with Simplicial]] first: they build on what you learn there.

## Tutorials

| ![A control loop of nine blocks, and two plots: a motor's speed that reaches 100 without overshoot, and its voltage.](../shots/simplicial-closed-loop-control-board-plain-light.webp) | ![A water tank in 3D, a flow with a PID and a block called Tank, and a plot in which the level reaches 0.6.](../shots/simplicial-python-tank-station-flow-plain-light.webp) | ![A step flow with the block that is running outlined, and a Board with a button, a lamp and a plot that climbs in steps.](../shots/simplicial-filling-sequence-result-plain-light.webp) |
| --- | --- | --- |
| **[[tutorials/closed-loop-control\|Tune a motor controller]]** | **[[tutorials/python-tank-station\|Make a tank station in Python]]** | **[[tutorials/filling-sequence\|Run a filling sequence]]** |
| Limit the voltage, compare three gains, and keep the speed steady when a load comes. | Write a water tank with a picture in 3D and a block of its own, and control its level. | Fill a bottle portion by portion until it is full, and begin the next one with a button. |

```toctree hidden
[[tutorials/closed-loop-control]]
[[tutorials/python-tank-station]]
[[tutorials/filling-sequence]]
```

## Examples

Fifteen examples come with Paperboat. Press {kbd}`Ctrl K`, type the name of one and press {kbd}`Enter` to open it, then {kbd}`Ctrl R` to run it. An example is read-only. Its **Copy to a folder…** key makes a copy you can change. [[guides/write/open-an-example|Open an example]] says more.

### Stations

Ten bring a station of their own, from a room with a heater to a train's pantograph.

| ![A living room in 3D with a glowing heater, beside a flow of six blocks.](../shots/simplicial-examples-smart-thermostat-light.webp) | ![A cart with a leaning pole on a rail, in 3D.](../shots/simplicial-examples-cart-pole-light.webp) | ![A small island with palm trees in the sea.](../shots/simplicial-examples-low-poly-island-light.webp) |
| --- | --- | --- |
| **01 Smart Thermostat** | **02 Cart-Pole** | **03 Low Poly Island** |
| A heater switches on and off to keep a room at 21 °C. A first signal flow, with a Scope and variables. | Two PID blocks move a cart so that its pole stays upright. Variables with formulas, and equations the solver integrates. | A flow that computes once and builds an island from noise. Wires that carry lists and tables. |
| ![A bar machine in 3D with six bottles above a glass and a tray; one valve is open and lit green.](../shots/simplicial-examples-cocktail-barista-light.webp) | ![A small lander with a burning engine above the ground of the moon.](../shots/simplicial-examples-rover-lander-light.webp) | ![An orange robot arm in 3D that carries a box from a conveyor to a pallet.](../shots/simplicial-examples-robot-light.webp) |
| **04 Cocktail Barista** | **05 Rover Lander** | **06 Robot Pick-and-Place** |
| A step flow pours a drink you choose on the Board. Groups, a subsystem, and a key that stops everything. | Let the autopilot land, or press {kbd}`P` and land by hand with {kbd}`W`, {kbd}`A` and {kbd}`D`. Keys that work as blocks. | A robot takes parts from a conveyor and stacks them on a pallet. Steps in a loop, and steps side by side. |
| ![The outline of a tilted airfoil, with lines that show how the air flows round it.](../shots/simplicial-examples-airfoil-light.webp) | ![An air hockey table in 3D and three pictures of the puck found by the flow.](../shots/simplicial-examples-air-hockey-light.webp) | ![A Board with a Scope that draws six waves, and a loudspeaker.](../shots/simplicial-examples-synth-light.webp) |
| **07 Airfoil CFD** | **08 Air Hockey Tracker** | **09 Modular Synth** |
| Air flows round a wing at an angle you choose, with its lift and drag. Variables you change during a run. | A flow finds a puck in camera pictures and follows it. Wires that carry images, with the optional toolkit `opencv`. | Six voices you can see and hear. Wires that carry vectors, and the Speaker block. |
| ![A train roof with a pantograph in 3D, and the plot of the contact force.](../shots/simplicial-examples-pantograph-light.webp) |  |  |
| **10 Train Pantograph** | | |
| A controller holds a train's pantograph against its wire with an even force. Recorded signals played back. | | |

The examples in C++ are 02, 08, 09 and 10; the others are in Python. A C++ example is built on your computer when you first start it.

### Control examples

Five examples each show a method of control. They need the toolkit `control`, which `paperboat package install control` installs: [[guides/run/install-toolkits|Install a toolkit]]. Each has a `README.md` with its numbers and something to try, which comes with your copy. Four are flows on the built-in blocks and the toolkit, and the pendulum brings a station of its own.

A control example has its flows as files. When the window asks for a station, choose **scratchpad**, and open a flow from the list of files, {kbd}`Ctrl Shift E`.

> [!note] Picture: simplicial-examples-motor-speed
> **Place:** table *Control examples*, column 1.
> **Shows:** the result of the example.
> **State:** a copy of the example `ctl-01-motor-speed`, `motor-speed.psf` open, run.
> **Crop:** the speed plot on the Board, 16:10.
> **Alt:** A plot of a motor's speed that reaches 1 with a small overshoot and dips when the load comes.

> [!note] Picture: simplicial-examples-motor-position
> **Place:** table *Control examples*, column 2.
> **Shows:** the result of the example.
> **State:** a copy of `ctl-02-motor-position`, `2-cascade.psf` open, run.
> **Crop:** the position plot on the Board, 16:10.
> **Alt:** A plot of a motor's position that reaches its target without overshoot and hardly moves when the load comes.

> [!note] Picture: simplicial-examples-tank-level
> **Place:** table *Control examples*, column 3.
> **Shows:** the result of the example.
> **State:** a copy of `ctl-03-tank-level`, `1-on-off.psf` open, run.
> **Crop:** the level plot on the Board, 16:10.
> **Alt:** A plot of a tank's level that goes up and down between 0.9 and 1.1 m.

> [!note] Picture: simplicial-examples-heater-dead-time
> **Place:** table *Control examples*, column 1, the second row of pictures, above **Control 04**.
> **Shows:** the result of the example.
> **State:** a copy of `ctl-04-heater-dead-time`, `1-pi.psf` open, run.
> **Crop:** the temperature plot on the Board, 16:10.
> **Alt:** A plot of a temperature that swings widely around its set point.

> [!note] Picture: simplicial-examples-pendulum
> **Place:** table *Control examples*, column 2, the second row of pictures, above **Control 05**.
> **Shows:** the result of the example.
> **State:** a copy of `ctl-05-pendulum`, `1-state-feedback.psf` open, not run.
> **Crop:** the 3D view of the Station page, 16:10.
> **Alt:** A cart on a rail with a pendulum standing on it, in 3D.

| **Control 01 Motor Speed** | **Control 02 Motor Position** | **Control 03 Tank Level** |
| --- | --- | --- |
| A PI holds the speed of a DC motor, with the gains that [[guides/run/tune-a-pid\|Tune]] finds. A Lead-lag feeds the load forward. | The position of the same motor, under one PID and then under two loops, one inside the other. | A tank's level held by a valve that is only open or shut, and then by a PI. |
| **Control 04 Heater with a Dead Time** | **Control 05 Pendulum on a Cart** | |
| A sensor far down a pipe: a PI alone never settles, and a Smith predictor does. | A pendulum held upright by state feedback, designed in [Julix](pb:julix/index), and then with a Kalman filter. |  |

## Related information

- [[guides/write/open-an-example|Open an example]]: where examples come from, and how to copy one
- [[guides/stations/index|Write stations]]: how the code of a station works
- [Tutorials and examples](pb:paperboat/tutorials/index) in the Paperboat guide: work that crosses the apps
