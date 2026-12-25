# Draw a CAD part

A station can draw its parts from files, such as an STL file that you export from a CAD program. The Station page then shows your real machine, and its parts move with the run. This page builds a pendulum in Python whose arm comes from an STL file, and then shows the lines that draw it in Julia and C++.

## Put the file into the station

Make the station's folder with `paperboat new pendulum --python`, and a folder `meshes` in it. Download [arm.stl](https://github.com/paperboatlab/simplicial/raw/main/docs/guides/stations/arm.stl) into it, as `pendulum/meshes/arm.stl`.

The file holds the arm of a pendulum: a flat bar with a hole at the top and a round weight at the bottom. Its numbers are millimetres, and their zero point is the middle of the hole.

The zero point matters, because the scene places a part by it and turns the part about it. Before you export a part of your own, move it in the CAD program until its axis goes through the zero point.

## Draw it

The arm is an *object*, a thing of the station that has a state of its own and that the Station page draws. Its state is the angle $\varphi$ to the vertical and the speed of that angle. With $l$ for the distance from the pin to the weight, $d$ for the damping and $g$ = 9.81 m/s², the arm swings as

$$\ddot\varphi = -\frac{g}{l}\sin\varphi - d\,\dot\varphi$$

Replace everything in `pendulum/station.py` with this:

```python
import math

import paperboat_runtime as pb

PIVOT = 0.4   # m, the height of the pin above the floor
LENGTH = 0.3  # m, from the pin to the middle of the weight, as in the file


class Pendulum:
    """An object: an arm that swings on a pin."""

    def __init__(self, damping=0.3, start=60.0):
        self.damping = damping
        self.start = start

    def initial(self):
        return [math.radians(self.start), 0.0]

    def derivatives(self, t, x, inputs):
        angle, speed = x
        return [speed, -9.81 / LENGTH * math.sin(angle) - self.damping * speed]

    def read(self, x):
        return {"angle": math.degrees(x[0])}

    def entities(self, id, z, x):
        return [
            {"id": f"{id}/arm", "shape": "mesh", "src": "meshes/arm.stl",
             "scale": [0.001, 0.001, 0.001], "color": "#f59e0b",
             "pos": [0, PIVOT, z], "rot": [0, 0, x[0]]},
            {"id": f"{id}/post", "shape": "box", "color": "#64748b",
             "pos": [0, 0.22, z - 0.03], "size": [0.03, 0.44, 0.02]},
            {"id": f"{id}/pin", "shape": "cylinder", "color": "#64748b",
             "pos": [0, PIVOT, z], "size": [0.0055, 0.05, 0], "rot": [math.pi / 2, 0, 0]},
        ]


pb.register("pendulum", Pendulum, definition={
    "base": "model",
    "label": "Pendulum",
    "props": [
        {"id": "damping", "default": 0.3, "unit": "1/s"},
        {"id": "start", "default": 60.0, "unit": "deg"},
    ],
    "block": {"label": "Pendulum", "outputs": [{"id": "angle", "unit": "deg"}]},
})
```

[[guides/stations/write-a-python-station|Write a station in Python]] explains the methods of an object one by one. The picture comes from `entities`, which returns the shapes to draw. The first of them is the arm:

| Key | What it says |
| --- | --- |
| `shape` | `"mesh"`, a surface made of triangles |
| `src` | The file, as a path from the station's folder |
| `scale` | The factor that turns the numbers of the file into metres, for x, y and z. A millimetre is 0.001 m |
| `pos` | Where the zero point of the file goes: here to the pin |
| `rot` | How far the part is turned about x, y and z, in radians. x points to the right, y up and z towards you, so the arm swings about z |
| `color` | The colour of the part, because an STL file has none |

The post and the pin are shapes that the scene draws without a file. Both kinds can stand side by side.

## Describe the station

The station has one object, the pendulum, and starts with a flow that plots its angle. Replace everything in `pendulum/descriptor.toml` with this:

