# Station modules and the ABI

What a station looks like to its host.

## The station ABI

`paperboat/system.h` (`PB_SYSTEM_ABI 2`) is what a station module exports, so Simplicial's station host and JulixBase.jl run a station's systems and flows ([simplicial#256](https://github.com/paperboatlab/simplicial/issues/256)). It is plain C; the run core implements it in `core/src/system.cpp`, and a native build has it too, for tests and native hosts.

Conventions:

- **Handles and statuses.** A call that makes something returns a handle (\> 0) or a status below 0 (`PB_E_ARGUMENT`, `PB_E_STATE`, `PB_E_NOT_FOUND`, `PB_E_FAILED`, `PB_E_UNSUPPORTED`). The others return `PB_OK`, `PB_DONE` or a status, and `pb_error()` gives the last error's message.
- **Text.** Text goes in as UTF-8 with its length and comes out NUL-terminated, owned by the module. The host writes into the module's memory with `pb_alloc` and frees it with `pb_free`.
- **JSON goes in only:** a station object's props, a flow, its station and variables, and a run's settings, in the shapes a `.psf` and `graph.run` use. The module parses them, so every host gets the same doubles from the same text. Samples come out as flat records, never as JSON.
- **Nothing on stdout.** A run's logs and its other messages are read with `pb_run_messages`.
- **Opening.** `pb_open(descriptor)` opens the station once from its descriptor's text, which the host hands in. The module asks its entry for the `Station` (`core::set_system_opener`).
- **Numbers cross as flat arrays of doubles** in a fixed order (states, inputs, outputs and parameters as `pb_system_name` lists them), never as maps. What is behind them (the SDK's `Values`, the engine fast path's spans) can change without a new `PB_SYSTEM_ABI`.
- **A NaN is one value.** Any double that comes out may be NaN, and under WebAssembly a NaN's sign and payload differ by CPU (see "The NaN rule"). A host canonicalises NaNs, or compares two doubles as equal when both are NaN; it never compares a NaN's bits.
- **In WebAssembly** (wasm32), every pointer and `size_t` is an `i32` offset into the module's `memory` (little-endian), `int32_t` and `uint32_t` are `i32` and `double` is `f64`. `pb_record` is the only struct that crosses: 32 bytes, 8-aligned, with node, port, kind and components at offsets 0, 4, 8 and 12, `t` at 16, first at 24 and count at 28. The header lists them for a host in another language.

**A system** is a station object type whose instance is a `Model`:

- `pb_system_new(type, props)` makes one with its props.
- `pb_system_count`, `pb_system_name` and `pb_system_unit` list its states (`Model::states`), inputs and outputs (its linked block's ports) and parameters (its number props, in order).
- `pb_system_kind` says whether it is an ODE or linear, and for a linear one `pb_system_matrices` gives A, B, C and D (`Model::linear`).
- `pb_system_start` gives x0, `pb_system_parameters` the parameters' values, and `pb_system_f` and `pb_system_g` call `derivatives` and `outputs`. `g` gets the inputs only with feedthrough, as a run gives them.

**A hybrid system** is one with events: `pb_system_count(s, PB_EVENTS) > 0`, counted once when it is made, at t = 0 from its start with every input at 0 (a `NumericModel`'s `event_count()`).

- Its kind stays `PB_KIND_ODE`. It is never linear: `pb_system_matrices` gives `PB_E_UNSUPPORTED`.
- `PB_DISCRETE` lists its discrete states' names and units. `pb_system_discrete` and `pb_system_set_discrete` get and set them, so a host saves and restores them with x. `f`, `g` and the events read the system's discrete state as it is now.
- `pb_system_events(t, x, u)` gives its event functions; an event is a sign change of one. `u` always goes in.
- `pb_system_event(which, t, x, u)` takes event `which`: `on_event` changes x in place and the discrete state inside the system. If it throws (an event iteration that doesn't settle), whatever it throws, it gives `PB_E_FAILED` and leaves both as they were. An event that resizes the discrete state fails the same way and has it put back (`Model::restore_d`), so `pb_system_discrete` always writes exactly `PB_DISCRETE` values. A call giving another number of event functions is `PB_E_FAILED` too.
- For DifferentialEquations.jl, `pb_system_events` is a `VectorContinuousCallback`'s condition and `pb_system_event` its `affect!`.
- A run makes its own instances from props, so a system's discrete state never reaches one.

**A run** runs on the clock, a major step at a time (`SteppedRun`), and its host paces it:

- `pb_run_flow(graph, station, variables, settings)` runs a flow, its inputs being engine blocks.
- `pb_run_system(system, settings)` runs one system. Before the first step, `pb_run_table` gives an input from a table (linear between its rows or held, its end rows held outside them; its rows end the solver's steps) and `pb_run_callback` gives one from the host's u(t), which isn't guaranteed. An input given neither is unwired. The run is the engine's own: the system's linked block fed by internal source blocks, so its bits are those of a flow with the same inputs.
- `pb_run_step(run, y, &t)` takes the pass at `t` and advances the state. For a system run it writes the outputs that pass gave into `y`. It returns `PB_DONE` from the last step, whose `t`, `y` and records are valid like any other's; a call after it gives `PB_E_STATE`.
- `pb_run_records` hands out the samples since the last call as 32-byte `pb_record` s: node, port, kind, components, time, and where the values are (`pb_run_values`, or `pb_run_text` for text). Names come from `pb_run_name`, and a vector's components are a JSON list of ids and units.
- Only a run on the clock is supported. A Step flow, a run-once or a station's own executor gives `PB_E_UNSUPPORTED`.

**The Station page** (ABI 2, [paperboat#301](https://github.com/paperboatlab/paperboat/issues/301)) is what Paperboat's station host serves from a module. The host keeps the protocol (`Session`: the socket, the station and variables the page set, the batching of samples, run records); the module computes every answer, with the same code as a station's own process (`core::Page`, `core/page.hpp`). ABI 1's calls are unchanged. ABI 2 adds imports, so a host that knows only ABI 1 can't instantiate an ABI 2 module (its linker lacks `emit`, `records` and `poll`): a host reads the module's ABI before it instantiates it (`station.wasm.json`'s `abi`, or the module's imports), and checks `pb_abi()` after.

- `pb_page_new(psf, run)` makes a page over the open station, with the flow file it was started with (`--psf`, or nothing) and run settings over the station's own (`station.toml`'s `[run]`, or nothing), and `pb_page_free` drops it.
- `pb_page_info` and `pb_page_hello` give what the handshake needs (the engine, domain, run settings and their `mode`, the starter station and variables; the station view, flows, catalog and starter graph).
- `pb_page_show(station, variables, report)` gives `{"messages": [...]}`: the scene, after a `variables.values` when `report`. `pb_page_values` gives the variables' values, `pb_page_analyse` an `analysis.result` and `pb_page_flow_start` a flow file's start. A station or variables that don't resolve give `{"error", "kind", "at"}` (`kind`: `variables` or `station`), a flow file that can't be read `{"error"}`.
- `pb_page_run(page, id, graph, station, variables, settings, paced)` is a whole run in one call, as the station's own `core::run`: Step flows, run-once and a station's executor too. It returns `PB_OK` when it is done, `PB_CANCELLED` when the host stopped it and `PB_E_FAILED` when it failed. `paced` 0 never paces in real time (a headless `--run`); otherwise the run's settings say, and the module sleeps through WASI's clock.
- As it runs, the module calls the host's imports with the run's handle: `paperboat_host.emit(run, text, size)` with each message as JSON, `paperboat_host.records(run, count)` with each batch of samples (read as `pb_run_records`' are, with `pb_run_record_data`, `pb_run_values`, `pb_run_text` and `pb_run_name`), and `paperboat_host.poll(run)` between steps or frames, which returns non-zero to stop the run. During a poll the host gives the run what the page sent: `pb_page_keys(run, keys)` (a JSON list of key codes held down), `pb_page_tune(run, variables)` and `pb_page_speed(run, speed)`.
- A record whose `kind` has `PB_RECORD_INDEX` set has a whole index for `t` (a run-once Graph by index); the host writes it as an integer, as the station's own `signal` message does.
- A native host gives the three functions with `pb_set_page_host`; a module's entry gives its imports. A host that calls only systems and stepped runs (JulixBase.jl) still links the three imports, with functions that do nothing (`poll` returning 0): the module imports them whether or not a page runs.

`system_test.cpp` drives the ABI as a host would. A flow's records and messages are a `SteppedRun`'s, field for field; a page's answers and its run's messages and records are those of the station's own page. A system fed a held table gives the bits of a flow with a Number, and `y` is `pb_system_g` at each step. It also covers the callback, every refusal, natively and under Wasmtime.

## The station module

A station's module, `station.wasm`, is its own C++ compiled with the run core into one WebAssembly file that Simplicial's station host and JulixBase.jl both run ([simplicial#256](https://github.com/paperboatlab/simplicial/issues/256)). It is built from the station's folder as it is:

```sh
scripts/build_station_module.sh <station dir> [<out dir>]   # prints <out dir>/station.wasm
```

- **What goes in.** The station's `main.cpp` and every `.cpp` under `domain/`, unchanged, and every `.c` there, compiled as C (a Modelica external function's C sources, which Articula copies under `domain/externals/`; [#346](https://github.com/paperboatlab/simplicial/issues/346)), with the run core, the built-in toolkits, the optional toolkits it links (`STATION_TOOLKITS`, below), and the module's entry (`core/src/station_module.cpp`). The station's own `CMakeLists.txt` builds its native program and isn't read. `engine/cmake/station_module/` is the project that builds it, and `paperboat_add_station_module` (`engine/cmake/StationModule.cmake`) makes a module target in any WebAssembly build of the engine.

- **The WebAssembly SDK.** `scripts/build_wasm_sdk.sh <prefix>` installs the run core for WebAssembly under `<prefix>`: its static libraries (SUNDIALS included), headers, the module's entry and `lib/cmake/Paperboat`, whose `find_package(Paperboat)` defines `paperboat_add_station_module`, with a copy of the `station_module` project (`lib/cmake/Paperboat/station_module`) that builds against that SDK. With `PAPERBOAT_SDK=<prefix>`, `build_station_module.sh` uses it instead of the engine's sources, with no network. Paperboat's build image carries it ([paperboat#300](https://github.com/paperboatlab/paperboat/issues/300)). The SDK's place is mapped to `/paperboat/sdk`, so a module is the same bytes wherever the SDK is installed, and the same as one built from the engine's sources. `PAPERBOAT_BUILD_IMAGE` (the image's name and version) is what `station.wasm.json` records as `build_image`. `scripts/test_wasm_sdk.sh` checks it all.

- **Optional toolkits** ([paperboat#392](https://github.com/paperboatlab/paperboat/issues/392)). A station that imports `control`, `optimization` or `opencv` links it into its module, as a static library: nothing is loaded at run time. `STATION_TOOLKITS` names them (`control;opencv`), and the module build finds each in `STATION_TOOLKIT_DIRS`, then the SDK's `toolkits/`, with the toolkits it needs (control brings optimization); an entry that isn't a name is a library, linked as it is. The station's `main.cpp` registers them as a native station does (`control::register_control(r)`), and sees `PAPERBOAT_HAS_<TOOLKIT>` (`=1`) for each one linked by name, as its native `CMakeLists.txt` defines it (example 08 takes its OpenCV path by `PAPERBOAT_HAS_OPENCV`). They are built against an installed SDK, the way an installed Simplicial builds a toolkit as a plugin, but static, by `engine/cmake/toolkit_module/` (installed with the SDK):

  ```sh
  scripts/build_wasm_deps.sh <prefix> osqp opencv nlopt           # their dependencies, into the SDK
  scripts/build_wasm_toolkits.sh <prefix> <optimization> <control> <opencv>   # each toolkit's engine/toolkit/<name>
  ```

  The dependencies are pinned by sha256 and built with the run core's flags: OSQP 1.0.0, NLopt 2.11.0, and OpenCV 4.12.0's `core`, `imgproc` and `imgcodecs`, with PNG and JPEG only. That OpenCV has no threads (`parallel_for` runs serially) and no SIMD intrinsics, so its filters are slower than a native build's. libpng and OpenCV's codecs use `setjmp`/`longjmp`, which WebAssembly runs on the same exception handling the module uses (`-mllvm -wasm-enable-sjlj`). Ipopt doesn't build for WebAssembly (its linear solvers are Fortran): nonlinear problems move to NLopt (SLSQP for constrained ones), whose results are the same bits as a native build's, and control's `nmpc` to an SQP on OSQP (paperboat#392); Ipopt stays an option natively where it is installed. Each toolkit installs as `<prefix>/toolkits/<name>/`: its library, headers, `toolkit.toml` and `paperboat-toolkit.cmake`, which defines `paperboat::toolkit_<name>` and gives its version and the hash of its sources (its `CMakeLists.txt`, `toolkit.toml`, `include/` and `src/`), and its web part, `web-dist/` (`scripts/bundle_web_part.sh`, the bundle `toolkit install` makes; with `ESBUILD` or `esbuild` on `PATH`). Paperboat's build image carries the three at their releases. `paperboat module build` puts the web parts of the toolkits a module links in `$PAPERBOAT_HOME/web-parts/<name>@<version>/`, and the page server lists and serves them like an installed toolkit's (an installed one first, else the newest; paperboat#452), so the page shows the toolkit's own faces. `scripts/test_wasm_toolkits.sh` builds them all and runs the cart-pole's and the parts counter's starters from their modules.

- **The entry.** The module is a WASI reactor. A host instantiates it, calls `_initialize`, then the station ABI. At `pb_open` the entry runs the station's `main()` once. Inside a module, `paperboat::main` keeps the `Station` for the ABI instead of serving. `load_descriptor_file` reads the descriptor text the host handed in, so the module reads no file.

- **What it exports:** `memory`, `_initialize` and the station ABI, nothing else.

- **What it imports:** `paperboat_host.input` (the host's u(t) for a callback input), `paperboat_host.emit`, `.records` and `.poll` (a page's run, ABI 2) and WASI. A host gives WASI with no environment and no arguments, and keeps stderr for the station's own messages. Its files are the station's (paperboat-station, paperboat#392): the station's folder read-only as `/` and its `output/` read-write as `/output`, so a file param named relative to the station reads, and a block writing into `output/` writes; nothing outside the folder opens. The C library still imports WASI's file, clock and random functions, but with nothing given they find nothing.

- **Random blocks without a seed.** A Random block whose `seed` is 0 draws its seed from WASI's `random_get`. The host draws one seed for the run when it starts, gives every `random_get` of that run from a generator seeded with it, and writes the seed in the run's record; a run replays bit for bit from its seed. Parity fixtures (W5's, the tests') always give their random blocks explicit seeds.

- **The host's engine.** Exceptions on (the new encoding), relaxed SIMD off, threads off, and Wasmtime's NaN canonicalisation off (its default).

- **Size.** Debug sections are stripped: the test station's module is about 5 MB.

- **The same bytes wherever it is built.** The build maps every absolute path a module could hold (`__FILE__` in SUNDIALS' error macros and in asserts) to fixed names: the engine's sources to `/paperboat/engine`, the build tree and its `_deps` to `/paperboat/build`, the station's folder to `/paperboat/station` and wasi-sdk to `/wasi-sdk` (`-ffile-prefix-map`). So a module's sha256, which a `.pst` records, depends only on its sources and toolchain.

`scripts/test_station_module.sh` builds the test station (`engine/tests/module-station`: a linear tank with feedthrough, also built natively as an ordinary station) as `station.wasm`. It then drives it from `engine/tests/module-host`, a native host on Wasmtime's C API (pinned by sha256, `WITH_C_API=1 scripts/wasm_toolchain.sh`). The host checks, bit for bit:

- a system's names, kind, matrices and start;
- f and g against one correctly rounded operation each;
- the flow run's levels against the same system fed a held table;
- `y` against `pb_system_g` at every step;
- a callback's input as the host gave it.

It then builds the module again from a copy of the engine and the station in another folder, and checks the two modules are the same bytes, with no path of the machine in them. CI's `wasm` job runs it.

### In a .pst

A `.pst` carries the module next to the station's C++ project, which stays its source. `scripts/package_station.py pack` (`paperboat pack`) takes `station.wasm` from the station's top folder, or from `build-wasm/` where `paperboat module build` (and `scripts/build_station_module.sh`) puts it. It needs the `station.wasm.json` the build wrote beside the module: the ABI it exports (`PB_SYSTEM_ABI`), what built it, the hash of the sources it was built from, and the module's own `sha256`. A module without one isn't packed. `build-wasm/` and `station.wasm.json` aren't packed themselves; unpacking writes `station.wasm.json` back beside the module from `PACKAGE.json`'s entry (start still checks the module's bytes against its `sha256`), so a `.pst`'s current module starts in the station host as it is, with no podman or docker (paperboat#301). A station whose folder can't be written (an example a package installed is read-only on disk) or that is an example keeps its module where its native build goes, `$PAPERBOAT_HOME/cache/simplicial/examples/<name>-<hash>/build-wasm/` (`examples::module_dir`): start builds it there with `paperboat module build <station> --to <that folder>` (`package_station.py module --out`) and finds it there next time, so the example opens and runs where it is installed. `PACKAGE.json` gets:

```json
"module": { "path": "station.wasm", "sha256": "…", "abi": 2, "build_image": "paperboat-runtime-wasm-build:0.4.0-dev-r3",
            "build_digest": "sha256:…", "sources": "…" }
```

- **Never a stale module.** `sources` is the sha256 of one line `<path> <sha256 of the file>` per file of `main.cpp` and everything under `domain/`, sorted by path, then one line `toolkit/<name> <version> <sources>` per optional toolkit the module links, sorted by name (a station with none hashes as before). Every line is its fields separated by one space and ended by `\n`; paths are relative to the station's folder, with `/`; hashes are lowercase hex. A toolkit's `<version>` is its `toolkit.toml`'s `version` and its `<sources>` the sha256 of the same kind of lines over its `CMakeLists.txt`, `toolkit.toml` and every file under `include/` and `src/`, paths relative to the toolkit's folder, sorted by path. For the cart-pole:

  ```text
  domain/cart_pole.cpp 3f1c…\n
  domain/cart_pole.hpp 0d58…\n
  main.cpp 9a07…\n
  toolkit/control 0.3.0 c41e…\n
  toolkit/optimization 0.1.1 7b2d…\n
  ```

  `pack` gets those toolkits from `paperboat module toolkits <station> --json`, so a build image that carries another version of one makes the module stale; a Paperboat without that command leaves them as `station.wasm.json`'s `toolkits` says. The module build writes it each time it runs (`engine/cmake/station_module_about.cmake`), and `pack` computes it again from the station's folder: a module built before a source changed, or a file was added or removed, isn't the one packed. `test_station_module.sh` checks the two hashes agree.

- **Never a module changed after its build.** `station.wasm.json`'s `sha256` is the module's as its build wrote it; `pack` refuses a module whose bytes are no longer those (patched or swapped since), or a `station.wasm.json` that doesn't give it.

- **A C++ station always carries its module** (paperboat#300). For a station whose `station.toml` says `language = "cpp"`, `pack` builds a missing or stale module first (other sources, changed bytes, a `station.wasm.json` that doesn't say them, or an ABI older than `PB_SYSTEM_ABI`, 2: `pack` takes only ABI 2 modules) with `paperboat module build <station>` (`$PAPERBOAT_BIN`, else `paperboat` on `PATH`): in Paperboat's build image, so the host needs no compiler or CMake, and the same sources give the same bytes on every machine. What the build says as it goes (pulling the build image, the first time, with the usual progress, then building) shows as it comes, on `pack`'s stderr. It then checks the new module as above, and packs it; a stale `station.wasm` at the station's top folder (from an unpacked `.pst`) never hides the one just built in `build-wasm/`. With no podman or docker the build image can't run, and `pack` refuses, naming the cause and the fix (*install podman (podman.io), then try again*): it never packs a C++ station without its module. A build image that builds an older ABI (Paperboat 0.4.0's builds ABI 1) can't help by building again: `pack` says this Paperboat is too old and to install 0.5.0 or newer (`MIN_PAPERBOAT`), or, when the running `paperboatd` that built it is another version than the CLI, to stop it with `paperboat daemon stop`. A C++ station that runs natively (a toolkit the build image lacks) is the exception: it packs with no module, and `PACKAGE.json`'s `native` says why. A station that runs an FMU (Articula's FMU path, articula#186) isn't packed: `StationManager::fmu_refusal` names `articula export --from-pst`, as its start and `check` do. A Python or Julia station is packed as before, with a module only if one is there.

- `format` stays 0, so older readers ignore the key. A station without a module packs as before, with no key.

- `build_image` names the build image and its version (`paperboat-runtime-wasm-build:<version>-r<n>`); a module built with `scripts/build_station_module.sh` on the host names wasi-sdk and the engine's version.

- `build_digest` is the digest of the build image that built the module (`sha256:…`), as `paperboat module build` writes it in `station.wasm.json`. **Never a module from another build image** (QA B2): when `paperboat module toolkits <station> --json` names the image it builds with now (`build_digest`), a module built in another, or in one that didn't say (a module built before), is stale and built again, a `.pst`'s too, so an upgrade's new image (its SDK, its toolkits' web parts) reaches every module. When it can't be built (no podman or docker), one stale only by its image still runs and packs as it is. A Paperboat that names no digest (0.5.0) decides as before.

- `unpack` verifies by default (`--no-verify` skips it). It refuses a package whose module is missing or isn't the bytes its `sha256` names, whatever the files list says. `info` shows the module.

- A `.pst` received without a module, or with an older ABI, is built again in the build image when it starts, by Paperboat's station host, not here.

## Stations that Articula generates

A generated station derives from `paperboat::NumericModel`. Its `eval(t, x, in)` takes spans and reads inputs by place; derivatives are written in the states' order and outputs in the linked block's outputs' order. A hybrid model has `event_count`, `events_into` and `take_event`, with its discrete state in `discrete()` and `d()`.

## See also

- [[reference/station-files]]
- [[technical/architecture]]
