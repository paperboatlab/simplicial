# Write a station in Julia

A station in Julia is a folder with one file of code and two short text files. This page builds one: a tank with a hole in its floor, and a valve that lets water in. The pages on [[guides/stations/write-a-python-station|Python]] and [[guides/stations/write-a-cpp-station|C++]] build the same tank, so you can compare the languages.

![[guides/stations/fill.psf]]

*The finished station's flow. A number opens the valve, and a Graph shows the level of the water.*

The valve is a *block*: it computes an output from its input. The tank is an *object*, a thing of the station that has a state of its own and that the Station page draws. Its state is the level $h$. Water comes in with the flow $q$ and runs out through the hole, and the higher it stands, the faster it runs. With $A$ for the area of the floor, $a$ for the area of the hole and $g$ = 9.81 m/s², that is

$$A\,\frac{dh}{dt} = q - a\sqrt{2\,g\,h}$$

## Write the block

Make the folder with `paperboat new tank --julia`. Then replace everything in `tank/station.jl` with this:

```julia
# A block: an opening from 0 to 1 becomes a flow of water.
@kwdef struct Valve
    max_flow::Float64 = 0.05
end

function step(valve::Valve, ctx, inputs)
    opening = clamp(get(inputs, "opening", 0.0), 0.0, 1.0)
    return Dict("flow" => valve.max_flow * opening)
end

PaperboatRuntime.register("valve", Valve; definition = Dict(
    "label" => "Valve",
    "inputs" => ["opening"],
    "outputs" => [Dict("id" => "flow", "unit" => "m³/s")],
    "params" => [Dict("id" => "max_flow", "default" => 0.05, "unit" => "m³/s")],
))
```

At the start of each run, Simplicial makes a `Valve` and passes it the parameters by name. That is what `@kwdef` is for. In every step it calls `step` with the values at the inputs, and `step` returns a value for each output. An input without a wire is missing from `inputs`, so the code asks for it with `get` and a 0.

`PaperboatRuntime.register` gives the struct a type name, here `valve`. The definition says what people see of it: the label, the ports, and the parameters with their units.

## Write the object

Add the tank at the end of the file:

```julia
# An object: water comes in at the top and runs out through a hole in the floor.
@kwdef struct Tank
    area::Float64 = 0.5
    outlet::Float64 = 0.01
    start::Float64 = 0.0
end

initial(tank::Tank) = [tank.start]

function derivatives(tank::Tank, t, x, inputs)
    inflow = get(inputs, "inflow", 0.0)
    outflow = tank.outlet * sqrt(2 * 9.81 * max(x[1], 0.0))
    return [(inflow - outflow) / tank.area]
end

read(tank::Tank, x) = Dict("level" => x[1])

function entities(tank::Tank, id, z, x)
    side = sqrt(tank.area)
    level = max(x[1], 0.001)  # an empty tank still draws a thin sheet
    shapes = [Dict("id" => "$id/water", "shape" => "box", "color" => "#0ea5e9",
                   "pos" => [0, level / 2, z], "size" => [side, level, side])]
    for a in (-1, 1), b in (-1, 1)
        push!(shapes, Dict("id" => "$id/post-$(length(shapes))", "shape" => "box",
                           "color" => "#64748b", "size" => [0.04, 1, 0.04],
                           "pos" => [a * side / 2, 0.5, z + b * side / 2]))
    end
    return shapes
end

PaperboatRuntime.register("tank", Tank; definition = Dict(
    "base" => "model",
    "label" => "Tank",
    "props" => [
        Dict("id" => "area", "default" => 0.5, "unit" => "m²"),
        Dict("id" => "outlet", "default" => 0.01, "unit" => "m²"),
        Dict("id" => "start", "default" => 0.0, "unit" => "m"),
    ],
    "block" => Dict(
        "label" => "Tank",
        "inputs" => [Dict("id" => "inflow", "unit" => "m³/s")],
        "outputs" => [Dict("id" => "level", "unit" => "m")],
    ),
))
```

`"base" => "model"` says that the object has equations. The solver of the run integrates them, as an object doesn't choose one of its own. Simplicial calls these functions, which you write for your type:

