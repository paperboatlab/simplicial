# Architecture

How the engine is divided, and how a run is computed. The engine speaks `paperboat/0` to the window: JSON over WebSocket, and plain HTTP on the same port.

## The run core and the host

The engine is two halves ([simplicial#255](https://github.com/paperboatlab/simplicial/issues/255)). The **run core** computes every number in a run. The **host** does everything that touches the computer. The run core also builds for WebAssembly (`wasm32-wasip1`), so Simplicial and Julix can run a station's numbers as one module with the same bits on every platform. The host always stays native.

| CMake target | What | Builds for |
| --- | --- | --- |
| `paperboat::run` | The station, the graph compiler, the cache, the run loop and its executors, analyses | Native and WebAssembly |
| `paperboat::toolkit` | The SDK's types, the descriptor, variables and expressions, the built-in blocks (Eigen, Boost.Math, pocketfft) | Native and WebAssembly |
| `paperboat::solvers` | The explicit solvers, and SUNDIALS CVODE and IDA (static, serial) | Native and WebAssembly |
| `paperboat::toolkit_host` | The toolkit and app installers, the platform layer (processes, users, signals), updates, the plugin loader | Native only |
| `paperboat::core` | The `paperboat/0` session and server, run records, hubs, the workspace, examples, processes, the station manager, remote stations; it links all of the above | Native only |
| `paperboat::pbr` | The `.pbr` container and its results kind ([[technical/results-and-servers\|Results files]]); needs nothing else of the engine | Native only |

A station links `paperboat::core` as before. The run core never includes a host header: the ctest `run_core_reaches_no_host` checks this, and so does the WebAssembly build itself.

## Building the run core for WebAssembly

```sh
scripts/build_wasm.sh    # engine/build/wasm: libpaperboat_run.a, libpaperboat_toolkit.a, libpaperboat_solvers.a
```

`scripts/wasm_toolchain.sh` downloads the pinned toolchain once, wasi-sdk 34 and Wasmtime 48.0.11, and checks each archive's sha256. The build then uses `engine/CMakePresets.json`'s `wasm` preset, which sets `PAPERBOAT_CORE_ONLY`. A native build can set that option too, to build the run core alone. WebAssembly builds compile C++ exceptions in the new encoding (`-fwasm-exceptions -mllvm -wasm-use-legacy-eh=false`) with `-ffp-contract=off`, so the compiler fuses no multiply-add, and without threads or relaxed SIMD. Native builds keep their flags, so their results don't change. Simplicial's numbers changed once, in 0.3.0, when it began running stations as WebAssembly modules (W4 of [paperboat#298](https://github.com/paperboatlab/paperboat/issues/298)), and its release notes say so. A station whose optional toolkit the build image doesn't carry runs natively, with the native toolkit plugin, until the image carries it (`StationManager::native_reason`; its hello's `native` says why).

## Samples as flat records

A run hands its monitors' samples out as flat records, never as JSON. A `paperboat::core::Sample` (`paperboat/core/sample.hpp`) holds:

- the node and the input the sample came in by, as views of the run's graph (no string of its own);
- its series: a number from 0 for the (node, input) pair, the same for the whole run, for a sink to key on;
- the time, or a run-once Graph's x or index;
- a number, a vector of doubles, or a readout's text;
- the port that names a vector's components and their units.

Samples go to a `Records` sink in order with the run's other messages. `core::run` takes the sink as its last argument. Without one, as every native caller passes today, `as_signal_messages` writes each sample as the `signal` message the protocol has always had, byte for byte, and a NaN as `null`. `signal_message` is that writer, in its own file (`core/src/sample.cpp`). A station module can pass its own sink and hand the records to its host through the station ABI. The writer links into the run core, because `Run` falls back to it when no sink is given. A sample's `components`, node and port point into the run's graph, so a sink reads them before the run ends and copies what it keeps; the station ABI copies the ids and units, or sends them once per run. An `Executor` passes samples around as `Samples` (`pass`, `evaluate`, `frame`, `emit_samples`). The scene, its patches, logs and node states are JSON.

## The NaN rule

WebAssembly fixes every bit of a result except one: a NaN's sign and payload may differ between CPUs. The run core therefore never reads them, and with that rule a run gives the same bits on every machine without Wasmtime's NaN canonicalisation, which is slow.

- Compare doubles with `paperboat::toolkit::same_number` (`paperboat/toolkit/number.hpp`). Any two NaNs are the same number, and everything else compares by its bits, so `0` and `-0` differ. The run cache uses it: a block whose input was a NaN and is a NaN again is reused.
- Print doubles with `paperboat::toolkit::number_text(x, precision)`, printf's `%g`, which prints any NaN as `nan` and never `-nan`. Readouts, logs and error messages use it. Print integers with `integer_text`, which takes integers only, so the compiler rejects a double where `std::to_string` would print `-nan`. Records and samples already write a NaN as `null`.
- `scripts/nan_lint.py` (CI's *Protocol types current* job) reads the run core and flags `signbit`, `copysign`, `std::bit_cast`, `memcpy`, casts to a pointer, `std::hash<double>`, printf of a double (with its format on any line of the call), `std::to_string`, output streams (`cout`, `cerr`, `ostream`, `stringstream`) and `"-nan"`. A use that is fine carries `// nan-ok: <why>` on its line, any line of its call, or the line above, for example when the NaN is handled first or the value is a steady clock's duration.
- The rule covers our code. SUNDIALS (C, third-party) is linked into the module but not linted; as far as we know CVODE and IDA never branch on a NaN's sign, and W5's bit-for-bit runs on six platforms test it.

## A run a step at a time

A station module's host asks for each major step itself ([simplicial#256](https://github.com/paperboatlab/simplicial/issues/256)), so the clock executor's loop is a step at a time:

- `ClockSteps` takes one major step per call (a pass, the station objects and the domain state advanced over it, a frame when one is due). The clock executor takes them all, so a native run is unchanged.
- `SteppedRun` is `core::run`'s run taken a step at a time: the same messages and records in the same order, which `run_steps_test.cpp` checks for every solver, adaptive steps, events and failures. `Run::start` and `Run::end` are `Run::go` in parts.
- A stepped run runs as fast as it can (no real-time pacing, speed 0): its host keeps real time.
- Only a run on the clock is taken a step at a time. A Step flow, a run-once or a station's own executor fails at once and says why; those still run through `core::run`.

## A Model as a dynamical system

A station object that is a `paperboat::Model` (`paperboat/toolkit/model.hpp`) is a dynamical system: dx/dt = f(t, x, u) is `derivatives(t, x, in)`, and y = g(t, x, u) is `outputs(t, x, in)` ([simplicial#256](https://github.com/paperboatlab/simplicial/issues/256)). The station ABI calls the two directly, and a run calls them through the Model's linked block. A `NumericModel` has the same on arrays (`derivatives_into`, `outputs_into`, `events_into`, `take_event`, [[guides/stations/write-a-cpp-station]]), and the Values forms below are its adapters; `Values` Models are deprecated ([simplicial#258](https://github.com/paperboatlab/simplicial/issues/258)):

- **outputs(t, x, in)** gives the linked block's outputs. A run calls it at every pass, at the pass's time and state, and at the solver's minor steps when a continuous state reads them. It defaults to `read()`, so a Model that only has `read()` runs as before.

- **feedthrough()** says that the outputs read the inputs (y depends on u). The linked block then gives its outputs after the blocks that feed it, with this pass's inputs, and a wire from its outputs back to its inputs is an algebraic loop, solved as any other. It defaults to false: the linked block gives its outputs before the pass, from the time and state alone, and `outputs` gets no inputs.

- **states()** names the states in the order of `x()`, each with a unit. It defaults to `x1`, `x2` … without units.

- **linear()** gives A, B, C and D exactly, as the toolkit's `LinearModel`, for a Model that is linear (an Articula linear station). It defaults to none.

- **The discrete state**, `d()` ([articula#183](https://github.com/paperboatlab/articula/issues/183)), holds what a hybrid Model keeps between events, outside x: a Modelica model's Integer, Boolean and discrete Real variables, its held relations and its when-conditions, each as a double.

  - The constructor sizes and starts it through the protected `discrete()`, and only `on_event` changes it, its values but never its size. `derivatives`, `outputs`, `events` and `read` read it through `d()`.
  - No solver integrates it or sees it in its error control. `states()`, `linear()` and the ABI's `PB_STATES` leave it out.
  - `discrete_states()` names its slots, `d1`, `d2` … by default.
  - `set_d()` sets it, as a host restoring a saved state does, and refuses another size.
  - A run needs nothing more: d is constant inside a step (the run re-integrates x only, from the step's start, to locate a crossing), and the run restarts the solver before `on_event`.
  - `events()` gives the same number of functions on every call.

Articula's generator emits `outputs` and `feedthrough` for a Modelica model, with `states` from its states and `linear` for a linear station ([articula#178](https://github.com/paperboatlab/articula/issues/178)). For a model with events it also emits the discrete state and its names, `events` and `on_event` (F3, [articula#183](https://github.com/paperboatlab/articula/issues/183)).

## The engine fast path

[simplicial#258](https://github.com/paperboatlab/simplicial/issues/258) makes a step cheaper in small PRs, each keeping the benchmark's WebAssembly digests. What it has done so far:

- **A step looks nothing up by name.** The run resolves the wiring once when it starts. Each wire keeps where it last read its source's value and where that value goes in the block's inputs. A block's outputs are written into its outputs in place when it gives the same ports as before. Only when they change (a port added or dropped) does every wire look its source up again. A node's sample time (on the clock, or a rate of its own with its last hit) is the node's own field, not an entry in a table by its id.

- **Blocks of numbers on arrays.** A `NumericBlock` ([[guides/stations/write-a-cpp-station]]) takes its inputs and gives its outputs as arrays of doubles. The run fills a node's input array from its wires and writes its outputs into the node's output map in place, so a block further on, a monitor or a Values block reads them as before. Its derivatives and zero crossings go straight into the solver's and the event finder's arrays. Converted so far:

  - Gain, Sum, Saturation, Absolute, Deadband, Arithmetic, Hypot, Wrap angle and Map range (its range inputs, when wired, over its params: `NumericStateless::on_ports` reads which are);
  - every generator (`Generator`, the expression generators Step, Sine, Pulse…, and Clock);
  - the transfer-function family (Transfer function, Zero-pole-gain, Derivative: `Lti` and `Designed`);
  - Integrator and PID;
  - Zero-order hold, Discrete integrator, Rate transition and Relay.

  The rest follow. A block that carries any kind of value (Unit delay) keeps `Values`. `Values` blocks of numbers are deprecated.

- **Solvers on arrays.** A solver's `step_into` keeps its stages in arrays it sizes once, and the run writes its derivatives straight into them (`Run::derivatives_into`), so rk4, rk45, rk2, euler and discrete make no vector per step. `step` with a vector-returning f is the same method with f's vectors copied in and out. cvode and ida adapt `step_into` to `step`.

- **A frame makes JSON only for what draws.** The objects', the domain's and the blocks' entities are collected first, and the scene patch is built only when there are some. Most flows draw nothing. A block call's guard (`Calling`) asks `std::uncaught_exceptions` once, not twice: under WebAssembly's exceptions it is slow.

- **Samples hold no strings.** A sample's node and port are views of the run's graph, good while the run lasts, and its `series` numbers the (node, port) pair from 0, the same for the whole run. A pass copies no name and looks up no monitor by name: the run knows a Scope's or a Graph's series by index, a monitor reads its input in place, and the output wired into each monitor input is resolved when the run starts. A sink keys what it keeps on `series`: the station ABI looks each series' names up once, not each record's.

- **Progress when it moves.** A frame sends `run.progress` when the fraction moved by a thousandth of the run at least, and at the end; a run in real time still sends every frame's. A run as fast as it can made thousands of them a second, each a JSON message, for a bar no one sees move by less.

- **Event functions once per step end.** A run that watches zero crossings or a Model's events evaluated them at each step's start and again at its end, re-evaluating every continuous block for each. The end's values are the next start's when nothing they are functions of changed in between: the run keeps the time, the state and each function's inputs from the end, and after the next pass takes the kept values when all are the same bit for bit (and no param changed and no event came). A Values block's zero crossings, a Values Model's events, a story, a domain state or a station object that steps itself always have them evaluated again. Nor does a step that watches events evaluate the derivatives at its start any more: only logging between steps uses them.

- **Models of numbers.** A `NumericModel` ([[guides/stations/write-a-cpp-station]]) gives its derivatives, outputs and event functions into arrays from x and u as arrays. In a run, u is its linked block's input array and its outputs are written in place, as a numeric block's. The station ABI hands it the host's x, u, dx, y and g as they are. `Values` Models are deprecated with `Values` blocks. QA's Articula stations in the benchmark are still `Values` Models: they move when Articula's generator does ([[guides/stations/write-a-cpp-station]], "What Articula's generator changes").

## The pass on slots

In a run on the clock, a numeric node keeps its outputs in the run's **slots**: one buffer of doubles that `plan()` makes and never resizes while the run lasts. Slot 0 is always 0, which is what an unwired input reads. `Run::plan_slots` works out each node's output slot and who reads it, so a wired input is read from its source's slot, not from a map of `Values`. A monitor that shows its input as it comes is sampled from the slot too.

So a node's `Values` hold its outputs only when the node mirrors them. A host that reads a node's outputs, such as the station ABI's `on_pass`, calls `Run::outputs_of`, which writes the slots into the `Values` first.

States move the same way, without a vector per call: a numeric block copies its state with `NumericBlock::state_into` and takes it back with `set_state_from`, whose defaults adapt `state()` and `set_state()`. A Model takes a state from a span with `Model::set_x_from`.

## See also

- [[technical/station-modules]]
- [[technical/development]]
