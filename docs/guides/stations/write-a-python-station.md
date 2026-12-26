# Write a station in Python

A station in Python is a folder with one file of code and two short text files. This page builds one: a tank with a hole in its floor, and a valve that lets water in. The pages on [[guides/stations/write-a-julia-station|Julia]] and [[guides/stations/write-a-cpp-station|C++]] build the same tank, so you can compare the languages.

![[guides/stations/fill.psf]]

*The finished station's flow. A number opens the valve, and a Graph shows the level of the water.*

The valve is a *block*: it computes an output from its input. The tank is an *object*, a thing of the station that has a state of its own and that the Station page draws. Its state is the level $h$. Water comes in with the flow $q$ and runs out through the hole, and the higher it stands, the faster it runs. With $A$ for the area of the floor, $a$ for the area of the hole and $g$ = 9.81 m/s², that is

$$A\,\frac{dh}{dt} = q - a\sqrt{2\,g\,h}$$

## Write the block

Make the folder with `paperboat new tank --python`. Then replace everything in `tank/station.py` with this:

```python
import math

import paperboat_runtime as pb


class Valve:
    """A block: an opening from 0 to 1 becomes a flow of water."""

    def __init__(self, max_flow=0.05):
        self.max_flow = max_flow

    def step(self, ctx, inputs):
        opening = min(max(inputs.get("opening", 0.0), 0.0), 1.0)
        return {"flow": self.max_flow * opening}


pb.register("valve", Valve, definition={
    "label": "Valve",
    "inputs": ["opening"],
    "outputs": [{"id": "flow", "unit": "m³/s"}],
    "params": [{"id": "max_flow", "default": 0.05, "unit": "m³/s"}],
})
```

At the start of each run, Simplicial makes a `Valve` and passes it the parameters by name. In every step it calls `step` with the values at the inputs, and `step` returns a value for each output. An input without a wire is missing from `inputs`, so the code asks for it with `get` and a 0.

`pb.register` gives the class a type name, here `valve`. The definition says what people see of it: the label, the ports, and the parameters with their units.

## Write the object

Add the tank at the end of the file:

```python
class Tank:
    """An object: water comes in at the top and runs out through a hole in the floor."""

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


pb.register("tank", Tank, definition={
    "base": "model",
    "label": "Tank",
    "props": [
        {"id": "area", "default": 0.5, "unit": "m²"},
        {"id": "outlet", "default": 0.01, "unit": "m²"},
        {"id": "start", "default": 0.0, "unit": "m"},
    ],
    "block": {
        "label": "Tank",
        "inputs": [{"id": "inflow", "unit": "m³/s"}],
        "outputs": [{"id": "level", "unit": "m"}],
    },
})
```

`"base": "model"` says that the object has equations. The solver of the run integrates them, as an object doesn't choose one of its own, and Simplicial calls these methods:

| Method | When | What it returns |
| --- | --- | --- |
| `initial` | At the start of a run | The state, as a list of numbers: here the level alone |
| `derivatives` | Several times in a step | How fast each number of the state changes |
| `read` | In every step | A value for each output |
| `entities` | For each picture | The shapes to draw: the water and four posts, with `y` pointing up |

`props` are the properties of the tank, which you change on the [[guides/write/edit-station-objects|Station page]]. `block` describes the block that stands for the tank in a flow.

## Describe the station

`descriptor.toml` says which blocks people can choose from, which objects the station has, and which flow it starts with. Replace everything in it with this:

```toml
domain = "tank"
import = ["base", "signal", "board"]

[station]
objects = [{ id = "tank", type = "tank" }]

[graph]
nodes = [
  { id = "opening", type = "constant", params = { value = 0.8 }, pos = [0, 0] },
  { id = "valve", type = "valve", pos = [200, 0] },
  { id = "tank", type = "tank", pos = [440, 0] },
  { id = "level", type = "graph", pos = [680, 0] },
]
edges = [
  { from = ["opening", "y"], to = ["valve", "opening"] },
  { from = ["valve", "flow"], to = ["tank", "inflow"] },
  { from = ["tank", "level"], to = ["level", "in"] },
]
```

`import` names the [[reference/blocks/index|toolkits]] whose blocks the station offers beside its own. The continuous and discrete blocks, such as the PID, come along by themselves. The object and its block have the same `id`: this is how the block `tank` knows which tank it stands for.

A tank fills slowly, so give the run two minutes. In `station.toml`, replace the lines under `[run]`, and add where the camera of the Station page stands:

