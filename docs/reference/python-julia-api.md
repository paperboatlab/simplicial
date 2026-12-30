# Python and Julia API

A station in Python or Julia *registers* types: blocks for its flows, and objects that the Station page draws. When a flow runs, Simplicial makes an instance of the type for each block and each object, and calls its methods. This page describes how to register a type, the methods that Simplicial calls, and the values that go in and out.

To make a station from the first line to the run, follow [[guides/stations/write-a-python-station|Write a station in Python]] or [[guides/stations/write-a-julia-station|Write a station in Julia]].

A type is one of four kinds. The kind says which methods your code has to have:

| Kind | `base` | Must have | Can have |
| --- | --- | --- | --- |
| [[#Blocks\|Block]] | `"block"` | `step` | `current`, `entities` |
| [[#Steps of a step flow\|Step of a step flow]] | `"step"` | `tick` | `enter`, `outputs`, `may_start`, `ends_run`, `restarts`, `shared` |
| [[#Objects\|Object]] | `"object"` | none | `step`, `read`, `entities`, `link` |
| [[#Objects with equations\|Object with equations]] | `"model"` | `initial`, `derivatives` | `read`, `entities` |

In Python these are methods of your class. In Julia they are functions that you write for your type, with the instance as the first argument. What this page calls `step(ctx, inputs)` is `step(self, ctx, inputs)` in a Python class, and `step(block, ctx, inputs)` in Julia.

Two functions are there for your code to call, `register` and `log`. In Python they are in a module that you import with `import paperboat_runtime as pb`. In Julia they are in `PaperboatRuntime`, which the station's file has without an import.

## register

Make a type that flows and the station can use.

```python
pb.register(name, constructor, definition={...})
```

```julia
PaperboatRuntime.register(name, constructor; definition = Dict(...))
```

Call it once for each type, outside of any function.

| Argument | Description |
| --- | --- |
| `name` | Text: the type as `descriptor.toml` and flow files write it. |
| `constructor` | The class or type, or a function that returns an instance. At the start of each run Simplicial calls it with the params as keyword arguments. |
| `definition` | What people see of the type, such as its name, ports and params. [[#The definition]] lists the keys. |

The example is a float switch. It turns a pump on when the water stands below one mark, and off when it stands above another. Between the two it leaves the pump as it is.

```python
class FloatSwitch:
    def __init__(self, low=0.3, high=0.5):
        self.low = low
        self.high = high
        self.on = False

    def step(self, ctx, inputs):
        level = inputs.get("level", 0.0)
        if level < self.low:
            self.on = True
        elif level > self.high:
            self.on = False
        return {"pump": self.on}


pb.register("float_switch", FloatSwitch, definition={
    "label": "Float switch",
    "description": "Turns a pump on below one level and off above another",
    "inputs": [{"id": "level", "unit": "m"}],
    "outputs": ["pump"],
    "params": [
        {"id": "low", "default": 0.3, "unit": "m"},
        {"id": "high", "default": 0.5, "unit": "m"},
    ],
})
```

In Julia, `@kwdef` gives the struct a constructor with keywords. It is `mutable`, because the switch remembers whether the pump is on:

```julia
@kwdef mutable struct FloatSwitch
    low::Float64 = 0.3
    high::Float64 = 0.5
    on::Bool = false
end

function step(switch::FloatSwitch, ctx, inputs)
    level = get(inputs, "level", 0.0)
    if level < switch.low
        switch.on = true
    elseif level > switch.high
        switch.on = false
    end
    return Dict("pump" => switch.on)
end

PaperboatRuntime.register("float_switch", FloatSwitch; definition = Dict(
    "label" => "Float switch",
    "description" => "Turns a pump on below one level and off above another",
    "inputs" => [Dict("id" => "level", "unit" => "m")],
    "outputs" => ["pump"],
    "params" => [
        Dict("id" => "low", "default" => 0.3, "unit" => "m"),
        Dict("id" => "high", "default" => 0.5, "unit" => "m"),
    ],
))
```

In this flow the pump gives 0.05 m³/s to the upper of two tanks, and the switch watches the lower one. [[#Objects with equations]] has the code of the tanks.

![[water.psf]]

*The float switch works the pump.*

![[water.csv]]

*The level in the lower tank in metres. It swings a little past both marks, because the upper tank goes on emptying when the pump is off, and has to fill first when it is on.*

## log

Write a line to the Console.

```python
pb.log(text, level="info")
```

```julia
PaperboatRuntime.log(text; level = "info")
```

The line gets the name of the block in front. `level` is `"info"`, `"warn"` or `"error"`. An error in the Console leaves the run going. To stop the run, raise an exception, or call `error("…")` in Julia: the run then fails with your message.

`log` reaches the Console from the methods that get a `ctx`: `step`, `enter` and `tick`. From the others the line goes to the terminal in which the station runs.

## The definition

A definition is a dictionary: `{"label": "Tank"}` in Python, `Dict("label" => "Tank")` in Julia. What it says of a block, people see on the card:

![The card of a block called Float switch, with the input level in m at the left, the output pump at the right, and the params low 0.3 m and high 0.5 m below](../shots/simplicial-python-julia-api-card-light.webp)

*The card of the float switch: its `label` (1), `inputs` (2), `outputs` (3) and `params` (4).*

These keys are for every kind of type:

| Key | Values | Default | Description |
| --- | --- | --- | --- |
| `base` | `"block"`, `"step"`, `"object"`, `"model"` | `"block"` | The kind, as in the table at the top. |
| `label` | text | the name of the type | The name that people see. |
| `description` | text | empty | A line that says what it does. The block library shows it. |

### Blocks and steps

| Key | Values | Default | Description |
| --- | --- | --- | --- |
| `inputs`, `outputs` | list of [[#Ports\|ports]] | none | What goes in at the left and comes out at the right. |
| `params` | list of [[#Params and properties\|params]] | none | What people set on the card. |
| `flows` | list of `"signal"` and `"step"` | both | The kinds of flow in which it works. With `["step"]` for a step, the station offers step flows. |
| `feedthrough` | true, false | true | False when an output doesn't depend on what the inputs have at the same moment. The block then needs [[#current]]. |
| `elementwise` | true, false | false | True to take vectors as well: every element gets an instance of its own, and the outputs are vectors. |
| `interactive` | true, false | false | True for a block that somebody works during the run, for example with the keyboard. The run then goes in real time. |
| `kind` | `"function"`, `"source"`, `"probe"`, `"monitor"` | `"function"` | What stands at the top right of the card. A `"monitor"` also has an [[#A face on the Board\|instrument on the Board]], and the outputs of a `"probe"` are listed on the [[guides/organise/use-the-station-page\|station page]]. |
| `instrument` | `"graph"`, `"display"` | `"graph"` | For a monitor: the instrument that shows it. |

### Ports

A port is a name such as `"pump"`, or a dictionary with these keys:

| Key | Values | Default | Description |
| --- | --- | --- | --- |
| `id` | text | must be there | Its name, in `inputs` and in what your methods return. |
| `type` | `"signal"`, `"vector"`, `"numbers"`, `"points"`, `"text"`, `"any"`, `"step"` | `"signal"` | What it carries. See [[#Values]]. |
| `unit` | text such as `"m"` | none | A wire between two ports with units needs the same unit at both ends. |
| `components` | list of names, or of `{"id": "left", "unit": "rad/s"}` | none | What the elements of a vector are, or the coordinates of a point. This also fixes how many there are. |
| `dimension` | whole number | any | How many elements or coordinates there are, when they need no names. |
| `broadcast` | true, false | false | For a `"signal"`: it takes a vector as well, and your code gets a list. |
| `matrix` | true, false | false | For a `"signal"`: it carries a matrix, as a list of its rows. |

### Params and properties

A block has `params` and an object has `props`, its properties. Each entry is a dictionary:

| Key | Values | Default | Description |
| --- | --- | --- | --- |
| `id` | text | must be there | Its name, and the keyword that the constructor gets. |
| `default` | number, true or false, text | 0, or empty | The value it starts with. |
| `type` | see below | from `default` | What people can enter, and what the constructor gets. |
| `options` | list of texts | none | The choices of an `"enum"`. |
| `unit` | text | none | The unit of a number. |

| `type` | In the window | What the constructor gets |
| --- | --- | --- |
| `"number"` | A field for a number or a formula | A number with decimals: 2 arrives as `2.0` |
| `"boolean"` | A switch | True or false |
| `"text"` | A field for text | The text |
| `"enum"` | A list to choose from | The choice, as text |
| `"key"` | A key of the keyboard | Its name, such as `"KeyW"` or `"Space"` |
| `"matrix"` | A field for rows of numbers | The text, such as `"1 2; 3 4"` |
| `"file"` | A field for the path of a file, from the station's folder | The path by which your code can open the file |

When a default says it all, there is a shorter form: `{"low": 0.3, "high": 0.5}` in Python. A `Dict` in Julia doesn't keep its order, so write a list of tuples there: `[("low", 0.3), ("high", 0.5)]`.

### Objects

| Key | Values | Default | Description |
| --- | --- | --- | --- |
| `props` | list of [[#Params and properties\|properties]] | none | What people set on the Station page. |
| `block` | dictionary | none | The block that stands for the object in a flow, with a `label`, `inputs` and `outputs`. Without it, the Station page draws the object and no flow can use it. |
| `role` | `"body"`, `"joint"` | `"body"` | A joint is an object that connects others. |
| `links` | list of names | none | The places for the objects that it connects, such as `["a", "b"]`. |

| `solver` | `"discrete"` | none | For a `"model"` that works in steps: once each clock step, `derivatives` gives the next state. Without it, the [[reference/run-settings#solver\|solver]] of the run integrates the object. |

An object's inputs and outputs may be called like the pins of a board, such as `D9` or `A0`, in any language of station. In a flow with [[reference/blocks/pins/index|pin blocks]], each of them is then joined to the one that is called like its pin, with no wire drawn: an encoder or a distance sensor by the first of its two pins. A wire that the flow has into an input of the object wins. A model that the flow wires to a block's `sim` input makes way for the object, and the run says which pins that is. A `D` or an `A` and a number counts as a pin, and an input with such a name that no block drives is open, and reads -1. So a station with pins calls nothing else that way: a disturbance called `D1` or an area called `A1` would be taken for a pin. Where a [[reference/blocks/pins/digital_in|Digital input]] block reads a pin with `pull_up` on, an open input of that pin reads -2 instead of -1: the board holds the pin high. So take any value below 0 as open. As the output of a digital pin, give the level on it, 1 for high and 0 for low: a closed switch to ground gives 0, and the block with its pull-up on gives 1 for it, as on a board. A flow without a pin block leaves every input and output as it is.

## Blocks

A block computes outputs from inputs. `FloatSwitch`, under [[#register]], is one.

### step

`step(ctx, inputs)` is called once in every clock step, and returns a dictionary with a value for each output. The outputs keep these values until the next step. A name that isn't among the outputs stops the run: *valve gives "flwo", an output that its definition doesn't have (flow?)*.

[[#The context|ctx]] says what time it is. `inputs` has a value for each input. An input without a wire is missing, so ask for it with a value to fall back on: `inputs.get("level", 0.0)` in Python, `get(inputs, "level", 0.0)` in Julia.

An instance can remember what it wants from one step to the next, like the switch its pump. Each run begins with new instances.

### current

`current()` returns the outputs of a block with `"feedthrough": False`. Simplicial asks for them at the beginning of a clock step, and passes the inputs to `step` at the end. What this `step` returns isn't used.

Such a block can close a loop of wires, because its outputs are known before its inputs. This one gives the value of the step before:

```python
class Previous:
    def __init__(self, start=0.0):
        self.value = start

    def current(self):
        return {"y": self.value}

    def step(self, ctx, inputs):
        self.value = inputs.get("u", 0.0)


pb.register("previous", Previous, definition={
    "inputs": ["u"],
    "outputs": ["y"],
    "params": {"start": 0.0},
    "feedthrough": False,
})
```

```julia
@kwdef mutable struct Previous
    start::Float64 = 0.0
    value::Float64 = start
end

current(block::Previous) = Dict("y" => block.value)

function step(block::Previous, ctx, inputs)
    block.value = get(inputs, "u", 0.0)
    return nothing
end

PaperboatRuntime.register("previous", Previous; definition = Dict(
    "inputs" => ["u"],
    "outputs" => ["y"],
    "params" => [("start", 0.0)],
    "feedthrough" => false,
))
```

### entities

`entities()` returns the [[#Shapes|shapes]] that the block draws in the scene of the Station page, as a list. Begin the `id` of each shape with the name of the block, `ctx["id"]`, so that two blocks of the same type don't draw over each other.

### A face on the Board

A monitor shows a value on the Board. `step` returns it under the name `value`, and results files keep it under the name of the block. This one shows an opening from 0 to 1 in percent:

```python
class Percent:
    def step(self, ctx, inputs):
        return {"value": 100 * inputs.get("opening", 0.0)}


pb.register("percent", Percent, definition={
    "label": "Percent",
    "kind": "monitor",
    "instrument": "display",
    "inputs": ["opening"],
})
```

```julia
struct Percent end

step(::Percent, ctx, inputs) = Dict("value" => 100 * get(inputs, "opening", 0.0))

PaperboatRuntime.register("percent", Percent; definition = Dict(
    "label" => "Percent",
    "kind" => "monitor",
    "instrument" => "display",
    "inputs" => ["opening"],
))
```

To show the unit beside the number, name the value among the outputs as well, here with `"outputs": [{"id": "value", "unit": "%"}]`. The block then also has an output that can be wired.

A monitor whose `step` returns no `value` shows what comes in: at the input `in`, or at its first input when none has that name.

## Steps of a step flow

In a [[guides/write/write-a-step-flow|step flow]], a path goes from step to step. A step has an input and at least one output of the type `"step"`, and it can have inputs and outputs for values beside them.

| Method | When it is called | What it returns |
| --- | --- | --- |
| `enter(ctx, inputs)` | When a path arrives | Nothing |
| `tick(ctx, inputs)` | In every clock step, from the one in which the path arrived | The name of the step output by which the path leaves, or `""` to stay |
| `outputs()` | After each `tick` | A value for each output that isn't a step |
| `ends_run()` | When a path arrives | True to end the run there, as [[reference/blocks/step/stop\|Stop]] does |
| `shared()` | When a second path arrives | True to let it in, as [[reference/blocks/step/join\|Join]] does. Otherwise it waits until the first one has left |

This step fills a tank: the pump runs until the water has reached the target.

```python
class Fill:
    def __init__(self, target=0.4):
        self.target = target
        self.pump = 0

    def enter(self, ctx, inputs):
        self.pump = 1

    def tick(self, ctx, inputs):
        if inputs.get("level", 0.0) < self.target:
            return ""
        self.pump = 0
        return "full"

    def outputs(self):
        return {"pump": self.pump}


pb.register("fill", Fill, definition={
    "base": "step",
    "label": "Fill",
    "flows": ["step"],
    "inputs": [{"id": "in", "type": "step"}, {"id": "level", "unit": "m"}],
    "outputs": [{"id": "full", "type": "step"}, "pump"],
    "params": [{"id": "target", "default": 0.4, "unit": "m"}],
})
```

```julia
@kwdef mutable struct Fill
    target::Float64 = 0.4
    pump::Int = 0
end

function enter(s::Fill, ctx, inputs)
    s.pump = 1
    return nothing
end

function tick(s::Fill, ctx, inputs)
    get(inputs, "level", 0.0) < s.target && return ""
    s.pump = 0
    return "full"
end

outputs(s::Fill) = Dict("pump" => s.pump)

PaperboatRuntime.register("fill", Fill; definition = Dict(
    "base" => "step",
    "label" => "Fill",
    "flows" => ["step"],
    "inputs" => [Dict("id" => "in", "type" => "step"), Dict("id" => "level", "unit" => "m")],
    "outputs" => [Dict("id" => "full", "type" => "step"), "pump"],
    "params" => [Dict("id" => "target", "default" => 0.4, "unit" => "m")],
))
```

A step without a step input starts paths, as [[reference/blocks/step/start|Start]] and [[reference/blocks/step/when|When]] do. Its `tick` is called in every clock step, and a path begins when it returns the name of an output. Two more methods belong to it:

| Method | What it returns |
| --- | --- |
| `may_start()` | True as long as it can still start a path. The run ends when no path is running and no step can start one |
| `restarts()` | True to begin the path anew when it starts one while the last is still running. Otherwise that start is lost |

## Objects

An object is a thing of the station with a state of its own. Its `block` stands for it in the flow.

| Method | When it is called | What it returns |
| --- | --- | --- |
| `read()` | At the beginning of a clock step | A value for each output of its block |
| `step(ctx, inputs)` | At the end of a clock step, when the blocks have been computed | Nothing |
| `entities(id, z)` | For each picture of the scene | A list of [[#Shapes\|shapes]]. `id` is the name of the object, and `z` a depth of its own, so that objects don't stand inside each other |
| `link(slot)` | Before the run, for each object that is linked to this one | Nothing. `slot` is one of the names under `links`. The other object itself can't be reached |

As with `step` of a block, a name from `read` that isn't among the outputs stops the run.

This water meter adds up what flows through it. Its hand turns once for every cubic metre.

```python
import math


class Meter:
    def __init__(self):
        self.total = 0.0

    def read(self):
        return {"total": self.total}

    def step(self, ctx, inputs):
        self.total += inputs.get("flow", 0.0) * ctx["dt"]

    def entities(self, id, z):
        turn = 2 * math.pi * self.total
        tip = [1.5 + 0.2 * math.sin(turn), 0.5 + 0.2 * math.cos(turn), z + 0.2]
        return [
            {"id": f"{id}/dial", "shape": "sphere", "pos": [1.5, 0.5, z], "size": [0.2, 0, 0]},
            {"id": f"{id}/hand", "shape": "line", "pos": [1.5, 0.5, z + 0.2], "to": tip},
        ]


pb.register("meter", Meter, definition={
    "base": "object",
    "label": "Water meter",
    "block": {
        "label": "Water meter",
        "inputs": [{"id": "flow", "unit": "m³/s"}],
        "outputs": [{"id": "total", "unit": "m³"}],
    },
})
```

```julia
@kwdef mutable struct Meter
    total::Float64 = 0.0
end

read(meter::Meter) = Dict("total" => meter.total)

function step(meter::Meter, ctx, inputs)
    meter.total += get(inputs, "flow", 0.0) * ctx["dt"]
    return nothing
end

function entities(meter::Meter, id, z)
    turn = 2π * meter.total
    tip = [1.5 + 0.2 * sin(turn), 0.5 + 0.2 * cos(turn), z + 0.2]
    return [
        Dict("id" => "$id/dial", "shape" => "sphere", "pos" => [1.5, 0.5, z],
             "size" => [0.2, 0, 0]),
        Dict("id" => "$id/hand", "shape" => "line", "pos" => [1.5, 0.5, z + 0.2],
             "to" => tip),
    ]
end

PaperboatRuntime.register("meter", Meter; definition = Dict(
    "base" => "object",
    "label" => "Water meter",
    "block" => Dict(
        "label" => "Water meter",
        "inputs" => [Dict("id" => "flow", "unit" => "m³/s")],
        "outputs" => [Dict("id" => "total", "unit" => "m³")],
    ),
))
```

## Objects with equations

An object whose state follows from differential equations says how fast the state changes, and the [[concepts/sample-times-and-solvers|solver]] of the run does the rest. The state `x` is a list of numbers.

| Method | When it is called | What it returns |
| --- | --- | --- |
| `initial()` | At the start of a run | The state at the beginning |
| `derivatives(t, x, inputs)` | Several times in a clock step: four times with rk4 | The rate of change of each number in `x` |
| `read(x)` | When a block needs the outputs | A value for each output of its block |
| `entities(id, z, x)` | For each picture of the scene | A list of [[#Shapes\|shapes]] |

Each call goes from Simplicial to Python or Julia and back. In a long run, `derivatives` is what takes the time.

These are the two tanks from above. The upper one runs out into the lower one, so the state has two levels:

```python
import math


class TwoTanks:
    def __init__(self, area=0.5, outlet=0.01):
        self.area = area
        self.outlet = outlet

    def initial(self):
        return [0.0, 0.0]

    def derivatives(self, t, x, inputs):
        inflow = inputs.get("inflow", 0.0)
        out = [self.outlet * math.sqrt(2 * 9.81 * max(h, 0.0)) for h in x]
        return [(inflow - out[0]) / self.area, (out[0] - out[1]) / self.area]

    def read(self, x):
        return {"upper": x[0], "lower": x[1]}

    def entities(self, id, z, x):
        side = math.sqrt(self.area)
        return [
            {"id": f"{id}/{name}", "shape": "box", "color": "#0ea5e9",
             "pos": [0, floor + h / 2, z], "size": [side, max(h, 0.001), side]}
            for name, floor, h in (("upper", 1.2, x[0]), ("lower", 0, x[1]))
        ]


pb.register("two_tanks", TwoTanks, definition={
    "base": "model",
    "label": "Two tanks",
    "props": [
        {"id": "area", "default": 0.5, "unit": "m²"},
        {"id": "outlet", "default": 0.01, "unit": "m²"},
    ],
    "block": {
        "label": "Two tanks",
        "inputs": [{"id": "inflow", "unit": "m³/s"}],
        "outputs": [{"id": "upper", "unit": "m"}, {"id": "lower", "unit": "m"}],
    },
})
```

```julia
@kwdef struct TwoTanks
    area::Float64 = 0.5
    outlet::Float64 = 0.01
end

initial(tanks::TwoTanks) = [0.0, 0.0]

function derivatives(tanks::TwoTanks, t, x, inputs)
    inflow = get(inputs, "inflow", 0.0)
    out = [tanks.outlet * sqrt(2 * 9.81 * max(h, 0.0)) for h in x]
    return [(inflow - out[1]) / tanks.area, (out[1] - out[2]) / tanks.area]
end

read(tanks::TwoTanks, x) = Dict("upper" => x[1], "lower" => x[2])

function entities(tanks::TwoTanks, id, z, x)
    side = sqrt(tanks.area)
    return [
        Dict("id" => "$id/$name", "shape" => "box", "color" => "#0ea5e9",
             "pos" => [0, floor + h / 2, z], "size" => [side, max(h, 0.001), side])
        for (name, floor, h) in (("upper", 1.2, x[1]), ("lower", 0, x[2]))
    ]
end

PaperboatRuntime.register("two_tanks", TwoTanks; definition = Dict(
    "base" => "model",
    "label" => "Two tanks",
    "props" => [
        Dict("id" => "area", "default" => 0.5, "unit" => "m²"),
        Dict("id" => "outlet", "default" => 0.01, "unit" => "m²"),
    ],
    "block" => Dict(
        "label" => "Two tanks",
        "inputs" => [Dict("id" => "inflow", "unit" => "m³/s")],
        "outputs" => [
            Dict("id" => "upper", "unit" => "m"),
            Dict("id" => "lower", "unit" => "m"),
        ],
    ),
))
```

## The context

`ctx` is a dictionary that tells a method about the clock step:

| Key | What it holds |
| --- | --- |
| `"t"` | The time in the run, in seconds |
| `"dt"` | The length of the clock step, in seconds |
| `"id"` | The name of the block in the flow |
| `"keys"` | The keys of the keyboard that are held down, as a list of names such as `"KeyW"`, `"Space"` or `"ArrowLeft"` |

## Values

The `type` of a port decides what `inputs` holds for it, and what your method returns:

| Port | What it carries | Example |
| --- | --- | --- |
| `"signal"` | A number. True and false count as 1 and 0 | `0.4` |
| `"signal"` with `matrix` | The rows of a matrix | `[[1, 2], [3, 4]]` |
| `"vector"` | A fixed number of numbers | `[60, 100]` |
| `"numbers"` | A list of any length | `[1, 2, 3]` |
| `"points"` | A list of points, each with its coordinates | `[[0, 1], [2, 3]]` |
| `"text"` | Text | `"full"` |
| `"any"` | Whatever arrives, for an input that takes numbers as well as text | `0.4` or `"full"` |

A port of the type `"step"` carries no value. It is where a path arrives or leaves.

- Python can return a numpy array where a list is wanted. In Julia, a matrix has to become a list of its rows: `collect.(eachrow(m))`.
- An array that arrives in Julia is a `Vector{Any}`. `Float64.(inputs["speeds"])` makes numbers of it.
- `None` in Python, and `nothing` in Julia, stand for a number that isn't there. A Python method that returns NaN or infinity stops the run.
- A camera picture and other values that only a toolkit understands don't reach Python or Julia.

## Shapes

`entities` returns the shapes of a block or an object, each a dictionary. x points to the right, y up and z towards you, and lengths are in metres, or in whatever unit your station counts in.

| Key | Values | Default | Description |
| --- | --- | --- | --- |
| `id` | text | must be there | A name that no other shape of the scene has. Begin it with the `id` of the object, as in `"tank/water"`. |
| `shape` | `"box"`, `"sphere"`, `"cylinder"`, `"cone"`, `"line"`, `"image"`, `"mesh"` | `"box"` | What it is. |
| `pos` | `[x, y, z]` | `[0, 0, 0]` | The middle of the shape. For a line, where it begins. |
| `size` | three numbers | `[1, 1, 1]` | A box: its lengths along x, y and z. A sphere: the radius, then two zeros. A cylinder or a cone: the radius, the height along y, and a zero. An image: its width and height, and a zero. |
| `rot` | three angles in radians | `[0, 0, 0]` | How far it is turned about x, then y, then z. |
| `scale` | three numbers | `[1, 1, 1]` | How much larger it is drawn along x, y and z. For a mesh from a file in millimetres, each is 0.001. |
| `color` | text such as `"#0ea5e9"` | `"#888888"` | Its colour. A mesh from a file keeps the colours of the file when you leave it out. |
| `to` | `[x, y, z]` | `[0, 0, 0]` | A line: where it ends. |
| `src` | text | empty | An image: its address, or the picture itself as a `data:` address. A mesh: its file, such as `"meshes/arm.stl"`, as a path from the station's folder. [[guides/stations/draw-a-cad-part\|Draw a CAD part]] has the formats and an example. |
| `vertices` | list of numbers | empty | A mesh without a file: x, y and z of every corner, one after the other. |
| `indices` | list of whole numbers | empty | A mesh: three corners for every triangle. The first corner is 0. |
| `values` | list of numbers | empty | A mesh: a number for each corner, which becomes a colour. |
| `range` | `[low, high]` | the least and the greatest | A mesh: the values that get the first and the last colour. |

Return the same shapes under the same names each time, and they move. This object draws one shape of each kind, apart from an image and a part from a file:

```python
import math


class Shapes:
    def entities(self, id, z):
        corners = [0, 0, 0, 0.8, 0, 0, 0.8, 0, 0.8, 0, 0, 0.8, 0.4, 0.8, 0.4]
        sides = [0, 4, 1, 1, 4, 2, 2, 4, 3, 3, 4, 0]
        return [
            {"id": f"{id}/box", "shape": "box", "color": "#0ea5e9",
             "pos": [0, 0.4, z], "size": [0.8, 0.8, 0.8], "rot": [0, math.pi / 6, 0]},
            {"id": f"{id}/sphere", "shape": "sphere", "color": "#f59e0b",
             "pos": [1.2, 0.4, z], "size": [0.4, 0, 0]},
            {"id": f"{id}/cylinder", "shape": "cylinder", "color": "#22c55e",
             "pos": [2.4, 0.4, z], "size": [0.3, 0.8, 0]},
            {"id": f"{id}/cone", "shape": "cone", "color": "#ef4444",
             "pos": [3.4, 0.4, z], "size": [0.3, 0.8, 0]},
            {"id": f"{id}/line", "shape": "line", "color": "#64748b",
             "pos": [4.0, 0, z], "to": [4.4, 0.8, z]},
            {"id": f"{id}/mesh", "shape": "mesh", "pos": [4.7, 0, z],
             "vertices": corners, "indices": sides, "values": [0, 0, 0, 0, 1]},
        ]


pb.register("shapes", Shapes, definition={"base": "object", "label": "Shapes"})
```

![A blue box, an orange sphere, a green cylinder, a red cone, a grey line and a pyramid whose colour goes from blue at the foot to yellow at the tip](../shots/simplicial-python-julia-api-shapes-light.webp)

*A box (1), a sphere (2), a cylinder (3), a cone (4), a line (5) and a mesh (6). The colours of the mesh follow from its `values`.*

## Files, packages and lifetime

Your code can read the files that lie in the station's folder, and can't write there. Name them by the place of the code, because a name such as `"curve.csv"` alone isn't found:

```python
from pathlib import Path

curve = Path(__file__).with_name("curve.csv").read_text()
```

```julia
curve = Base.read(joinpath(@__DIR__, "curve.csv"), String)
```

To let people choose the file, take its name as a param of the type `"file"`. It arrives as a path that your code can open, and a file outside the station's folder stops the run.

The code has no access to the internet. Add a package from the terminal: [[guides/stations/write-a-python-station#use-a-package|Use a package]] shows it for Python, and [[guides/stations/write-a-julia-station#use-a-package|the same section]] for Julia.

The instances are made anew for every run. A variable of the module lives as long as the station, so it is the place for something that takes long to load, such as a table. When Python or Julia itself crashes, the run fails, and the next run starts it again.

## See also

- **Topics:** [[guides/stations/write-a-python-station|Write a station in Python]], [[guides/stations/write-a-julia-station|Write a station in Julia]], [[guides/stations/draw-a-cad-part|Draw a CAD part]], [[guides/stations/check-a-station|Check a station]]
- **Concepts:** [[concepts/blocks-ports-and-values|Blocks, ports and values]], [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Reference:** [[reference/station-files|Station files]], [[reference/cpp-api|C++ API]]