```toml
domain = "pendulum"
import = ["base", "board"]

[station]
objects = [{ id = "pendulum", type = "pendulum" }]

[graph]
nodes = [
  { id = "pendulum", type = "pendulum", pos = [0, 0] },
  { id = "angle", type = "graph", pos = [240, 0] },
]
edges = [{ from = ["pendulum", "angle"], to = ["angle", "in"] }]
```

In `pendulum/station.toml`, replace the lines under `[run]`, and add a camera that stands close to the arm:

```toml
[run]
duration = 10.0
speed = 1.0

[view]
mode = "3d"
camera = { eye = [0.35, 0.45, 0.85], target = [0, 0.22, 0] }
```

A `speed` of 1 lets the run take as long as the movement does, so you see the arm swing while the flow runs.

## Run it

Start the station with `paperboat run pendulum`, choose **pendulum** in the window, and press {kbd}`Alt 1` for the Station page. Press {kbd}`Ctrl R`. The arm starts 60° to the right, falls to the left and swings back, each time a little less far. Drag the scene to look at the arm from behind or from above. The Graph on the Board shows the same swings as a curve:

![[guides/stations/pendulum.csv]]

*The angle of the arm in degrees over 10 s.*

## Draw it in Julia or C++

Only the lines of the arm differ from the pages on [[guides/stations/write-a-julia-station|Julia]] and [[guides/stations/write-a-cpp-station|C++]].

In Julia, the shape is a dictionary with the same keys:

```julia
entities(p::Pendulum, id, z, x) = [
    Dict("id" => "$id/arm", "shape" => "mesh", "src" => "meshes/arm.stl",
         "scale" => [0.001, 0.001, 0.001], "color" => "#f59e0b",
         "pos" => [0, PIVOT, z], "rot" => [0, 0, x[1]]),
]
```

In C++, `scene::mesh_file` makes the shape. It takes the name, the file, the place, one scale for all three directions, the turn and the colour:

```cpp
  std::vector<paperboat::Entity> entities(const std::string& id, double z) const override {
    const paperboat::scene::Vec pin = {0, 0.4, z}, turned = {0, 0, x()[0]};
    return {paperboat::scene::mesh_file(id + "/arm", "meshes/arm.stl", pin, 0.001,
                                        turned, "#f59e0b")};
  }
```

## Export a part of your own

A CAD program keeps a part as exact surfaces, in a file of its own or as STEP or IGES. The scene draws triangles, so export the part in one of these formats:

| Format | Unit of its numbers | Colours |
| --- | --- | --- |
| STL | The file doesn't say | None: give the shape a `color` |
| OBJ | The file doesn't say | From its `.mtl` file, and from the pictures that this one names |
| PLY | The file doesn't say | One for each corner, if the program writes them |
| GLB, glTF | Metres | Its own, with pictures |

STL is enough for a part of one colour. Choose GLB for a part of several colours: it is one file that holds them all. Leave `color` out, and the part keeps the colours of its file. A `color` paints all of it.

Export each part that moves by itself into a file of its own, and return one shape for each. The frame that stands still can be one file as well, however many parts it has.

### Size

CAD programs count mostly in millimetres, and the scene in metres:

| Numbers in the file | `scale` |
| --- | --- |
| Millimetres | `[0.001, 0.001, 0.001]` |
| Centimetres | `[0.01, 0.01, 0.01]` |
| Inches | `[0.0254, 0.0254, 0.0254]` |
| Metres | Leave it out |

### Direction

In the scene y points up. In many CAD programs z does, so a part from there lies on its back. Turn it by −90° about x, and it stands: `"rot": [-math.pi / 2, 0, 0]`.

The part turns about its own axes, x first, then y, then z. After the turn about x, the other two angles still turn it about the axes that you know from the CAD program: `[-math.pi / 2, angle, 0]` swings it about the y axis of the file.

