# Write a station in C++

A station in C++ is a folder with a header for its blocks and objects, a short `main.cpp` and two text files. Paperboat compiles it in a container, so you need Podman or Docker but no compiler. C++ suits runs with many short steps, because the compiled code is part of the station, while a Python or Julia station is asked again in every step.

This page builds a tank with a hole in its floor, and a valve that lets water in. The pages on [[guides/stations/write-a-python-station|Python]] and [[guides/stations/write-a-julia-station|Julia]] build the same tank, so you can compare the languages.

![[guides/stations/fill.psf]]

*The finished station's flow. A number opens the valve, and a Graph shows the level of the water.*

The valve is a *block*: it computes an output from its input. The tank is an *object*, a thing of the station that has a state of its own and that the Station page draws. Its state is the level $h$. Water comes in with the flow $q$ and runs out through the hole, and the higher it stands, the faster it runs. With $A$ for the area of the floor, $a$ for the area of the hole and $g$ = 9.81 m/s², that is

$$A\,\frac{dh}{dt} = q - a\sqrt{2\,g\,h}$$

## Write the block

Make the folder with `paperboat new tank --cpp`. Then replace everything in `tank/domain/blocks.hpp` with this:

```cpp
#pragma once

#include <algorithm>
#include <cmath>

#include <paperboat/sdk.hpp>

namespace domain {

// A block: an opening from 0 to 1 becomes a flow of water.
struct Valve final : paperboat::NumericBlock {
  explicit Valve(const paperboat::Values& params)
      : max_flow(paperboat::get_or(params, "max_flow")) {}

  void step_into(const paperboat::Context&, paperboat::Ports ports) override {
    ports.out[0] = max_flow * std::clamp(ports.in[0], 0.0, 1.0);
  }

  double max_flow;
};
```

At the start of each run, Simplicial makes a `Valve` from its parameters, and `get_or` reads one by its name. In every step it calls `step_into`. The values at the ports stand in the order in which you define them: `ports.in[0]` is the first input, `ports.out[0]` the first output. An input without a wire reads 0.

## Write the object

Add the tank below:

```cpp
// An object: water comes in at the top and runs out through a hole in the floor.
struct Tank final : paperboat::NumericModel {
  explicit Tank(const paperboat::Values& props)
      : NumericModel({paperboat::get_or(props, "start")}),
        area(paperboat::get_or(props, "area")),
        outlet(paperboat::get_or(props, "outlet")) {}

  void derivatives_into(double, std::span<const double> x, std::span<const double> u,
                        std::span<double> dx) const override {
    const double outflow = outlet * std::sqrt(2 * 9.81 * std::max(x[0], 0.0));
    dx[0] = (u[0] - outflow) / area;
  }

  void outputs_into(double, std::span<const double> x, std::span<const double>,
                    std::span<double> y) const override {
    y[0] = x[0];
  }

  std::vector<paperboat::Entity> entities(const std::string& id, double z) const override {
    using paperboat::scene::box;
    const double side = std::sqrt(area);
    const double level = std::max(x()[0], 0.001);  // an empty tank still draws a thin sheet
    std::vector shapes = {box(id + "/water", {0, level / 2, z}, {side, level, side}, "#0ea5e9")};
    for (const int a : {-1, 1})
      for (const int b : {-1, 1})
        shapes.push_back(box(id + "/post-" + std::to_string(shapes.size()),
                             {a * side / 2, 0.5, z + b * side / 2}, {0.04, 1, 0.04}, "#64748b"));
    return shapes;
  }

  double area, outlet;
};
```

A `NumericModel` is an object with equations, which the solver of the run integrates: an object doesn't choose one of its own. `x` is its state, `u` its inputs. Simplicial calls these functions:

| Function | When | What it gives |
| --- | --- | --- |
| The constructor | At the start of a run | Hands the state at the start to `NumericModel`: here the level alone |
| `derivatives_into` | Several times in a step | How fast each number of the state changes, in `dx` |
| `outputs_into` | In every step | A value for each output, in `y` |
| `entities` | For each picture | The shapes to draw: the water and four posts, with `y` pointing up |

## Register them

The last part of the file says how the two are called and what people see of them:

```cpp
inline void add_blocks(paperboat::Registry& r) {
  r.add(paperboat::define_block<Valve>("tank", {
      .type = "valve",
      .label = "Valve",
      .inputs = {{"opening"}},
      .outputs = {{"flow", "signal", "m³/s"}},
      .params = {{.id = "max_flow", .default_value = 0.05, .unit = "m³/s"}},
  }));
  r.add(paperboat::define_object<Tank>("tank", {
      .type = "tank",
      .label = "Tank",
      .props = {{.id = "area", .default_value = 0.5, .unit = "m²"},
                {.id = "outlet", .default_value = 0.01, .unit = "m²"},
                {.id = "start", .default_value = 0.0, .unit = "m"}},
      .block = paperboat::BlockDef{
          .type = "tank",
          .label = "Tank",
          .inputs = {{"inflow", "signal", "m³/s"}},
          .outputs = {{"level", "signal", "m"}},
      },
  }));
}

}  // namespace domain
```

