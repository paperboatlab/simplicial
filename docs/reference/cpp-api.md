# C++ API

A C++ station includes one header, `<paperboat/sdk.hpp>`. Its names are in the `paperboat` namespace. Other engine headers may change.

## Program

```cpp
int main(int argc, char** argv) {
  static const paperboat::Registry registry = [] {
    paperboat::Registry r = paperboat::builtins();
    r.add(paperboat::define_block<Scale>("demo", {.type = "scale", .label = "Scale",
                                                  .inputs = {{"u"}}, .outputs = {{"y"}},
                                                  .params = {{.id = "gain", .default_value = 2}}}));
    return r;
  }();
  static const paperboat::Catalog catalog = paperboat::load_descriptor_file(PAPERBOAT_DESCRIPTOR, registry);
  return paperboat::main({.engine = "demo", .catalog = &catalog, .run = {.duration = 5.0}}, argc, argv, 51301);
}
```

The program takes `--port N`, `--run` (headless), `--catalog`, `--duration S`, `--psf P` and `--var name=value`.

## BlockDef

What `define_block` is given. A Python or Julia definition takes the same `feedthrough`, `elementwise` and `flows`.

| Field | Meaning |
| --- | --- |
| `type`, `label`, `description` | the name the descriptor and flows use, and what the palette shows |
| `inputs`, `outputs`, `params` | ports and settings |
| `elementwise` | the block works on numbers one at a time: its signal ports also take a vector wire, and it then runs once per element, each with its own state. Default false |
| `feedthrough` | whether outputs depend on this step's inputs. Default true |
| `flows` | the flow types it works in: `signal`, `step`, `state`, `model`. Empty: every one |

## Block

One per block in the flow. Its constructor takes `const Values& params`.

| Member | Meaning |
| --- | --- |
| `step(ctx, in) -> Values` | the outputs for the inputs, each pass of the clock |
| `outputs()` | outputs of a block without feedthrough |
| `feedthrough()` | whether outputs depend on this step's inputs; default true |
| `stateless()` | whether it keeps nothing; default false |
| `set_param(id, value)` | takes a new value of a tunable setting; false if it cannot |
| `states()`, `state()`, `set_state(x)`, `derivatives(ctx, in)` | continuous states the run's solver integrates |
| `zero_crossings(ctx, in)` | functions whose sign change ends a step |
| `next_breakpoint(t)` | the next time the block knows a step must end |
| `entities()` | shapes it draws |
| `linearize(in)` | a linear model, for analyses |
| `seed()` | the seed a random block drew from |

## NumericBlock

A `Block` whose ports are all numbers. Arrays are in port order; an unwired input reads 0.

| Member | Instead of |
| --- | --- |
| `step_into(ctx, ports)` | `step` |
| `outputs_into(out)` | `outputs` |
| `outputs_for_into(ctx, ports)` | `outputs_for` |
| `derivatives_into(ctx, in, dx)` | `derivatives` |
| `state_into(x)`, `set_state_from(x)` | `state`, `set_state` |
| `zero_crossing_count()`, `zero_crossings_into(ctx, in, g)` | `zero_crossings` |

`ports.in` and `ports.out` are spans of doubles; `ports.wired(i)` says whether input `i` is wired. `state_into` and `set_state_from` default to `state()` and `set_state()`; override them to copy without making a vector.

A block of numbers written on `Block` compiles with a deprecation warning that names it. A block with vector, table, text or handle ports declares `static constexpr bool values_ports = true;`.

An analysis, a block run element by element on a vector, and a step flow call a `NumericBlock` through its `Values` forms, by the port ids the engine gives it.

To move a block from `Block` to `NumericBlock`:

1. Derive from `paperboat::NumericBlock`.
2. Replace `step` with `step_into`: `get_or(in, "u")` becomes `ports.in[i]` and `in.contains("u")` becomes `ports.wired(i)`, where `i` is the input's place. Write outputs into `ports.out[j]`.
3. Do the same for `outputs`, `outputs_for`, `derivatives` and `zero_crossings`, with the table above.

The results are the same bits.

## Step

A block on a Step flow's path: `enter(ctx, in)`, `tick(ctx, in)` returning the output to leave by, `outputs()`, `may_start()`, `ends_run()`, `restarts()`, `shared()`.

## StationObject

| Member | Meaning |
| --- | --- |
| `read() -> Values` | what its block gives |
| `step(ctx, in)` | advances it |
| `entities(id, z) -> vector<Entity>` | shapes to draw |
| `link(slot, other)` | another object fills a slot |

An `Entity` has `id`, `shape` (`box`, `sphere`, `cylinder`, `line`, `image`, `mesh`), `pos`, `size`, `rot` (radians), `color`, `scale`, `to` (a line's end), `src` (an image), `vertices`, `indices`, `values` and `range`.

## Model and NumericModel

A `StationObject` the engine integrates. `Model(initial, solver = "auto", options)`.

| Model | NumericModel | Meaning |
| --- | --- | --- |
| `derivatives(t, x, in)` | `derivatives_into(t, x, u, dx)` | dx/dt |
| `outputs(t, x, in)` | `outputs_into(t, x, u, y)` | outputs |
| `events(t, x, in)` | `event_count()`, `events_into(t, x, u, g)` | zero crossings |
| `on_event(which, t, x, in)` | `take_event(which, t, x, u)` | what an event does |

Also: `feedthrough()` (default false), `states()` (ids and units), `linear()`, `set_x(x)`, `set_x_from(span)`, `x()`, `d()`, `set_d(d)`, `discrete_states()`, `set_solver(name, options)`, `restart()`.

Without feedthrough, `outputs_into` gets `u` as zeros. A `NumericModel` has no `read()` of its own: its block reads its outputs. To move a `Model` to `NumericModel`, write derivatives into `dx[k]` and outputs into `y[j]` in port order, replace `events` and `on_event` with the forms above, and drop a `step` override that only held inputs for `read()`. A `Values` Model compiles with a deprecation warning.

## Context

| Member | Meaning |
| --- | --- |
| `t`, `dt` | run clock and step, s |
| `keys_down` | keys held in the app |
| `node` | the block's id |
| `state` | the domain's shared `DomainState` for this run |
| `variable(name)`, `set_variable(name, value)` | the flow's variables |
| `log(text, level)` | a Console line |
| `progress(fraction)`, `stop_requested()` | long work |
| `metric(series, y, unit)` | a plotted number |
| `monitor_state(...)`, `frame(picture)` | Board state and pictures |
| `minor` | a solver's trial step |

## Values

A `Value` is a double, a vector, a table, text or a handle. Read them with `get_or(values, id, fallback)`, `get_if<T>`, `get_vector`, `get_text` and `get_handle<T>(values, id, kind)`; `value_to_text` formats one.

## DomainState

Shared by a station's blocks: `entities()`, `patch()`, `step(ctx)` and `summary()`.

## Solvers

`paperboat::solve::make(name)` gives a `Solver`; `Solver::step` advances it. Options: `rtol`, `atol`, `min_step`, `max_step`, `max_steps`, `sub_steps`. See [[reference/run-settings]].

## Build

```cmake
find_package(Paperboat 0.1 CONFIG REQUIRED)
add_executable(demo main.cpp)
target_link_libraries(demo PRIVATE paperboat::core paperboat::warnings)
```

`paperboat new --cpp` writes the whole `CMakeLists.txt`. The installed SDK must have the same major version as the one asked for, and be no older.

## See also

- [[guides/stations/write-a-cpp-station]]
- [[reference/station-files]]
