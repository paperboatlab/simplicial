# Tutorials and examples

Worked tutorials to build along with, and finished examples to open, run and change.

A tutorial builds one thing from start to end, and its picture shows the result. Each takes 20 to 30 minutes. Do [[getting-started|Getting started with Simplicial]] first: they build on what you learn there.

## Tutorials

| **[[tutorials/closed-loop-control\|Tune a motor controller]]** | **[[tutorials/python-tank-station\|Make a tank station in Python]]** | **[[tutorials/filling-sequence\|Run a filling sequence]]** |
| --- | --- | --- |
| Limit the voltage, compare three gains, and keep the speed steady when a load comes. | Write a water tank with a picture in 3D and a block of its own, and control its level. | Fill a bottle portion by portion until it is full, and begin the next one with a button. |

```toctree hidden
[[tutorials/closed-loop-control]]
[[tutorials/python-tank-station]]
[[tutorials/filling-sequence]]
```

## Examples

Ten stations come with Paperboat, from a room with a heater to a train's pantograph. Press {kbd}`Ctrl K`, type the name of one and press {kbd}`Enter` to open it, then {kbd}`Ctrl R` to run it. An example is read-only. Its **Copy to a folder…** key makes a copy you can change. [[guides/write/open-an-example|Open an example]] says more.

> [!note] Picture: simplicial-examples-smart-thermostat
> **Shows:** the example 01 Smart Thermostat: the room in 3D and the flow of its thermostat.
> **State:** the example opened with Ctrl K, its station started; the view Commander, run once, the replay paused while the heater is on (it glows).
> **Place:** table *Examples*, row 1, column 1.
> **Crop:** 16:10, the Station and Flow panels.
> **Alt:** A living room in 3D with a glowing heater, beside a flow of six blocks.
> **Caption:** none, the table has the text.

> [!note] Picture: simplicial-examples-cart-pole
> **Shows:** the example 02 Cart-Pole: the cart with its pole on the rail.
> **State:** the example opened with Ctrl K, its station started; the view Navigator, the page Station, run once, the replay paused at about 1 s with the pole leaning.
> **Place:** table *Examples*, row 1, column 2.
> **Crop:** 16:10, the scene.
> **Alt:** A cart with a leaning pole on a rail, in 3D.
> **Caption:** none, the table has the text.

> [!note] Picture: simplicial-examples-low-poly-island
> **Shows:** the example 03 Low Poly Island: the island its flow makes.
> **State:** the example opened with Ctrl K, its station started; the view Navigator, the page Station, run once, the island seen from a little above.
> **Place:** table *Examples*, row 1, column 3.
> **Crop:** 16:10, the scene.
> **Alt:** A small island with palm trees in the sea.
> **Caption:** none, the table has the text.

> [!note] Picture: simplicial-examples-cocktail-barista
> **Shows:** the example 04 Cocktail Barista: the bar and the steps of a recipe.
> **State:** the example opened with Ctrl K, its station started; the view Commander, a run at speed 1×, taken while a drink is poured, so that the block that has the path is outlined.
> **Place:** table *Examples*, row 2, column 1.
> **Crop:** 16:10, the Station and Flow panels.
> **Alt:** A bar machine in 3D beside a step flow with one outlined block.
> **Caption:** none, the table has the text.

> [!note] Picture: simplicial-examples-rover-lander
> **Shows:** the example 05 Rover Lander: the lander on its way down, seen from the side.
> **State:** the example opened with Ctrl K, its station started; the view Navigator, the page Station, the replay paused about halfway down with the engine firing.
> **Place:** table *Examples*, row 2, column 2.
> **Crop:** 16:10, the scene.
> **Alt:** A small lander with a burning engine above the ground of the moon.
> **Caption:** none, the table has the text.