| Function | When | What it returns |
| --- | --- | --- |
| `initial` | At the start of a run | The state, as a vector: here the level alone |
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

Now set the Constant to `0.4` and run again. Half the water gives a quarter of the level, 0.20 m, because the outflow grows with the square root of the level:

![[guides/stations/fill.csv]]

*The level in metres over 120 s, with the valve open to 0.8 and to 0.4.*

## Use a package

The modules that belong to Julia are there. Add others once, for example Interpolations:

```sh
paperboat addon add julia-package Interpolations
```

With it, the valve can follow a curve that somebody has measured. Load the package at the top of `station.jl` and write the curve below it:

```julia
using Interpolations

const CURVE = linear_interpolation([0, 0.25, 0.5, 1], [0, 0.005, 0.02, 0.05])
```

The last line of `step` now looks the flow up:

```julia
    return Dict("flow" => CURVE(opening))
```

After {menu}`Run > Restart station`, an opening of 0.8 lets in 0.038 m³/s in place of 0.040, and the level ends at 0.73 m.

A package belongs to your computer, not to the station. Whoever gets the station adds the package too.

## Find a mistake

When the code fails, the run stops. The Console names the block and the reason, with the file and the line: *valve: KeyError: key "openning" not found (station.jl, line 7)*. When a bracket or an `end` is missing, the station doesn't start, and the terminal shows the place:

```text
[tank] error: ParseError:
[tank] # Error @ /work/project/station.jl:61:4
[tank]     ),
[tank] ))
[tank] # 
[tank] └ ── Expected `]`
```

`PaperboatRuntime.log` writes a line of your own to the Console, with the name of the block in front. This one, in `step`, is marked as a warning:

```julia
    if ctx["t"] == 0 && get(inputs, "opening", 0.0) > 1
        PaperboatRuntime.log("the opening is more than 1"; level = "warn")
    end
```

`ctx` tells the block about the step: `ctx["t"]` is the time, `ctx["dt"]` the length of the step.

## Tips

- A block that remembers something from one step to the next, such as the last input, is a `mutable struct`. Every run starts with new blocks.
- `step` and `read` are the station's own functions in this file. To read a text file, write `Base.read`.
- A long station can be several files. `include("pumps.jl")` reads the file `pumps.jl` that lies beside the one with this line. All of them have to be in the station's folder.
- In place of a box, the scene can draw a real part from an STL file or another CAD export: [[guides/stations/draw-a-cad-part|Draw a CAD part]].

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *the run's solver integrates it now: delete the word "rk4"* | The object names a solver. Delete the word: [[guides/run/change-run-settings#flows-and-stations-that-choose-a-solver\|Flows and stations that choose a solver]]. |
| *no block type "valv" in this catalog* | `descriptor.toml` uses a type that `station.jl` doesn't register, or a toolkit is missing from `import`. |
| *tank (tank) has no input "infow"* | A wire in `descriptor.toml` names a port that the definition doesn't have. |
| *no method matching … Valve(; maxflow)* | The definition and the struct spell a parameter differently. |
| *outputs must be a dict of port: value* | `step` returned a number. Return `Dict("flow" => …)`. |
| *type must be array, but is number* | `derivatives` returned a number. Return a vector, also for one state. |
| *valve gives "flwo", an output that its definition doesn't have (flow?)* | `step` returns a name that isn't among the outputs. For an object, such as the tank, it is `read`. The word in brackets is the nearest one. |
| *Package … not found in current path* | Add the package with `paperboat addon add`. `Pkg.add` doesn't reach the station. |
| *Read-only file system* | The code can read the files of the station's folder, and write none. |
| The text of `println` doesn't appear | It goes to the log of the runtime. Use `PaperboatRuntime.log`. |

## See also

- **Topics:** [[guides/stations/draw-a-cad-part|Draw a CAD part]], [[guides/stations/check-a-station|Check a station]], [[guides/share/pack-a-station|Pack a station]]
- **Tutorials:** [[tutorials/python-tank-station|Make a tank station in Python]]
- **Concepts:** [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Reference:** [[reference/python-julia-api|Python and Julia API]], [[reference/station-files|Station files]]