### Limits

| What | Limit |
| --- | --- |
| Size of a file, with the files that it names | 200 MB |
| Triangles in a file | 3 million |
| A picture on a surface | 8192 × 8192 pixels |
| Time to read a file | 60 s |

A CAD program can make far more triangles than anybody sees, for example of a thread. If a part is slow to appear, export it with a coarser tolerance. A file that several shapes draw, such as four equal wheels, is read once.

## Keep the files in the station

- The path in `src` starts at the station's folder and has `/` between its parts, on Windows too.
- The file has to lie in the station's folder or in a folder in it. A symbolic link, a path that leads out of the folder and a web address are refused.
- An OBJ file names an `.mtl` file with its colours, and a glTF file names its data and pictures. Keep them beside the file, or in a folder there, as the CAD program wrote them.

[[guides/share/pack-a-station|Pack the station]], and the files go along. A file that you have changed is read again after {menu}`Run > Restart station`.

## When a file can't be read

The scene then shows a box of thin lines in place of the part, and everything else as before. The Console names the file and the reason, for example *arm.stl can't be opened: it isn't in the station's folder*.

`paperboat check` finds a missing file without a window. It looks for the file of every part, and fails when one isn't there:

```text
$ paperboat check pendulum
station "pendulum" (0.1.0, python):
  [ok] manifest: format 0, descriptor.toml, python (0.05s)
  [ok] catalog: 47 blocks, 1 station objects (2.34s)
  [FAIL] smoke: ok  handshake: pendulum, 47 blocks, 3 entities, starter graph of 2 nodes
FAIL: the file of the mesh pendulum/arm, meshes/arm.stl: it isn't in the station's folder
```

The check doesn't look into the files, so a damaged one shows only in the window. When all files are there, the check goes on to the results. For these it needs the angle of the pendulum in `expected.json`, which still has the result of the station that `paperboat new` made: [[guides/stations/check-a-station|Check a station]] shows how to write it down.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *arm.stl can't be opened: it isn't in the station's folder* | The path in `src` leads to no file. Compare the spelling, capitals too. |
| *arm.stl can't be opened: it is a link, …* | Copy the file itself into the station's folder. |
| *arm.step isn't a 3D file of a kind shown here: STL, OBJ, PLY, GLB or glTF.* | Export the part in one of these formats. |
| *arm.stl is damaged or cut off.* | Export the part again. |
| *arm.ply has no triangles to show.* | The file holds only points or lines. Export the surface as a mesh. |
| *arm.stl is too large to show: …* | Export the part with a coarser tolerance. |
| *arm.glb is compressed with Draco: save it without compression to show it.* | Turn the compression off in the program that writes the file. |
| *arm.gltf needs arm.bin, which isn't there.* | Copy the second file too, or export a `.glb`, which has everything in one file. |
| *meshes/arm.obj is shown without meshes/arm.mtl* | The part is grey, because the file with its colours is missing. Copy it into the same folder. |
| *arm.stl can't be opened: the Paperboat that runs this station is too old to send it*, or in C++ *no member named 'mesh_file'* | [Update Paperboat](pb:paperboat/guides/install/update). |
| The part isn't there, and the Console says nothing | It is much too large, much too small or far away. Check `scale` first: without it, a part in millimetres is a thousand times too large. |
| The part turns about a point beside it | The zero point of the file isn't on the axis. Move the part in the CAD program and export it again. |

## See also

- **Topics:** [[guides/see-results/watch-the-station|Watch the station]], [[guides/stations/check-a-station|Check a station]], [[guides/share/pack-a-station|Pack a station]]
- **Tutorials:** [[tutorials/python-tank-station|Make a tank station in Python]]
- **Reference:** [[reference/python-julia-api#shapes|Shapes in Python and Julia]], [[reference/cpp-api|C++ API]], [[reference/station-files|Station files]]