`.type` is the name that flows use. `.props` are the properties of the tank, which you change on the [[guides/write/edit-station-objects|Station page]]. `.block` describes the block that stands for the tank in a flow.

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

A tank fills slowly, so give the run two minutes. In a C++ station, the run and the camera of the Station page are set in `main.cpp`. Replace the last call in it:

```cpp
  return paperboat::main({
      .engine = "tank",
      .catalog = &catalog,
      .view = {{"mode", "3d"},
               {"camera", {{"eye", {1.6, 1.3, 2.2}}, {"target", {0, 0.45, 0}}}}},
      .run = {.dt = 0.1, .duration = 120.0},
  }, argc, argv, 51312);
```

## Run it

Start the station with `paperboat run tank`. Paperboat compiles it first, which takes about half a minute. Then choose **tank** in the window and press {kbd}`Ctrl R`. The water rises quickly at first, then slower and slower. After two minutes it stands at 0.81 m, where as much runs out as comes in.

Now set the Constant to `0.4` and run again. Half the water gives a quarter of the level, 0.20 m, because the outflow grows with the square root of the level:

![[guides/stations/fill.csv]]

*The level in metres over 120 s, with the valve open to 0.8 and to 0.4.*

After a change in the code, type `paperboat run tank` again. It compiles the station and starts it in place of the one that runs. The window then asks you to reload it.

## Use a library or a toolkit

Every `.cpp` and `.c` file in the folder `domain` is compiled with the station. That is the place for the sources and headers of a library.

The [[guides/run/install-toolkits|toolkits]] control, optimization and opencv come with the compiler. To offer the blocks of control in your station, add `"control"` to `import` in `descriptor.toml`. In `main.cpp`, include its header and register it before your own blocks:

```cpp
#include <paperboat/toolkit/control.hpp>
```

```cpp
    paperboat::toolkit::control::register_control(r);
    domain::add_blocks(r);
```

## Find a mistake

The compiler's errors appear in the terminal, with the file and the line:

```text
/work/project/domain/blocks.hpp:16:64: error: expected ';' after expression
   16 |     ports.out[0] = max_flow * std::clamp(ports.in[0], 0.0, 1.0)
      |                                                                ^
      |                                                                ;
```

When the code throws an exception, the run stops, and the Console names the block and the reason.

`ctx.log` writes a line of your own to the Console, with the name of the block in front. This one is marked as a warning:

```cpp
  void step_into(const paperboat::Context& ctx, paperboat::Ports ports) override {
    if (ctx.t == 0 && ports.in[0] > 1) ctx.log("the opening is more than 1", "warn");
    ports.out[0] = max_flow * std::clamp(ports.in[0], 0.0, 1.0);
  }
```

`ctx` tells the block about the step: `ctx.t` is the time, `ctx.dt` the length of the step.

## Tips

- A block can keep values in its members from one step to the next, such as the last input. Every run starts with new blocks.
- `ports.wired(0)` tells an input without a wire from an input that is 0.
- The code reads a file of the station's folder by its name, such as `std::ifstream("curve.txt")`. It can write files into the folder `output` of the station, and nowhere else.
- In place of a box, the scene can draw a real part from an STL file or another CAD export: [[guides/stations/draw-a-cad-part|Draw a CAD part]].
- A block can also take vectors, tables and text. [[reference/cpp-api|C++ API]] shows how.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *the run's solver integrates it now: delete the word "rk4"* | The object names a solver. Delete the word: [[guides/run/change-run-settings#flows-and-stations-that-choose-a-solver\|Flows and stations that choose a solver]]. |
| *no block type "valv" in this catalog* | `descriptor.toml` uses a type that isn't registered, or a toolkit is missing from `import`. |
| *tank (tank) has no input "infow"* | A wire in `descriptor.toml` names a port that the definition doesn't have. |
| An output stays 0 | `get_or` gives 0 for a name that isn't among the parameters. Compare the spelling. |
| *The station still runs its old code: its code has changed since its module was built. …* | {menu}`Run > Restart station` starts the station as it was compiled last. Type the command in the message, `paperboat module build …`, and restart the station again. `paperboat run tank` compiles the change too. |
| The station isn't compiled | Paperboat needs Podman or Docker for it. The terminal says what is missing. |

## See also

- **Topics:** [[guides/stations/draw-a-cad-part|Draw a CAD part]], [[guides/stations/check-a-station|Check a station]], [[guides/share/pack-a-station|Pack a station]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]], [[concepts/sample-times-and-solvers|Sample times and solvers]]
- **Reference:** [[reference/cpp-api|C++ API]], [[reference/station-files|Station files]]
