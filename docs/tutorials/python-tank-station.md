# Make a tank station in Python

You write a water tank of your own: its equation in a few lines of Python, then its picture in 3D. After that you build a controller in the window, which fills the tank to the level you ask for and keeps it there. It takes about half an hour.

> [!note] Picture: simplicial-python-tank-station-flow
> **Shows:** the finished station after a run: the tank in 3D with its water, and the flow with the controller.
> **State:** the station `tank` and the flow at the end of this page, in the view Commander; run once with Ctrl R; nothing selected; the flow fitted into its panel.
> **Labels:** 1 the tank, 2 the controller, 3 the level over time
> **Place:** here. Also in `tutorials/index.md`, table *Tutorials*, column 2, and in `index.md`, table *Featured examples*, column 2.
> **Crop:** the Station, Flow and Board panels, 16:10.
> **Alt:** A water tank in 3D, a flow with a PID and a block called Tank, and a plot in which the level reaches 0.6.
> **Caption:** The station of this page: your own code draws the tank (1), a controller (2) sets the inflow, and the level (3) goes to 0.6 m.

You need Simplicial and a terminal. Paperboat has a Python of its own, which it downloads when a Python station starts for the first time.

## Make the station

In a terminal, go to a folder of your choice and type:

```sh
paperboat new tank --python
```

The folder `tank` now holds a small station that runs. You will change three of its files: `station.py`, the code; `descriptor.toml`, which says what the window shows; and `station.toml`, which says how long a run is.

## Write the equation

Water comes in with the flow $q$ and runs out through a hole in the floor. The higher it stands, the faster it runs out. With $h$ for the level, $A$ for the area of the floor and $a$ for the area of the hole, that is

$$\frac{dh}{dt} = \frac{q - a\sqrt{2\,g\,h}}{A}$$

Replace everything in `station.py` with this:

```python
import math

import paperboat_runtime as pb


class Tank:
    def __init__(self, area=0.5, outlet=0.01, start=0.0):
        self.area = area
        self.outlet = outlet
        self.start = start

    def initial(self):
        return [self.start]

    def derivatives(self, t, x, inputs):
        inflow = inputs.get("inflow", 0.0)
        outflow = self.outlet * math.sqrt(2 * 9.81 * max(x[0], 0.0))
        return [(inflow - outflow) / self.area]

    def read(self, x):
        return {"level": x[0]}


pb.register("tank", Tank, definition={
    "base": "model",
    "label": "Tank",
    "props": [
        {"id": "area", "default": 0.5, "unit": "m²"},
        {"id": "outlet", "default": 0.01, "unit": "m²"},
        {"id": "start", "default": 0.0, "unit": "m"},
    ],
    "block": {"label": "Tank", "inputs": ["inflow"], "outputs": ["level"]},
})
```

The tank is an *object*, a thing of the station with a state of its own. Its state `x` is a list with one number, the level. `initial` says where the level begins. `derivatives` is the equation: how fast the level changes. `read` says what the tank shows to others. The steps in time are the work of Simplicial's solver, which calls `derivatives` as often as it needs.

The definition below the class gives the tank its three properties, and a block with an input and an output.

Next comes `descriptor.toml`. It puts the tank into the station and says which flow the station begins with. Replace everything in it:

```toml
domain = "tank"
import = ["base", "signal", "math", "board"]

[station]
objects = [{ id = "tank", type = "tank" }]

[graph]
nodes = [
  { id = "setpoint", type = "constant", params = { value = 0.03 }, pos = [0, 0] },
  { id = "tank", type = "tank", pos = [440, 0] },
  { id = "level", type = "scope", pos = [700, 0] },
]
edges = [
  { from = ["setpoint", "y"], to = ["tank", "inflow"] },
  { from = ["tank", "level"], to = ["level", "a"] },
]
```

A tank takes a while to fill. In `station.toml`, replace the line under `[run]`:

```toml
[run]
duration = 60.0
dt = 0.1
```

Start the station:

```sh
paperboat run tank
```

Open Simplicial, choose **tank** in the list and **Commander** at the top right, and press {kbd}`Ctrl R`. In one minute the level climbs to 0.45 m, where it hardly rises any more. The equation agrees. The level rests when as much water runs out as comes in, which is at a height of $q^2 / (2\,g\,a^2)$. For the 0.03 m³/s of the Constant that is 0.459 m.

## Draw the tank

The Station panel is still empty, because the tank has no shape. Add this method to the class, below `read`:

