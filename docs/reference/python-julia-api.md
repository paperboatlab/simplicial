# Python and Julia API

The engine is the station. It loads the descriptor, runs the flow and serves the window, and calls your file over `paperboat-runtime/0`.

## register

Python: `paperboat_runtime.register(name, Class, definition=…)`. Julia: `PaperboatRuntime.register(name, Type; definition=…)`. `name` is the type the descriptor and flows use.

## Definition

| Key | Values | Default | Meaning |
| --- | --- | --- | --- |
| `base` | `block`, `step`, `object`, `model` | `block` | what the type is |
| `label`, `description` | text | | what the palette shows |
| `kind` | `function`, `source`, `probe`, `monitor` | `function` | a block's kind |
| `instrument` | for example `graph`, `display` | | a monitor's Board face |
| `inputs`, `outputs` | names, or `{id, type, unit, dimension, components}` | | ports |
| `params` (block), `props` (object) | `{id: default}`, `[(id, default)]` or `[{id, default, type, options, unit}]` | | settings; `type` can be `enum`, `key`, `file`, `variable` |
| `feedthrough`, `elementwise`, `flows` | see [[reference/cpp-api#BlockDef\|BlockDef]] | | |
| `interactive` | true, false | false | someone works or watches it, so a run goes in real time |
| `links`, `role`, `block` | slots; `body` or `joint`; `{inputs, outputs, kind}` | | an object's links and block |
| `solver` | solver name | | a model's solver when its `solver` prop does not say |

A Julia `Dict` has no order: give `params` and `props` as a list of pairs.

## Engine calls

Python calls `instance.method(*args)`, Julia `method(instance, args...)`.

| base | Required | Optional |
| --- | --- | --- |
| block | `step(ctx, inputs) -> outputs`, and `current() -> outputs` when `feedthrough` is false | `entities()` |
| step | `tick(ctx, inputs) -> port` | `enter(ctx, inputs)`, `outputs()`, `may_start()`, `ends_run()`, `restarts()`, `shared()` |
| object | | `read()`, `step(ctx, inputs)`, `entities(id, z)`, `link(slot)` |
| model | `initial() -> x`, `derivatives(t, x, inputs) -> dx` | `read(x)`, `entities(id, z, x)` |

- `ctx` is `{t, dt, id, keys}`; `keys` is there when keys are held.
- Inputs and outputs are `{port: value}`: numbers, lists, tables or text. An unwired input is absent.
- A returned boolean becomes 1 or 0, and `None` or `nothing` becomes NaN. In Python, return `None`, not NaN or infinity: a reply that holds one is refused.
- A block with `feedthrough` false answers `current()` from its state and takes its inputs in `step` after the pass.
- `tick` returns the step output to leave by; `""` stays.
- `entities` returns shapes as `[{id, shape, pos, size, rot, color, …}]`. Prefix ids with the object's id.
- Handles such as images and meshes do not pass to a runtime.

## log

`log(text, level)` (Julia `PaperboatRuntime.log(text; level)`) writes a Console line while the engine waits for your call.

## Packages

`paperboat package add python <name>` (or `julia`) installs a package into the runtime's volume for every folder.

## Lifetime

Every run makes a new instance of each block and object, so what `__init__` sets starts again. A Step flow's step with `reset` makes its blocks again each time the flow reaches it. Module-level variables and class variables last as long as the runtime.

The runtime starts and ends with the station. A station that is killed leaves its runtime idle, and `paperboatd` removes it after its idle timeout. A runtime that crashes fails the run; the next run starts it again. Each call crosses a socket, so a model's `derivatives` is the costly part.

## Faces from toolkits

A monitor's `instrument` can name a toolkit's face, such as OpenCV's `image`. Where the page has no such face, the value shows as text, and an image as a picture.

## See also

- [[guides/stations/write-a-python-station]]
- [[guides/stations/write-a-julia-station]]
- [[reference/station-files]]
