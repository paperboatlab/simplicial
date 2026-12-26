# Station files

A station is a folder. Its code computes, and two files describe it: `station.toml` says what the station is called and how it starts, and `descriptor.toml` says what the window shows. This page lists every entry of both.

[[guides/stations/create-a-station|Create a station]] makes a folder with both files in it. The station reads them when it starts, so choose {menu}`Run > Restart station` after a change.

## What is in the folder

| File | What it is |
| --- | --- |
| `station.toml` | Name, version and language of the station, and the length of a run |
| `descriptor.toml` | The blocks, objects and variables that people get, and the flow and the Board they start with |
| `station.py` or `station.jl` | The code of a station in Python or Julia. More files of code can lie beside it |
| `main.cpp` and `domain/` | The code of a station in C++. Every `.cpp` and `.c` file in `domain/` is compiled |
| `CMakeLists.txt` | How `paperboat build` compiles a C++ station with the tools of your own computer |
| `meshes/` | Parts that the scene draws from files, such as an STL file: [[guides/stations/draw-a-cad-part\|Draw a CAD part]]. The folder can have another name |
| `expected.json` | The result that [[guides/stations/check-a-station\|a check]] compares a run with |
| `.paperboatignore` | What stays out of [[guides/share/pack-a-station\|a package]] |
| `output/` | Where a C++ station writes its files |

## station.toml

This is the file of the tank in [[guides/stations/write-a-python-station|Write a station in Python]]:

```toml
[station]
format = 0
name = "tank"
version = "0.1.0"
language = "python"
run = "station.py"
port = 51312

[run]
duration = 120.0
dt = 0.1

[view]
mode = "3d"
camera = { eye = [1.6, 1.3, 2.2], target = [0, 0.45, 0] }

[test]
golden = "expected.json"
```

An entry that doesn't exist stops the station, and so does a value of the wrong kind. The message has the line and the name that comes nearest: *station.toml, line 10: [run] has no "duraton" (duration?)*.

### Name and start: `[station]`

| Entry | Values | Default | What it says |
| --- | --- | --- | --- |
| `format` | `0` | Must be there | The format of this file |
| `name` | Text | Must be there | What the station is called. Flows find it by this name. In C++, `main.cpp` has to say the same one |
| `version` | Such as `"0.2.0"` | `"0.1.0"` | The version that a package carries |
| `language` | `"python"`, `"julia"`, `"cpp"` | Must be there | The language of the code |
| `run` | A path | Must be there | The file with the code, such as `"station.py"`. In C++ it is the program that comes out, such as `"build/paperboat-tank"` |
| `port` | A number | 51301 | Where the station answers. The window looks for stations at the ports 51301 to 51312 |
| `descriptor` | A path | `"descriptor.toml"` | The other file |
| `toolkits` | A name, or a list | None | Toolkits that only the code uses. Those in `descriptor.toml` count without this. [[guides/stations/check-a-station\|A check]] fails on a name that Paperboat doesn't know |
| `engine` | Such as `">=0.1"` | `">=0.1"` | What the station was made for. It is shown, and nothing is refused because of it |

### The run: `[run]`

These are the station's own values for the [[reference/run-settings|run settings]]. A flow can have others.