```python
    def entities(self, id, z, x):
        side = math.sqrt(self.area)
        level = max(x[0], 0.001)  # an empty tank still draws a thin sheet
        shapes = [{"id": f"{id}/water", "shape": "box", "color": "#0ea5e9",
                   "pos": [0, level / 2, z], "size": [side, level, side]}]
        for a in (-1, 1):
            for b in (-1, 1):
                shapes.append({"id": f"{id}/post-{len(shapes)}", "shape": "box",
                               "color": "#64748b", "size": [0.04, 1, 0.04],
                               "pos": [a * side / 2, 0.5, z + b * side / 2]})
        return shapes
```

It returns the shapes to draw, in metres: a blue box as high as the water, and at its corners four posts of 1 m. `y` points up, and `pos` is the middle of a box, so the water's is at half the level. `z` is the place in depth that the station gives each object, to keep them apart.

Then bring the camera close to the tank. Add this to `station.toml`, below the lines of `[run]`:

```toml
[view]
mode = "3d"
camera = { eye = [1.6, 1.3, 2.2], target = [0, 0.45, 0] }
```

A station reads its files when it starts, so choose {menu}`Run > Restart station`. Run again, and press the play key beside **Run** to watch the water rise between the posts.

## Control the level

Until now you set the inflow, and the level followed from it. Now you ask for a level, and a controller finds the inflow.

![[tutorials/tank-level.psf]]

*The flow you build. The Sum compares the level with the setpoint, and the PID makes an inflow from the difference.*

1. Press {kbd}`Alt 2`. The Flow gets the whole window.
2. Press **Add block**, type `pid`, and drag the card of the [[reference/blocks/continuous/pid|PID]] onto the wire, close to the tank.
3. In the same way, drag a [[reference/blocks/math/sum|Sum]] onto the wire between the Constant and the PID.
4. Double-click the blocks to open their settings, and type these values:

   | Block | Setting | Value | What it means |
   | --- | --- | --- | --- |
   | Constant | `value` | `0.6` | The level you ask for, in metres |
   | Sum | `signs` | `+-` | The setpoint minus the level |
   | PID | `kp` | `0.2` | 0.2 m³/s of water for each metre that is missing |
   | PID | `u_max` | `0.05` | The valve lets in no more than this. `u_min` stays at 0, because it can't take water out |

5. Draw a wire from `level` of the tank to the lower input of the Sum, and another from the Constant to the lower input of the Scope.

Run the flow. The level rises faster than before, but it stops at 0.45 m, 15 cm too low. This controller gives an inflow only as long as something is missing, and at this level the missing 15 cm make just the 0.03 m³/s that run out.

Now set `ki` of the PID to `0.03` and run again. This part adds up what is missing over time, so the inflow grows until nothing is missing. After about 19 s the level is within 1 cm of the setpoint, and it stays there:

![[tutorials/tank-level.csv]]

*The level in metres over 60 s, with `ki` at 0 and at 0.03, and the setpoint.*

Press {kbd}`Ctrl S` and save the flow as `level.psf` in the folder `tank`. From now on, this opens it together with its station:

```sh
paperboat open tank/level.psf
```

## Make the hole larger

A real hole wears out with time. Press {kbd}`Alt 1` and click the tank to open its properties, set **outlet** to `0.012`, and run again. The level reaches 0.6 m all the same, a few seconds later. Without the controller, the inflow that used to hold 0.6 m would now hold only 0.42 m.

## Check it and pack it

A station carries a test: the flow it begins with, and in `expected.json` the result that this flow should have. The file still has the result of the station that you started from. Give it the one of the tank:

```json
{
  "run": "station.py",
  "status": "done",
  "signals": { "level": [0.452, 0.001] }
}
```

The level should end at 0.452 m, give or take 1 mm. Now let Paperboat compare:

```text
$ paperboat check tank
station "tank" (0.1.0, python):
  [ok] manifest: format 0, descriptor.toml, python (0.03s)
  [ok] catalog: 89 blocks, 1 station objects (0.72s)
  [ok] smoke: protocol smoke test passed on port 18765 (1.40s)
  [ok] golden: expected.json matched (1.10s)
[ok] station verification passed (all steps)
```

Run it whenever you have changed the code. When you are content with the tank, `paperboat pack tank` makes one file of it, `tank-0.1.0.pst`, which anybody with Simplicial can open.

## See also

- **Topics:** [[guides/stations/write-a-python-station|Write a station in Python]], [[guides/stations/check-a-station|Check a station]], [[guides/share/pack-a-station|Pack a station]]
- **Tutorials:** [[tutorials/closed-loop-control|Tune a motor controller]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]]
- **Reference:** [[reference/python-julia-api|Python and Julia API]], [[reference/station-files|Station files]]