> [!note] Picture: simplicial-examples-robot
> **Shows:** the example 06 Robot Pick-and-Place: the robot between the conveyor and the pallets.
> **State:** the example opened with Ctrl K, its station started; the view Navigator, the page Station, the replay paused while the arm carries a part.
> **Place:** table *Examples*, row 2, column 3.
> **Crop:** 16:10, the scene.
> **Alt:** An orange robot arm in 3D that carries a box from a conveyor to a pallet.
> **Caption:** none, the table has the text.

> [!note] Picture: simplicial-examples-airfoil
> **Shows:** the example 07 Airfoil CFD: the air around a wing in a wind tunnel.
> **State:** the example opened with Ctrl K, its station started; the view Navigator, the page Station, after a run with `alpha` 14.
> **Place:** table *Examples*, row 3, column 1.
> **Crop:** 16:10, the scene.
> **Alt:** Coloured arrows of air speed around an airfoil.
> **Caption:** none, the table has the text.

> [!note] Picture: simplicial-examples-air-hockey
> **Shows:** the example 08 Air Hockey Tracker: the table, and the camera pictures the flow works on.
> **State:** the example opened with Ctrl K, its station started, the toolkit opencv installed; the view Commander; the replay paused at about 2 s; the Board with its three camera pictures shown below.
> **Place:** table *Examples*, row 3, column 2.
> **Crop:** 16:10, the Station and Board panels.
> **Alt:** An air hockey table in 3D and three pictures of the puck found by the flow.
> **Caption:** none, the table has the text.

> [!note] Picture: simplicial-examples-synth
> **Shows:** the example 09 Modular Synth: six voices on the Scope.
> **State:** the example opened with Ctrl K, its station started; the view Lookout, run once.
> **Place:** table *Examples*, row 3, column 3.
> **Crop:** 16:10, the Board.
> **Alt:** A Board with a Scope that draws six waves, and a loudspeaker.
> **Caption:** none, the table has the text.

> [!note] Picture: simplicial-examples-pantograph
> **Shows:** the example 10 Train Pantograph: the pantograph under its wire and the force between them.
> **State:** the example opened with Ctrl K, its station started; the view Commander, run once, the replay paused at about 15 s.
> **Place:** table *Examples*, row 4, column 1.
> **Crop:** 16:10, the Station and Board panels.
> **Alt:** A train roof with a pantograph in 3D, and the plot of the contact force.
> **Caption:** none, the table has the text.

| **01 Smart Thermostat** | **02 Cart-Pole** | **03 Low Poly Island** |
| --- | --- | --- |
| A heater switches on and off to keep a room at 21 °C. A first signal flow, with a Scope and variables. | Two PID blocks move a cart so that its pole stays upright. Variables with formulas, and equations the solver integrates. | A flow that computes once and builds an island from noise. Wires that carry lists and tables. |
| **04 Cocktail Barista** | **05 Rover Lander** | **06 Robot Pick-and-Place** |
| A step flow pours a drink you choose on the Board. Groups, a subsystem, and a key that stops everything. | Let the autopilot land, or press {kbd}`P` and land by hand with {kbd}`W`, {kbd}`A` and {kbd}`D`. Keys that work as blocks. | A robot takes parts from a conveyor and stacks them on a pallet. Steps in a loop, and steps side by side. |
| **07 Airfoil CFD** | **08 Air Hockey Tracker** | **09 Modular Synth** |
| Air flows round a wing at an angle you choose, with its lift and drag. Variables you change during a run. | A flow finds a puck in camera pictures and follows it. Wires that carry images, with the optional toolkit `opencv`. | Six voices you can see and hear. Wires that carry vectors, and the Speaker block. |
| **10 Train Pantograph** | | |
| A controller holds a train's pantograph against its wire with an even force. Recorded signals played back. | | |

The examples in C++ are 02, 08, 09 and 10; the others are in Python. A C++ example is built on your computer when you first start it.

## Related information

- [[guides/write/open-an-example|Open an example]]: where examples come from, and how to copy one
- [[guides/stations/index|Write stations]]: how the code of a station works
- [Tutorials and examples](pb:paperboat/tutorials/index) in the Paperboat guide: work that crosses the apps