```toml
[run]
duration = 120.0
dt = 0.1

[view]
mode = "3d"
camera = { eye = [1.6, 1.3, 2.2], target = [0, 0.45, 0] }
```

## Run it

Start the station with `paperboat run tank`, choose **tank** in the window and press {kbd}`Ctrl R`. The water rises quickly at first, then slower and slower. After two minutes it stands at 0.81 m, where as much runs out as comes in.

![A water tank in 3D at the left, and at the right a flow with the blocks Valve and Tank.](../../shots/simplicial-stations-tank-light.webp)

*A station written in Python: it draws a water tank (1) and adds a block for it to the flow (2).*

Now set the Constant to `0.4` and run again. Half the water gives a quarter of the level, 0.20 m, because the outflow grows with the square root of the level:

![[guides/stations/fill.csv]]

*The level in metres over 120 s, with the valve open to 0.8 and to 0.4.*

## Use a package

The modules that belong to Python are there. Add others once, for example numpy:

```sh
paperboat addon add python-package numpy
```

With it, the valve can follow a curve that somebody has measured. Import numpy at the top of `station.py` and write the curve below it:

```python
import numpy as np

OPENINGS = [0, 0.25, 0.5, 1]
FLOWS = [0, 0.005, 0.02, 0.05]
```

The last line of `step` now looks the flow up:

```python
        return {"flow": np.interp(opening, OPENINGS, FLOWS)}
```

After {menu}`Run > Restart station`, an opening of 0.8 lets in 0.038 m³/s in place of 0.040, and the level ends at 0.73 m.

A package belongs to your computer, not to the station. Whoever gets the station adds the package too.

## Find a mistake

When the code fails, the run stops. The Console names the block and the reason, with the file and the line: *valve: KeyError: 'openning' (station.py, line 13)*. The terminal shows the code of that line too:

```text
[tank] [valve] Traceback (most recent call last):
[tank]   File "/work/project/station.py", line 13, in step
[tank]     opening = min(max(inputs["openning"], 0.0), 1.0)
[tank]                       ~~~~~~^^^^^^^^^^^^
[tank] KeyError: 'openning'
```

Correct it, restart the station and run again.

`pb.log` writes a line of your own to the Console, with the name of the block in front. This one, in `step`, is marked as a warning:

```python
        if ctx["t"] == 0 and inputs.get("opening", 0.0) > 1:
            pb.log("the opening is more than 1", "warn")
```

`ctx` tells the block about the step: `ctx["t"]` is the time, `ctx["dt"]` the length of the step.

## Tips

- A block can keep values in `self` from one step to the next, such as the last input. Every run starts with new blocks.
- A long station can be several files. `import pumps` finds `pumps.py` in the station's folder.
- Each step calls your code once for each block. When a run is slow, try a longer `dt` first.
- In place of a box, the scene can draw a real part from an STL file or another CAD export: [[guides/stations/draw-a-cad-part|Draw a CAD part]].

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *the run's solver integrates it now: delete the word "rk4"* | The object names a solver. Delete the word: [[guides/run/change-run-settings#flows-and-stations-that-choose-a-solver\|Flows and stations that choose a solver]]. |
| *no block type "valv" in this catalog* | `descriptor.toml` uses a type that `station.py` doesn't register, or a toolkit is missing from `import`. |
| *tank (tank) has no input "infow"* | A wire in `descriptor.toml` names a port that the definition doesn't have. |
| *unexpected keyword argument 'maxflow'* | The definition and `__init__` spell a parameter differently. |
| *outputs must be a dict of port: value* | `step` returned a number. Return `{"flow": …}`. |
| *type must be array, but is number* | `derivatives` returned a number. Return a list, also for one state. |
| *valve gives "flwo", an output that its definition doesn't have (flow?)* | `step` returns a name that isn't among the outputs. For an object, such as the tank, it is `read`. The word in brackets is the nearest one. |
| *Read-only file system* | The code can read the files of the station's folder, and write none. |
| The text of `print` doesn't appear | It goes to the log of the runtime. Use `pb.log`. |

## See also

- **Topics:** [[guides/stations/draw-a-cad-part|Draw a CAD part]], [[guides/stations/check-a-station|Check a station]], [[guides/share/pack-a-station|Pack a station]]
- **Tutorials:** [[tutorials/python-tank-station|Make a tank station in Python]]
- **Concepts:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Reference:** [[reference/python-julia-api|Python and Julia API]], [[reference/station-files|Station files]]