| Entry | Values | Default | What it says |
| --- | --- | --- | --- |
| `duration` | Seconds. 0 stands for **∞**: a run goes on until somebody stops it | 10 | The length of a run |
| `dt` | Seconds | 0.01 | The clock step |
| `speed` | 1 is real time, 0 as fast as possible | 0 | The speed of a run |
| `emit_every` | A whole number, 1 or more | 4 | How many clock steps go by before the window gets the next picture of the scene and the next signals |
| `mode` | `"clock"` or `"once"` | `"clock"` | With `"once"` the flow is computed a single time, without a clock. That suits a station that draws a landscape or works out a table |
| `solver` | A name such as `"rk45"` | `"rk4"` | The [[reference/run-settings#solver\|solver]] |
| `solver_options` | A table such as `{ rtol = 1e-8 }` | The solver's own | The [[reference/run-settings#options-of-the-solver\|options of the solver]] |

`solver` and `solver_options` are for every language, the others for Python and Julia only. A C++ station sets those in `main.cpp`, as the [[reference/cpp-api|C++ API]] shows, and doesn't start when they stand here.

### The camera: `[view]`

This table says how the Station page looks at the scene when it opens. It is for Python and Julia. A C++ station has the same entries in `main.cpp`, and doesn't start when they stand here.

| Entry | Values | Default | What it says |
| --- | --- | --- | --- |
| `mode` | `"3d"` or `"2d"` | Must be there | `"2d"` looks straight at the plane of x and y, and can't be turned |
| `camera` | `{ eye, target, fov }` | From `[2, 4, 8]` to `[0, 0, 0]`, 50° | 3D: the place of the camera, the point it looks at, and how wide it sees from top to bottom, in degrees. `target` and `fov` can be left out |
| `grid` | `true`, `false` | `true` | 3D: the grid on the floor. The key **Grid** in the window counts more |
| `floor` | A height | 0 | 3D: how high the grid lies. Lower it when something hangs down from the origin |
| `center` | `[x, y]` | Must be there | 2D: the middle of the picture |
| `height` | A length | Must be there | 2D: how much of the scene is visible from top to bottom |

In 3D, y points up. A camera for a scene in 2D looks like this:

```toml
[view]
mode = "2d"
center = [0, 1]
height = 4
```

### The check: `[test]`

| Entry | Values | What it says |
| --- | --- | --- |
| `golden` | A path | The file with the expected result. Its entries are on [[guides/stations/check-a-station\|Check a station]] |

## descriptor.toml

The tank gets more here than in the guide: a variable for the valve, two sources of its own, and a Board with a large plot.

```toml
domain = "tank"
import = ["base", "signal", "board"]

[[variables]]
name = "opening"
value = 0.8
min = 0.0
max = 1.0
note = "How far the valve is open"

[[blocks]]
use = "signal/sine"
label = "Swell"
defaults = { amplitude = 0.1, frequency = 0.05 }

[[blocks]]
use = "signal/generator"
type = "rain"
label = "Rain"
params = { peak = 0.02, rate = 0.5 }
config = { f = "peak * max(0, sin(rate * t))" }

[station]
objects = [{ id = "tank", type = "tank", props = { area = 0.5 } }]
orientation = "axes"

[graph]
nodes = [
  { id = "opening", type = "constant", params = { value = { var = "opening" } }, pos = [0, 0] },
  { id = "valve", type = "valve", pos = [180, 0] },
  { id = "tank", type = "tank", pos = [460, 0] },
  { id = "level", type = "graph", pos = [740, 0] },
  { id = "rain", type = "rain", pos = [180, 200] },
  { id = "rain-plot", type = "graph", pos = [740, 200] },
]
edges = [
  { from = ["opening", "y"], to = ["valve", "opening"] },
  { from = ["valve", "flow"], to = ["tank", "inflow"] },
  { from = ["tank", "level"], to = ["level", "in"] },
  { from = ["rain", "y"], to = ["rain-plot", "in"] },
]

[board]
columns = 6
instruments = [{ block = "level", size = "large", at = [0, 0] }]
```

The blocks and objects that you write in code aren't listed here. The station adds them by itself.

An entry that doesn't exist stops the station, and the terminal names it: *unknown field "lable"*.

### What people can choose from

| Entry | Values | What it says |
| --- | --- | --- |
| `domain` | A name | Must be there. The blocks and objects of your code stand under this name in the block library |
| `import` | A name, or a list | The [[reference/blocks/index\|toolkits]] whose blocks people get, in this order. Name at least one, or `"__all__"` for all of them |
| `flows` | A list of `"signal"` and `"step"` | The kinds of flow that the station runs. Left out, this follows from its blocks |

The blocks of continuous and discrete are always there too, and so are In and Out for subsystems.

### Blocks of your own from a toolkit: `[[blocks]]`

A `[[blocks]]` table offers a block of a toolkit with other values, or a source with a formula of yours. In the example, Swell is a [[reference/blocks/signal/sine|Sine]] that starts as a slow swell. It takes the place of the Sine in the block library, because it has the same type.

| Entry | Values | What it says |
| --- | --- | --- |
| `use` | `"<toolkit>/<type>"` | Must be there. The block that it is made from. For a block of your code, the `domain` takes the place of the toolkit: `"tank/valve"` |
| `type` | A name | The type in flow files. Left out, it stays that of the block, which this one then replaces |
| `label`, `description` | Text | Its name in the block library, and the line below it |
| `defaults` | A table | Other values that its params start with |
| `units` | A table such as `{ y = "m" }` | The units of its ports and of params with a number |
| `flows` | As above | The kinds of flow in which it is offered |
| `view` | A table | How it looks. See below |
| `params`, `config` | Tables | Only with `use = "signal/generator"`. See below |

`signal/generator` is a source without a formula. You write the formula as `f` in `config`, in the language of the [[reference/blocks/signal/function|f(t)]] block: `t` is the time, and each name in `params` becomes a param of the block. Rain has the params `peak` and `rate`. A param can have a unit, or a list to choose from:

```toml
[[blocks]]
use = "signal/generator"
type = "tide"
label = "Tide"
config = { f = "height * sin(t) * (1 + sort)" }
units = { y = "m" }

[blocks.params]
height = { default = 0.1, unit = "m" }
sort = { default = "low", type = "enum", options = ["low", "high"] }
```

The types are `number`, `boolean`, `text`, `enum`, `file`, `key`, `matrix` and `variable`. In the formula, a boolean counts as 0 or 1, and an enum as the place of the choice in its list, beginning with 0.

`view` changes these parts of the look:

| Entry | Values | What it says |
| --- | --- | --- |
| `compact` | `true`, `false` | `true` draws a small plate, `false` a card with all params |
| `glyph` | Up to about three characters | What stands on the plate, such as `"≥1"` |
| `value` | Text such as `"{min}…{max}"` | What stands beside the name under the plate. A name in braces shows that param |
| `icon` | A table | A drawing in place of the glyph. [[reference/cpp-api#the-look-of-a-block\|The look of a block]] lists its shapes |
| `shows` | The name of a param | The plate draws the value of this param in place of the glyph or the icon |

### Objects with other values: `[[objects]]`

An `[[objects]]` table does the same for an object, one of your code or one that comes with a toolkit. It takes `use`, `type`, `label`, `description`, `defaults`, `units` and `view`. The `label` also names the block that stands for the object in a flow.

### Variables: `[[variables]]`

The variables of a station are in the Variables card from the start. A param or a property takes one with `{ var = "opening" }`, or a formula with `{ expr = "opening / 2" }`.

| Entry | Values | What it says |
| --- | --- | --- |
| `name` | Letters, digits and `_` | Must be there. It can't begin with a digit, and can't be `t`, `pi`, `e` or the name of a function |
| `value` | Of its type | The value. An enum's is one of `options`, and a matrix is text such as `"1 2; 3 4"` |
| `expr` | A formula | In place of `value`: it follows other variables |
| `type` | `"number"`, `"boolean"`, `"text"`, `"enum"`, `"file"`, `"matrix"` | Can be left out for a number, for true or false, and for text |
| `options` | A list of texts | The choices of an enum |
| `unit`, `min`, `max`, `step`, `whole` | `"m"`, three numbers, `true` | For a number: its unit, its limits, how far one press of a key moves it, and whether it is whole |
| `group`, `note` | Text | The heading that it stands under, and a line that says what it is for |
| `tunable` | `true`, `false` | Whether it can change during a run. Such a run goes in real time |

### The scene: `[station]`

| Entry | Values | Default | What it says |
| --- | --- | --- | --- |
| `objects` | A list | Empty | The objects that a new flow begins with |
| `view` | `"scene"` or `"graph"` | `"scene"` | What the Station page shows first: the scene, or the graph of its objects |
| `visible` | `true`, `false` | `true` | With `false` the window has no Station page |
| `orientation` | `"cube"` or `"axes"` | `"cube"` | What shows the directions in the scene: the cube to turn it with, or three arrows for x, y and z in the lower left corner |

An object has these entries:

| Entry | What it says |
| --- | --- |
| `id` | Its name. The block on the Flow that belongs to it has the same one |
| `type` | Its type, from your code or from a toolkit |
| `props` | The properties that differ from the values of the type |
| `links` | The other objects that it is joined to, such as `{ a = "cart", b = "wall" }` |
| `pos` | The place of its card on the Graph, `[x, y]` |

### The flow to start with: `[graph]`

| Entry | What it says |
| --- | --- |
| `nodes` | The blocks. Each has an `id`, a `type`, the `params` that differ, its place `pos`, and with `ports` the side on which a port stands |
| `edges` | The wires, each `from` an output `to` an input: `["valve", "flow"]` is the port `flow` of the block `valve` |
| `groups` | Subsystems, stories and frames, [[reference/formats#groups\|as in a flow file]] |
| `flow` | `"signal"` or `"step"`. Left out, the blocks decide |

`pos` counts to the right and down. A small plate is 64 wide and 56 high.

### The Board to start with: `[board]`

| Entry | Values | Default | What it says |
| --- | --- | --- | --- |
| `columns` | 1 to 12 | 6 | The columns of the grid |
| `tabs` | A list of names | None | The tabs of the Board |
| `instruments` | A list | Empty | Where instruments stand. One that isn't in the list takes the next free place |
| `decorations` | A list | Empty | What stands on the Board beside the instruments |

An instrument has these entries:

| Entry | Values | What it says |
| --- | --- | --- |
| `block` | A name | Must be there. The `id` of the block |
| `size` | `"compact"`, `"normal"`, `"large"`, `"xlarge"` | 1 × 1, 2 × 1, 2 × 2 or 3 × 3 cells |
| `at` | `[column, row]` | Its cell at the top left. Both count from 0 |
| `span` | `[columns, rows]` | Another size in cells, for a Scope or a Graph |
| `tab` | A name from `tabs` | The tab that it is on. Left out, it is the first one |
| `settings` | A table | What was chosen in the menu of the instrument: [[reference/formats#the-board\|the settings of a Scope]] |

A decoration has a `kind` and a place `at`, and can have a `tab`:

| `kind` | What it is | Its other entries |
| --- | --- | --- |
| `"section"` | A frame around some cells | `span`, and `text` for its title |
| `"label"` | A line of text | `text`, which must be there; `span`; `style`, `"heading"` or `"note"` |
| `"hline"`, `"vline"` | A line between rows or columns | `span`, which must be there: its length in cells, as one number |
| `"console"` | The messages of the run | `span` |

A name in braces shows the latest value of that instrument, also in the text of a section: `text = "Level {level:.2f} m"`.

### Ports for physical connections: `[connectors]`

A block can have ports that stand for a physical connection, such as a shaft or an electrical pin. Each `[connectors.<name>]` table says how one kind of them looks. [Articula writes them](pb:articula/guides/share/export-a-station) for a station that it exports, and there is hardly a reason to write one by hand.

| Entry | Values | What it says |
| --- | --- | --- |
| `kind` | `"acausal"`, `"input"`, `"output"` | Whether it is a physical connection or a signal in one direction |
| `handle` | `"square"`, `"diamond"`, `"ring2"`, `"triangle"`, `"circle"` | Its shape |
| `alt` | `"hollow"`, `"filled"` | How the second end of a pair differs from the first |
| `size` | 8, 10, 12 | Its size |
| `weight` | 1.2, 1.8, 2 | How thick its wires are |
| `dash` | `"solid"`, `"dashed"` | How they are drawn |
| `color` | Such as `"#0ea5e9"` | A colour of its own |

## A packed station

`paperboat pack` puts the folder into one `.pst` file, which is a zip file. [[guides/share/pack-a-station|Pack a station]] shows how, and how to leave files out.

Beside your files it holds `PACKAGE.json`:

| Entry | What it says |
| --- | --- |
| `format` | The format of the package, 0 |
| `name`, `version`, `language`, `engine` | As in `station.toml` |
| `manifest` | Where `station.toml` lies |
| `files` | Every file with its size and its sha256, a fingerprint. A package in which one of them differs isn't opened |
| `module` | In C++: the compiled form of the station, `station.wasm`, with its fingerprint and the compiler that made it |
| `native` | In C++, in place of `module`: why the station has no such form. It is compiled on the computer of whoever opens it |

Each package keeps the time at which it was made. Pack the same folder again, and the `.pst` file has another fingerprint, while those of the files in it stay the same. Unpacked, a package can hold at most 8 GiB.

These never go in: `.git`, `build`, `build-wasm`, `cmake-build-*`, `__pycache__`, `.venv`, `venv`, `.julia`, compiled files, and other packages.

## See also

- **Topics:** [[guides/stations/create-a-station|Create a station]], [[guides/stations/check-a-station|Check a station]], [[guides/share/pack-a-station|Pack a station]]
- **Reference:** [[reference/python-julia-api|Python and Julia API]], [[reference/cpp-api|C++ API]], [[reference/formats|File formats]]
