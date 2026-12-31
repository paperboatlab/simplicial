# Paperboat protocol v0

One WebSocket between the UI and a station (the C++ engine, or any example station).
Every message is a JSON object with a `type` field. The UI holds no domain knowledge:
the palette, node forms and 3D view are built only from what the station sends. Message
shapes are defined by the JSON Schema in [schema/paperboat-0.schema.json](schema/paperboat-0.schema.json)
(`$defs/toUI`, `$defs/toStation`); this page explains them.

A run's results are not a protocol message: `paperboat run --record <dir>` writes a
[run record](schema/record-0.schema.json) with the messages the run sent (#277). Its `scene` is the
Station's motion: each frame at its `scene.patch`'s own `t`, so a flow with no Scope replays from it too, kept
within the replay's budget (20 000 frames or about 64 MB, as the page estimates it: the engine's JSON takes up to about twice that; past it, neighbouring frames merge evenly into the
later one, the first and last kept, and `scene.thinned` says it keeps 1 frame in that many, #289).

Default address: `ws://localhost:51301`.

## Station → UI

| `type`         | Fields                                      | Sent                         |
| -------------- | ------------------------------------------- | ---------------------------- |
| `hello`        | `protocol: "paperboat/0"`, `engine: string`, `station?: { view: "scene" \| "graph" \| "web", page?: string, visible?: boolean, orientation?: "cube" \| "axes" }`, `run?: RunSettings` (its defaults), `toolkits?: ToolkitStatus[]` (without `versions` and `default`: `toolkit.versions` asks for them), `flows?: FlowType[]` (the flow types a sheet may be, #9), `server?: string` (who it is: new each start, kept by a restart; a page that hears another on its address stops, #395), `files?: true` (the station answers `file.get`), `person?: string` (who this connection is among those who watch runs; present: the station takes `flow.watch`, see [Watching runs](#watching-runs)). A station host may leave out, from any message, the keys an older engine's schema refuses (`core::set_schema_keys`) | on connect. A station whose `view` is `web` is drawn as `scene`: its own page (`station.page`) isn't shown (#860) |
| `catalog`      | `blocks: BlockDef[]`, `connectors?: Connectors` (see below), `objects?`, `board?`, `targets?: TargetDef[]` (the boards a flow can be built for, see [Boards](#boards)) | on connect                   |
| `scene`        | `entities: Entity[]`, `view?: View`         | on connect, and on reset     |
| `graph.load`   | `graph: { flow?, nodes, edges }`            | on connect (starter graph), after `station.load` and `variables.load`: the starter is complete once it is here |
| `station.load` | `station: Station`                          | on connect, before `graph.load`, if the station has a starter (its descriptor's `[station]`) |
| `variables.load` | `variables: Variable[]`                   | on connect, before `graph.load`, if the station has default variables (its descriptor's `[[variables]]`) |
| `variables.values` | `values: { name: value }`, `error?: string`, `at?: string` | on connect and after each `variables.set`: what every variable comes to (a formula's result), or why they don't hold (`at`: the variable or block at fault) |
| `variables.remote` | `source: string`, `variables: Variable[]` | another app's live variables (Julix's session), on connect and whenever it sends them; empty once it disconnects. Read-only, never part of the flow |
| `variables.patch` | `values: { name: value }` | during a run, when a block set tunable variables (`Context::set_variable`, #166): what changed, formulas that follow included. The UI keeps the non-formula ones in the project; the station already keeps them for the next run |
| `scene.patch`  | `entities: ({id} & Partial<Entity>)[]`      | during a run                 |
| `run.queued`   | `run: string`, `after?: Person` (whose run is right before it), `flow?`, `by?` as `run.started` | in a shared hub, when a run waits its turn |
| `run.started`  | `run: string`, `duration?: number` (s of its clock, 0 until cancelled; a run-once has none), `flow?: string`, `by?: Person` (on a run others may watch: its flow and who started it), `formulas?: {block: {setting: number}}` (what the formulas typed into the settings of the Board's blocks came to) | when a run starts |
| `run.starter`  | `run: string`, `stops_in?: number` (s)      | to those who watch a run: its starter's connection is gone and it stops in `stops_in`; without it, they are back |
| `run.progress` | `run: string`, `fraction: number` (0–1)     | during a run: when it moved by a thousandth at least, at its end, and every frame of a run in real time |
| `run.speed`    | `run: string`, `speed: number`              | during a run, when it took a `run.speed` from the UI (#219): it goes on at this speed from now. The UI shows it as the run's speed |
| `signal`       | `node: string`, `t: number`, `v: number \| string \| number[]`, `components?: VectorComponent[]`, `port?: string` | per sample, for monitor nodes. A monitor with `sample_per_input` (a scope) sends one per wired input, `port` naming it (absent: the monitor's one input), and one with `whole_vector` keeps a vector whole. A number with `components` is one that the monitor computed: its unit is the one named there, or none, and not its source's. `t` is the x value: time in a simulation, list index otherwise; a Display monitor, and a Graph in a clock run (one trace per component), get a whole vector as `number[]` with its source component labels; a Graph in a run-once gets it by index. A layout instrument's optional `settings` is that instrument's own table (schema `InstrumentSettings`; its shape is the toolkit's, the engine only carries it) |
| `node.state`   | `node: string`, `state: "queued" \| "running" \| "done" \| "cached" \| "failed"` (later also `cancelled`) | A Step flow sends `running` when a path arrives at a block and `done` when it leaves; a run-once first sends every block `queued` (waiting its turn in this run), then each `running` then `done` as it evaluates them, or `cached` (no `running`) for a block whose outputs it reused from an earlier run (see [Caching](#caching)); any run sends `failed` for the block that failed it (an unknown type, an error), which the UI marks. A block still `queued` when the run ends (it failed or was cancelled first) never ran |
| `metric`       | `node: string`, `series: string`, `x: number`, `y: number`, `unit?: string` | A point of a series that isn't on the run clock (`Context::metric`): a solver's residual against its iteration, a sweep's cost against its case. `x` is the block's, or the series' next index (0, 1, 2…) when it gave none; `unit` is y's. A NaN or infinite point isn't sent |
| `monitor.state` | `node: string`, `state: "ok" \| "warn" \| "trip"`, `t: number`, `v?: number`, `port?: string` | When a monitor's state changes (`Context::monitor_state`: a Lamp lights or goes out), never for a repeat; every monitor starts a run at `ok`. `t` is when (the run clock, as a signal's), for a marker on the scope; `v` the value that changed it; `port` the input, for a monitor of several (absent: `in`) |
| `log`          | `level: "info" \| "warn" \| "error"`, `text`, `node?: string` | any time. `node`: the block or station object that wrote it, or that failed |
| `toolkits.status` | `toolkits: ToolkitStatus[]`, `changed?`  | when an optional toolkit's installation or busy state changes, and after a package change made anywhere (`changed`: the toolkits and the packages' subsystems `added` and `removed`, by their `kind`, the `package` and where it came `from`, paperboat#258). `ToolkitStatus.blocks` lists the block types a toolkit provides (as the package index says), so the UI names the toolkit to install for a missing block; on an installed toolkit, `ToolkitStatus.plugin` is the host plugin the engine loads for it, `"wasm"` or `"native"` (#426), as in `hello` |
| `run.finished` | `run: string`, `status: "done" \| "failed" \| "cancelled"`, `integrated?: "none" \| "clock" \| "solver"` (how the solver took part), `error?: string` (why it failed, when its host knows: a station module out of memory), `keys?: boolean` (whether a block looked at the keys held down), `stopped_by?: Person` (who stopped a watched run), `past?: true` (said to one who came to the flow after its end) | when a run ends |
| `run.sample_times` | `run: string`, `nodes: { [id]: { kind: "continuous" \| "discrete" \| "constant", period?: number, offset?: number } }` | when a run on a clock starts (#126): each block's and station object's sample time, resolved as Simulink's (a monitor isn't listed). The Flow's sample-time overlay colours blocks by it |
| `run.recorded` | `run: string`, `node: string`, `name: string`, `interpolation: "linear" \| "hold"`, `unit?: string`, `shape?: number[]`, `labels?: string[]`, `file?: string` | when a To series block takes its first sample: its samples in the run's results are the signal `name` (a vector's or matrix's elements row-major, `shape` saying which), and `file`, when set, holds that signal alone once the run ends |
| `series.state` | `run: string`, `node: string`, `name: string`, `kept: number`, `t: number`, `v?: number \| number[]` | what a To series has kept, at most ~20 a second and once more when the run ends: the samples kept (at most its limit) and the last one, for its tile. Not recorded |
| `file` | `name: string`, `at: number`, `size: number`, or `name`, `error: string` | the answer to `file.get`. A piece of the file comes in a binary message, why there is none in a text one: see [Files](#files) |
| `analysis.result` | `id: string`, `analysis: string`, `result?: unknown`, `error?: string` | the answer to `analysis.request` ([paperboat#370](https://github.com/paperboatlab/paperboat/issues/370)): the analysis's own result (its toolkit's panel reads it), or why there is none |
| `tune.result` | `id: string`, `pid: string`, `plant?: { num, den, delay }`, `measured?: [node, port]` (what is compared with the set point), `kind?: "PI" \| "PID" \| "PD"`, `step?`, `load?`, `load_at?: number` (from rest, the set point jumps by `step`; at `load_at` a load comes on the PID's output), `t?: number[]`, `now?`, `new?` (a loop: its `gains`, `stable`, `crossover`, `gain_margin`, `phase_margin`, the numbers of its answer `rise_time`, `overshoot`, `settling_time`, `drop`, and at the times `t` what it measures, `y`, and what the PID gives, `u`), `error?: string`, `block?: string` | the answer to `tune.request`: the plant the PID drives, the loop with the gains it has and with new ones, its limits, filter and anti-windup in both; or why there are none and the block that is the reason |
| `tune.measuring` | `id: string`, `pid: string`, `measured: [node, port]`, `around: number` (where the measured value stood), `held: number` (the PID's output there), `push: number` (how far that goes to each side), `band: number` (how far the measured value may go), `swing?`, `period?: number` (of the last whole period), `done`, `of: number` (periods), `t`, `y`, `u: number[]` (the new points: what is measured and what the PID gave) | while a PID's plant is measured (`tune.measure`), at most ~20 a second |
| `tune.measured` | `id: string`, `pid: string`, `plant?: { num, den, delay, speed, around, held }`, `fit?: number` (how much of the movement the plant gives back, %), the numbers of `tune.measuring`, `error?: string`, `block?: string` | the measuring is over, once per `tune.measure`: the plant, for `tune.request`, or why there is none (the measured value left its band, `tune.stop`, the run ended, the PID is at its limit) |
| `target.state` | `on: string`, `state: "ready" \| "writing" \| "building" \| "sending" \| "running"`, `plugged: boolean`, `port?`, `ports?: { port, name, board }[]`, `uploaded?: number`, `size?: { flash, ram }`, `sent?: number`, `step_us?`, `late?`, `live?: { node, setting }[]`, `refused?: { why, text, node?, command? }` | how a board stands, see [Boards](#boards) |

## UI → Station

| `type`       | Fields                     |
| ------------ | -------------------------- |
| `graph.run`  | `graph: { nodes, edges }`, `station?: Station` (the station's current one if absent), `settings?: RunSettings` (overrides the station's defaults for this run), `variables?: Variable[]` (the station's current ones if absent), `measure?: { id, pid, strength?, band? }` (a run to measure a PID's plant: as `tune.measure`, from where the run would have ended, and it ends when that is over) |
| `station.set` | `station: Station`: an edit on the Station page; the station checks it and answers with a `scene` (or a `log` error) |
| `variables.set` | `variables: Variable[]`: the user's variables changed; the station checks them, keeps them for the next run and answers with a `scene` (the station they shape), or a `log` error. During a run it answers with `variables.values` only, and the run takes the `tunable` ones (below) |
| `variables.set` with `source` | `source: string` (`"julix"`), `variables: Variable[]`: another app's live variables. The server keeps each connection's list apart (not this session's flow) and shares them merged, a name in a later list over the same name in an earlier one: every page gets `variables.remote` (`source`, `variables`; `GET /variables.remote` gives the same). An empty list, or that connection closing, takes away only that connection's (every Julix window connects, one with nothing to share too). Every resolve takes the flow's own variables first and these under the names left |
| `run.cancel` | `run?: string`: this connection's own run when absent; else one it started, or the one of the flow it shows |
| `flow.watch` | `flow: string`: the flow the page shows now, as `graph.run`'s `flow_file` says it (empty: not saved); `renamed?: true`: the same flow by another name (Save as); `results?: string`: the run that the page shows of it, by its results' name (`run.finished`'s `results.run`), so that they stay: the station may have restarted since. See [Watching runs](#watching-runs) |
| `run.speed`  | `speed: number` (as `RunSettings.speed`: times real time, 0 as fast as it can): the speed changed during a run (#219). The run goes on from where it is at the new speed, neither jumping ahead nor stalling, and answers with a `run.speed`. One out of range is refused with a `log` error; between runs (the run ended on the way) it is ignored, as the next `graph.run` brings its own speed. `run?: string`: a watched run of this person's, started by another connection |
| `input`      | `key: string`, `run?: string` (as `run.speed`'s), and either `down: boolean` (`key` is a `KeyboardEvent.code`, e.g. `"Space"`, a Switch's id, or a Choice's button, `"<id>:<place>"`) or `value: number` (`key` is a Slider's or a Knob's id: the run takes the number at its next step and holds it to the block's From, To and Step; every run starts at the block's `initial`) |
| `file.get` | `name: string`, `at?: number` (0): the file of a mesh, from byte `at` on, to a station whose `hello` says `files: true`. See [Files](#files) |
| `station.restart` | — (restarts the station process with its startup arguments) |
| `toolkit.install` | `name: string`, `version?: string` (installs the named toolkit, as Paperboat lists it, and rebuilds the engine; version is tag like `0.1.0` or `dev`) |
| `toolkits.list` | — (asks how the toolkits are now: one may have been installed in a terminal. A `toolkits.status` without `versions` answers) |
| `toolkit.versions` | `name: string` (requests available release tags for the named toolkit) |
| `toolkit.uninstall` | `name: string` (removes the named toolkit and rebuilds the engine) |
| `analysis.request` | `id: string`, `analysis: string` (an `AnalysisDef` name from `catalog.analyses`), `graph: { nodes, edges }` (the part to analyse: its blocks and the wires between them), `inputs` / `outputs: [node, port][]` (its boundary: u fed from outside, y read outside), `options?` (the analysis's own), `variables?`. Answered with `analysis.result`, outside any run ([paperboat#370](https://github.com/paperboatlab/paperboat/issues/370)) |
| `tune.request` | `id: string`, `pid: string` (the PID's node id), `graph` (the whole flow), `kind?: "PI" \| "PID" \| "PD"` (absent: the gains it has), `crossover?: number` (how fast, rad/s; absent: found from the plant), `phase_margin?: number` (how calm, degrees; absent: 60; one the PID can't reach gives the nearest it can), `plant?: { num, den, delay, speed?, around?, held? }` (as `tune.measured` gave it: the answers start where it stood, `around` with the PID giving `held`, and the set point jumps by about a quarter of `around`; absent: as the wires have it, from 0), `variables?`. Answered with `tune.result`, outside any run. The loop is the one around this PID: a loop inside it stays closed, one outside it is open at this PID's set point |
| `tune.measure` | `id: string`, `pid: string`, `strength?: number` (times the push the station chooses, a tenth of the PID's limits; absent: 1), `band?: number` (how far the measured value may go to each side of where it stands; absent: a quarter of it, or of its set point). During this connection's run: this PID alone swings its output a little around where it stands, for four periods and within its limits, and then its gains go on. Answered with `tune.measuring` and `tune.measured` |
| `tune.stop` | — (ends the measuring; the PID's gains go on at once) |
| `target.watch` | `on: string` (a target's id; empty: the page shows no board), `port?: string` |
| `target.run` | as `graph.run`: `graph`, `flow_file?`, `station?`, `settings?`, `variables?`; `settings.on` says which board |
| `target.upload` | as `target.run`; the board is then left to run the program by itself. `controls?: {node: number}`: what each control of the Board keeps there, as the person confirmed it; one left out keeps where the flow starts it |
| `target.end` | `on: string`, `port?: string` (ends the program a board runs by itself) |
| `target.set` | `node: string`, `setting: string`, `value: number` (one of `target.state.live`, while the board runs) |

## Files

A mesh whose `src` names a file (`mesh_file` in C++; `"shape": "mesh", "src": "meshes/arm.stl"` in Python and Julia) has
its shape in the station's folder. The page asks for the file on the same WebSocket, where a guest of a shared hub
reaches the station too: `file.get` with the name, then with `at` where the piece it got ended, until it has `size`
bytes. Asking for a piece at a time leaves room for a run's messages between them.

- **A piece** (1 MB at most) is a binary message, the only kind there is: the length of a `file` message as JSON in four
  bytes, the lowest first; that message, `{"type": "file", "name", "at", "size"}`; then the bytes.
- **No file**: a `file` message as text, with `error` saying why.
- **What a page can ask for**: a mesh file (STL, OBJ, PLY, GLB, glTF) that an entity of the station has named since it
  started, and what such a file names itself, in its own folder or one in it: an OBJ's `.mtl` and its colour pictures, a
  glTF's `.bin` and pictures. Every other file of the station is refused, and so is a name that leads out of the
  station's folder and one that is a link.

## Watching runs

A station that says `hello.person` lets its connections see each other's runs: in a shared hub everybody's, on your own
computer your windows'. A page says the flow it shows with `flow.watch`, before it sends anything about that flow. A
`graph.run` whose `flow_file` is the flow its own connection shows is a **watched** run:

- The flow has one at a time: another connection's `graph.run` for it is ignored.
- Every connection that shows the flow gets the run's messages as its starter does, each with `run` (the id, unique on
  the station; a `signals` batch has it once, for all its samples).
- One that comes to the flow while it goes gets what it said so far first, from `run.queued` or `run.started`, then
  the rest; after its end, the flow's last run, until the flow runs again or the station stops (256 MB of them in all,
  the oldest going first). What is kept is what a page keeps: a long run's samples and scene moves are thinned over its
  whole span. The end of a run that was over before it came says `past`: shown, and no news.
- A connection with more than 4 MB unsent gets nothing more until it has sent them, then what it missed, as it is
  kept (all that is kept, once that run is no longer its flow's). The run waits for nobody.
- Anyone who shows the flow may stop it (`run.cancel` with its `run`); `run.finished` says who in `stopped_by`. Its
  speed, keys and switches are its starter's, from any connection of theirs.
- A connection that shows a flow with somebody else's run gets no `scene` for its own `station.set` or `variables.set`:
  the run has the scene. A connection that shows another flow than its own run's changes nothing in that run.
- It outlives its starter's connection by 30 s, so a reload finds it; a connection of the same person that shows the
  flow holds it. The others hear `run.starter` when it goes and when it is held again. Signing out of the hub ends it
  at once.

A `Person` is `{person, name?, color?}`: `person` as `hello.person` says it, `name` and `color` from the hub's gateway.

## Shapes

```jsonc
// BlockDef: one entry in the flow palette
{
  "type": "sine",                  // unique id of the block type
  "label": "Sine",
  "description": "A smooth wave: amplitude, frequency, phase.",  // optional: one line, shown on its card
  "kind": "function",              // source | probe | function | monitor
  "inputs":  [{ "id": "u", "type": "signal" }],
  "outputs": [{ "id": "y", "type": "signal" }],
  "params":  [{ "id": "amplitude", "type": "number", "default": 5 }],
  // other param types: { "type": "boolean", "default": true } (a checkbox; 1 or 0 to the block),
  // { "type": "text" | "key" | "file" | "variable" | "matrix", "default": "…" },
  // { "type": "enum", "options": ["in-out", "in"], "default": "in-out" } (a choice; the block gets its index)
  "group": "base",                 // optional palette group: the domain, or a toolkit package
  // optional, how to draw it (a hint: absent, or a UI that ignores it, draws the normal card).
  // compact: a small plate with a glyph, bare port dots (names on hover) and a caption with the
  // block's name and value. glyph: a few characters drawn as text,
  // shown when there is no view.icon (built-in curves such as gain are icons); value: an expression of the params. Every key is optional.
  "view": { "compact": true, "glyph": "gain", "value": "{k}" },
  // view.icon (optional, additive): a custom look, drawn instead of the glyph; see "Custom block look"
  "feedthrough": false,            // optional: its outputs don't depend on this step's inputs
                                   // (an integrator, a delay), so a feedback loop may pass through it
  "flows": ["signal"],             // optional (#9): the flow types it works in (signal, step, state,
                                   // model); absent: every one. The palette offers it only on a sheet
                                   // of one of these, and the engine refuses it on another
  // optional, a magic block: one form per way to use it, each with its own ports. Its enum
  // param "form" picks one (the first by default); inputs/outputs are the first form's.
  // A node takes the ports of its form, and the engine makes the block that form needs.
  // optional: the id of a text param that decides the inputs, one per sign character in it
  // ("+-+": a, b, c; + adds, - or − subtracts; at most 26, none reads as "++"), of the first
  // input's type. Sum's "signs". The UI and the engine both take the ports from the param.
  "ports_from": "signs",
  // optional: the id of a text param whose expression's free names (identifiers other than
  // pi, e, and built-in functions, in order of first appearance) become the block's inputs of
  // the first input's type. f(t)'s "f". Deleting a name removes its port and drops any wire to
  // it; renaming a name (x → dx) drops the wire to the old name rather than moving it.
  "inputs_from": "f",
  // optional: the id of a text param of names ("x v theta", space- or comma-separated) that
  // become the outputs, in order; the first vector input gets one component per name, and a
  // "units" param ("m m/s rad") gives each a unit by position. Demux's "names". With
  // ports_from "names" the same goes for the inputs (Mux). Bad names fail the run on the block.
  "outputs_from": "names",
  // optional: the id of a text param naming a series' elements ("x v a"; a matrix's rows split
  // by ";") that shapes the outputs, in the unit of the "unit" param. A form with no output gets
  // one port per element; else the first output is a number, a vector with those components, or a
  // matrix. From series' "columns".
  "series_from": "columns",
  // optional: the id of a matrix param with a row for each number of the first output (State
  // space's "C"). With one row the output is as the block declares it; with several it is a list of
  // numbers. A value that reads a variable leaves the port as declared in the UI, which has no
  // values there; the engine has them and takes the port from the value.
  "rows_from": "C",
  // optional: the id of a text param whose text is the unit of the outputs. A Slider's "unit".
  "unit_from": "unit",
  // optional: the block works element by element (Gain, Sum, Integrator, PID…). Its signal
  // ports carry "broadcast": true and also join a vector port. With a vector in, the station
  // runs it once per element and its outputs are vectors of that length; with numbers, as
  // before. Lengths are the station's to check; the UI never refuses a wire for one it can't know.
  "elementwise": true,
  "forms": [
    { "name": "signal", "inputs": [{ "id": "cond" }, { "id": "a" }, { "id": "b" }], "outputs": [{ "id": "y" }] },
    { "name": "step", "inputs": [{ "id": "in", "type": "step" }, { "id": "cond" }],
      "outputs": [{ "id": "yes", "type": "step" }, { "id": "no", "type": "step" }] }
  ]
}

// Entity: one thing in the 3D setup view
{ "id": "mass", "shape": "box", "pos": [0, 0, 0], "size": [1, 1, 1], "color": "#2f5d62" }
{ "id": "spring", "shape": "line", "pos": [-2.9, 0, 0], "to": [-0.5, 0, 0] }
{ "id": "body", "shape": "box", "pos": [0, 0.25, 0], "size": [1, 0.5, 0.6], "rot": [0, 1.57, 0], "scale": [2, 2, 2] }
// shape: box | sphere (size[0] = radius) | cylinder (size[0] = radius, size[1] = length along y) | line (pos → to)
// rot: optional, radians, applied in x, y, z order; scale: optional factors on top of size

// View: camera hint sent with a scene (default 3d)
{ "mode": "3d" }                                   // "grid": false hides the floor grid (default true; the user's own switch wins)
{ "mode": "3d", "camera": { "eye": [3, 2, 6], "target": [0, 0.5, 0], "fov": 40 } }
{ "mode": "3d", "floor": -1.2 }                    // the floor grid's height (default 0), under a model hanging from the origin
                                                   // where the camera opens and Home returns (default eye [2, 4, 8] at [0, 0, 0], fov 50)
{ "mode": "2d", "center": [6, 5], "height": 11 }   // orthographic, looking down −z

// RunSettings: hello.run (the station's defaults) and graph.run.settings (this run's
// changes; any but mode). A value out of range fails the run with a log, not the station.
// duration: 0 means run indefinitely until cancelled, a Stop block, or every path ending.
// on, port, late, keep: the board it runs on instead (see Boards). Absent: this computer.
// emulated: with on, the board's emulator in the board's place (see Boards).
// behind: what is behind the pins, where a station's ports say which pins they are (see Boards).
// Absent: the station's model.
{ "mode": "clock", "duration": 10, "dt": 0.01, "speed": 1 }   // mode: clock | once; speed: times real time, 0 as fast as it can
{ "solver": "rk45", "solvers": ["rk4", "rk45", "rk2", "euler", "discrete"] }
// solver: hello.run's default and graph.run.settings' override; solvers: what this engine has,
// the default first (hello.run only), so the UI offers no solver it can't run

// Graph: sent by the UI with graph.run, and by the station with graph.load
{
  "nodes": [{ "id": "sine-1", "type": "sine", "params": { "amplitude": 5, "frequency": 0.3 }, "pos": [0, 0] }],
  "edges": [{ "from": ["sine-1", "y"], "to": ["F1-1", "force"] }]
}
```

`pos` is the node's place on the flow canvas; it is optional and stations ignore it.
An optional `"flow": "step"` is the sheet's flow type (#9): each block must work in it (a
story's blocks in a Signal flow), or the run fails naming the block. Absent: not chosen, and
nothing is checked (graphs from before sheets had a type).
Missing `params` take their defaults. A param's value is a number, or for a `key` param a
`KeyboardEvent.code` string (`"ArrowDown"`), which the UI sets by the user pressing it.
A param (or a station object's prop) may instead **refer to a variable**:
`{ "var": "pole_length" }`, or for a number or boolean param hold a formula over
variables: `{ "expr": "2 * sqrt(kp_theta * pole_length)" }`. The station resolves
references before it makes blocks and objects (a block only ever sees numbers and text)
and fails the run on the block at fault: an unknown variable (with the nearest name), a
type that doesn't fit, an enum value not among the param's options, a bad formula. Port `type` is `signal` (a value), `step` (control,
in a Step flow), a value shape (`image`, `points`, `vector`, …) or `any` (any value but a
step). `vector` carries an ordered JSON array of numbers on one wire; legacy `numbers` ports
remain compatible (a `broadcast` signal port, on an elementwise block, also joins one). A vector port may declare a fixed `dimension` and ordered `components`
(`{id, unit?}`); without them its length is dynamic and component labels/units are unknown.
A port, and a number param, may have a `unit` (`"N"`, `"m"`, `"rad"`). On a vector, `unit`
applies to every component unless that component has its own unit. A wire joins
ports of one type (`any` joins anything but a step), in one unit per component when both
ends declare one, and with matching dimensions when both are fixed: the UI enforces it while
dragging, and a station fails a run whose wires break it. A signal
input takes one wire; a step output leads to one block. A run may step a clock (simulation: `scene.patch` per frame) or evaluate
once (parametric: one `scene` at the end); the UI handles both.

## Custom block look: `view.icon` and `connectors`

A block can draw itself instead of a glyph, and put its ports where its picture has them
(Modelica icons, circuit symbols). Both are additive: a UI or a block without them draws the
plain plate. The shapes are `IconDef`, `Prim`, `IconPort` and `ConnectorDef` in the schema.

```jsonc
"view": { "icon": {
  "w": 2, "h": 1,                       // plate cells: 1x1 (64x56), 2x1 (128x56) or 1x2 (64x112); 2x2 is invalid
  "g": [                                // primitives in a 0..100 box, coordinates multiples of 5
    { "t": "line", "p": [[0, 50], [20, 50]], "stroke": "ink", "weight": "normal" },
    { "t": "poly", "p": [[20, 30], [80, 30], [50, 70]], "fill": "raised" },
    { "t": "rect", "x": 20, "y": 30, "w": 60, "h": 40, "corner": "md", "fill": "none" },
    { "t": "ellipse", "x": 25, "y": 25, "w": 50, "h": 50, "stroke": "muted" },
    { "t": "arc", "x": 10, "y": 10, "w": 80, "h": 80, "a0": 0, "a1": 180 },
    { "t": "text", "x": 50, "y": 85, "s": "{R}", "font": "mono", "size": 12 }   // {param} is filled like a caption
  ],
  "ports": [                            // handles on the plate's edge
    { "id": "p", "class": "PositivePin", "side": "left", "at": 50, "variant": "filled" },
    { "id": "n", "class": "NegativePin", "side": "right", "at": 50 }
  ]
} }
```

### Primitives (`Prim`)

Each primitive in `g` is positioned on a 0..100 grid (coordinates in multiples of 5, inset 8px on the plate)
and accepts optional styling attributes:

- `line`: `{ "t": "line", "p": [[0, 50], [20, 50]] }` — a multi-segment line along point list `p`.
- `poly`: `{ "t": "poly", "p": [[20, 20], [80, 20], [50, 80]] }` — a closed polygon along point list `p`.
- `rect`: `{ "t": "rect", "x": 20, "y": 20, "w": 60, "h": 60, "corner": "md" }` — a rectangle with optional corner radius.
- `ellipse`: `{ "t": "ellipse", "x": 10, "y": 20, "w": 80, "h": 60 }` — an ellipse bounding box.
- `arc`: `{ "t": "arc", "x": 10, "y": 10, "w": 80, "h": 80, "a0": 0, "a1": 180 }` — an elliptical arc from angle `a0` to `a1` (degrees).
- `text`: `{ "t": "text", "x": 50, "y": 50, "s": "M", "font": "sans", "size": 12 }` — text label; `s` may interpolate block params via `{param}`.

### Token Table

All primitive visual styles must be token names; raw colors, hex codes, or arbitrary SVG path strings are strictly rejected:

| Property | Values | Description |
| --- | --- | --- |
| `stroke` | `"ink"` (default), `"muted"`, `"signal"` | `--text`, `--line-strong`, `--signal` (live state only, never decoration) |
| `weight` | `"thin"`, `"normal"` (default), `"wire"` | 1px, 1.5px, 2px |
| `dash` | `"solid"` (default), `"axis"`, `"dash"`, `"dot"`, `"dashdot"` | Solid, `2 2` axis, or one of the three shared line styles (never red; dashed red is reserved for missing) |
| `fill` | `"none"` (default), `"ink"`, `"raised"`, `"sunken"`, `"signal"`, `"screen"` | `--text`, `--surface-raised`, `--surface-sunken`, `--signal` (live state only), `--surface-screen` (a display's black, the same in light and dark) |
| `when` | `"on"`, `"off"` (absent: always) | Draw the primitive only while the block's latest value is on (above 0.5, or true), or only while it is not (also before a run): a Lamp's disc fills while lit |
| `corner` | `"0"` (default), `"sm"`, `"md"` | 0px, 3px, 5px radius |
| `font` | `"sans"` (default), `"mono"` | `--font-sans`, `--font-mono` |
| `size` | `12` (default), `12.5`, `13`, `15`, `30` | Text font size in pixels |

Defaults: stroke `ink`, weight `normal`, dash `solid`, fill `none`, corner `0`, font `sans`, size `12`. Stroke caps and joins are always round. Stroke and fill also take a domain token (`electrical`, `translational`, `thermal`, `fluid`, `magnetic`, `rotational`), which maps to that domain's colour token (#22).

**Fallback rule:** An unknown primitive kind, unrecognized token or size, a 2x2 plate (valid sizes are 1x1, 2x1, 1x2), or an off-grid coordinate causes the UI to drop the entire icon, fall back to drawing the plain plate with a glyph, and log a `console.warn` once per block type. Live execution state (selected, running, failed) is displayed exclusively by the plate container, never by the icon graphic.

### Ports (`IconPort`)

Handles are placed on the plate boundary:
- `id`: unique port identifier.
- `class`: key matching an entry in `catalog.connectors`.
- `side`: `"left"` | `"right"` | `"top"` | `"bottom"`.
- `at`: 0..100 along the designated edge, in multiples of 5.
- `variant`: `"hollow"` | `"filled"` (identifies a/b or positive/negative side, never live state).
- `array`: parameter ID holding count `n` (#164 vector port; draws a single port handle with a count badge and fan-out behavior).
- `if`: parameter ID controlling presence; when falsy, the port is hidden, remaining ports on that side re-spread evenly, and any connected wires render as dashed red (`missing`).

### Connectors (`ConnectorDef`)

Top-level `connectors` in `catalog` defines the physical/causal domain connector classes:
- `kind`: `"acausal"` | `"input"` | `"output"` | `"expandable"` (reserved).
- `handle`: `"square"` | `"diamond"` | `"ring2"` | `"triangle"` | `"circle"`.
- `alt`: optional swap look for `"filled"` / `"hollow"` variants.
- `size`: handle dimension (8, 10, or 12 px; hit area is always 40px `wireSnap` radius).
- `weight`: wire line thickness (1.2, 1.8, or 2.0 px).
- `dash`: optional wire dash (`"solid"` | `"dashed"` for thermal grey wires).
- `color`: optional fill for the connector's ports, from a user-defined class (#43).
- `potential`, `flow`, `stream`: optional quantities list (`[{ id, unit }]`).

Built-in class table:

| Class | Kind | Handle | Size | Wire | Variant |
| --- | --- | --- | --- | --- | --- |
| `Pin`, `PositivePin`, `NegativePin` | acausal | square | 8 | 1.2 | p filled, n hollow |
| `Flange_a`, `Flange_b` | acausal | square | 10 | 1.8 | a filled, b hollow |
| `HeatPort_a`, `HeatPort_b` | acausal | diamond | 8 | 1.2 dashed | |
| `FluidPort_a`, `FluidPort_b` | acausal | ring2 | 12 | 2.0 | |
| `RealInput`, `IntegerInput`, `BooleanInput` | input | triangle | 8 | 1.2 + arrow | |
| `RealOutput`, `IntegerOutput`, `BooleanOutput` | output | circle (filled) | 8 | 1.2 | |

**Wire rules:**
- Acausal ports connect only to acausal ports of the same connector class family (`Pin` family counts as one; `Flange_a`/`Flange_b` count as one). Acausal connections are bidirectional.
- Causal ports connect output → input only; input → input and output → output are rejected with clear word messages (e.g. `an output joins only an input`). Inside connectors of a composite model connect through.
- Multiple wires may meet at one port; 3 or more wires render a 4px filled junction dot.

## Articula's protocol

Articula, the OpenModelica editor, talks to its own server over `articula/0`, a separate WebSocket protocol that isn't part of `paperboat/0`. Its operations are in Articula's [ARCHITECTURE.md](https://github.com/paperboatlab/articula/blob/main/ARCHITECTURE.md) and its `server/src/server.cpp`.

## Boards

A flow can run on a board instead of on this computer: a station writes it as a program, builds it and sends it. A
package declares each board it knows in `targets/<name>.toml`, with the commands of the package's own tools that build
and send a program; `catalog.targets` lists those this computer has. A file's `[optimize]` table may name what
`{optimize}` stands for in its compile and link commands, `small` and `fast`: a station builds small. Its `notice` is
one line that a written program says in its head. Its `[picture]` draws the board for the page: shapes in the page's
own colours and where each pin is (`TargetDef.picture`), which the Board picture block puts on the Board with the
flow's blocks at their pins. A flow says where it runs in its run settings: `on` (a target's id;
absent: this computer), `port` (absent: the board that is found by itself), `late` (`count` or `stop`) and `keep`.
A target whose file names an emulator of its chip says `emulator`. With `emulated` in the run settings, a run builds the
program as for the board and starts that emulator in the board's place. Nothing is sent and nothing stays on it, so
`target.upload` and `behind: "real"` are refused, and the `target.state` of its job says `plugged` and names no `port`.
A port that counts only in a simulation says `"stand_in": true`, and a block with one is a block for hardware. Such an
input takes what stands in for the pin on this computer: on a board it takes nothing, and blocks that only feed it are
not in the program. Such an output gives a model what goes to the pin. A text setting that names a pin of the board says
which of the target's lists holds the ones to offer (`"pins": "pwm"`); the target's `pins.taken` says which pins can't
be had, why, and whether only while the flow has a block of some type.

A station's port that is a pin of its board says what the pin does in `"pin"`, and its id is the pin (`D9`, `A0`): an
input the board drives is `pwm_out` or `digital_out`, an output the board reads is `analog_in`, `digital_in` or
`pullup_in`. Where the station's block is on the sheet, the flow is wired straight to those pins, each does what a pin
block of its kind does, and an input that nothing drives is low. Where the station says pins and the flow has a pin
block or the station's block, `behind` says what is behind the pins: absent, the station, a model of what they are wired
to, and a board's program runs with it behind its pins, which stay off; `real`, a board's own pins, and the station is
no part of the program. This computer has no real pins: `real` is refused there, in the run's log. An upload is for the
real pins whatever `behind` says. Results keep `behind` beside `on`. A pin block on a port that is called like its pin,
of a station whose ports say no pin, is refused: the station was exported before it could say so.

The page says which board it shows with `target.watch` and hears how it stands in `target.state`, again at every
change. `target.run` and `target.upload` go through `writing`, `building` and `sending`; `run.cancel` stops them. While
sending, `sent` goes from 0 to 1, where the target's file says how to read the sender's progress (`[send_progress]`). A
run that the station follows is `running`, with `run.started`, `signal` and `run.finished` as any run; an upload ends
in `ready` with `uploaded`. While a board runs a program, `target.set` changes the numbers `live` lists, and `input`
works the flow's Switch, Choice, Slider, Knob and keys there as in a run here; any other change takes another
`target.run`. In a program that is uploaded those controls are constants: what they were when it was sent. What can't be done is `refused`: one sentence, the reason as `why`, and the block
it is about, when it is one's. A board that starts again in the middle of a run ends the run; it isn't told to go on.
Where the computer stands in the way, `text` says it and `command` is what clears it where one is needed: `unplugged`
and `rights` stay in `target.state` while they hold, and go by themselves; `busy` is what the last `target.run` or
`target.upload` met, and the next one takes it away.

## Station objects

A catalog may list station object types next to its blocks. A station object lives on the
Station page; its properties (initial conditions included) are edited there only. One
that spawns a **linked block** gets a block on the Flow page with the same id: the flow
pushes on the object through the block's inputs and reads it through its outputs.

```jsonc
// catalog
{
  "type": "catalog",
  "blocks": [{ "type": "cart-pole", "label": "Cart-pole", "kind": "source",
               "inputs": [{ "id": "force", "type": "signal" }],
               "outputs": [{ "id": "theta", "type": "signal" }], "params": [],
               "group": "control", "linked": true }],          // not in the palette
  "objects": [{ "type": "cart-pole", "label": "Cart-pole", "role": "body", "group": "cart-pole",
                "props": [{ "id": "theta0", "type": "number", "default": 0.15 }],
                "links": [], "block": "cart-pole" }]          // links: slots naming other objects
}

// The catalog may also carry the Board's default layout (see below)

// Station: station.load, station.set, graph.run
{ "objects": [{ "id": "cart-pole-1", "type": "cart-pole", "props": { "theta0": 0.15 } }] }
// links: slot → the id of the object filling it; pos: its place in the Station's graph view
{ "objects": [{ "id": "mass-1", "type": "mass", "props": { "x0": 1 } },
              { "id": "spring-1", "type": "spring", "links": { "a": "wall", "b": "mass-1" }, "pos": [220, 0] }] }
```

**Variables** (#36). Named, typed values defined once and used by reference (above):

```jsonc
[{ "name": "pole_length", "type": "number", "value": 1, "unit": "m", "min": 0.2, "max": 3, "group": "Cart-pole" },
 { "name": "kp_theta", "type": "number", "value": 40, "unit": "N/rad" },
 { "name": "kd_theta", "type": "number", "expr": "2 * sqrt(kp_theta * pole_length)" },  // a formula
 { "name": "controller", "type": "enum", "value": "pid", "options": ["pid", "lqr"] },
 { "name": "trail", "type": "boolean", "value": false, "tunable": true }]                        // may change during a run
```

`type` is `number`, `boolean`, `enum`, `text`, `file` or `matrix` (as params). Each has a `value`
of its type or, for a number or boolean, an `expr` over other variables (evaluated in
dependency order; a loop is an error). `min`, `max` and `whole` constrain a number;
`note`, `group`, `step` and `tunable` (meant to change during a run) are for the UI. A name is letters, digits and `_`,
not `t`, `pi`, `e` or a function's name. A station's defaults come from its descriptor's
`[[variables]]`; the user's own live with the project (#34). Headless, `--var name=value`
sets one for a `--run`.

A run keeps the variables it started with, except a `tunable` number or boolean variable
(not a formula; #75): when the UI sends `variables.set` during a run, the station keeps the list for
the next run, answers with `variables.values` (no `scene`: the run owns it), and the run
gives each tunable variable its new value between two steps. It reaches the `variable` block
(`name` param, a variable's value on a wire) and every number param bound to it, directly or
through a formula, on blocks that take a change live: those with no state (`Block::stateless`,
made again with the new param) and those that implement `Block::set_param` (PID's gains). Any other
block, and a station object's property, takes the new value with the next run; the Console says so
once. A value its `min`/`max` refuses is ignored, with a warning.

A block may set a tunable variable too (#166; an autotuner or a calibration): `Context::set_variable`
(C++) and `ctx.set_variable` (Python) check it as the UI's change is checked (a `tunable`, non-formula
variable, of the value's type, within its range; a refusal warns once in the Console and returns false)
and apply it at the end of the pass, so every block in a pass sees the same variables. Formulas and
bound params follow as above, and the station sends `variables.patch` so the UI keeps the values in the
project. A `variable` param (a block setting that names a project variable, a picker in the UI) is how a
block is told which one to set.

**Project file** (#82). Everything a user made, as one JSON file (`name.psf`), written
and read by the UI; it is not a message, and a station needs no code for it. It reuses the shapes
above: `flow` (a `Graph`, every node with its `pos`), `station`, `variables`, `board` and
`run` (only what differs from the station's defaults), plus `paperboat` (the format version, `0`;
a newer file is refused) and `station` (the `engine` it was made on; opening it elsewhere warns,
and blocks the other station lacks stay as lost blocks). The shape is `Project` in the schema.
See [Flow files](../docs/reference/formats.md#flow-files).

**Board layout.** The Board is a grid of equal cells with one instrument per monitor
block on the Flow canvas (the canvas decides which exist). A catalog may carry a default
layout, `board`, which the UI uses until the user arranges their own (kept in the
browser per station, and in the project file). All fields are optional:

```jsonc
"board": {
  "columns": 6,                                       // 1 to 12; the UI fits fewer on a narrow screen
  "instruments": [
    { "block": "graph-theta", "size": "large", "at": [0, 0] },   // at: top-left cell [column, row]
    { "block": "speed", "size": "compact" }           // no place: falls in by the automatic order
  ]
}
```

`size` is `compact` (1×1 cells, a readout), `normal` (2×1, a plot) or `large` (2×2); absent,
the kind's default (display compact, graph normal, image large). An instrument that is not
listed, or has no `at`, takes the first free cell in the automatic order (readouts, then
pictures, then plots, each in Flow-canvas order); a block that is not a monitor is ignored;
a place that is taken makes the instrument move down to the first free cell.

**Decorations and tabs (#65, #76).** The layout may also carry things that are not
instruments, and pages. They belong to the layout, not the flow: the Flow canvas still
decides which instruments exist.

```jsonc
"board": {
  "columns": 6,
  "tabs": ["Run", "Tuning"],                          // two or more show a tab strip; instruments name theirs with "tab"
  "decorations": [
    { "kind": "label", "text": "Speed {speed:.1f} m/s", "at": [0, 0], "span": [4, 1], "style": "heading" },
    { "kind": "section", "text": "Stores", "at": [0, 1], "span": [4, 2] },   // a titled frame, takes no cells
    { "kind": "hline", "at": [0, 3], "span": 6 },     // a separator in the gap: span columns (vline: rows)
    { "kind": "console", "at": [0, 4], "span": [6, 3] }                       // the Console's lines, in a frame
  ]
}
```

`label` takes cells like an instrument (default span 2×1), as does `console` (4×3); `section`,
`hline` and `vline` are drawn in the gaps and take none (they are hidden on a screen
narrower than the layout). Text is a formatted string: `{block}` shows that monitor's latest
value ("–" before a run), `{block:.2f}` with that many decimals, `{{` and `}}` are braces.

- The UI keeps one linked block per object that spawns one, adds it when the object is
  added and removes it (and its wires) when the object goes.
- Linked blocks have no params. Their outputs come from the object's state, and their inputs
  push the object after the flow's pass. A linked block has no feedthrough unless its object is
  a Model whose `feedthrough()` says its outputs read its inputs (`outputs(t, x, in)`, #256):
  then the block waits for the blocks that feed it, and a loop through it is an algebraic loop.
  The object decides that when a run starts; a linked block's catalog entry doesn't.
- A run fails if a linked block's object isn't in the station.
- **Links** join station objects (a spring's `a` and `b`): each slot the object's type
  declares holds one other object's id. The station checks them (the slot exists, the
  target is on the station) and hands each object what it links to before a run. When
  `hello.station.view` is `"graph"`, the Station page draws objects as nodes and links as
  wires; removing an object removes the links to it.

## Step flow

A graph whose blocks have `step` ports is a Step flow (see `paperboat-examples/animation-python`):

- **Hats** are blocks with step outputs and no step input. They start **paths**: Start
  once at the beginning, When each time its signal `cond` rises (a key press). Several
  paths can run at once; a When doesn't restart its own path while it still runs.
- A path is at one block at a time. Each clock step the station first runs the signal
  blocks (probes, math, monitors) in dependency order, then ticks the hats, then lets
  each path's block decide: leave by one of its step outputs now (instant: If, Repeat)
  or stay and work (Wait, Move). A path may pass several instant blocks in one clock
  step; a loop with none that takes time fails the run. A path reaching a block another
  path is in waits before it.
- Leaving by an unwired step output ends that path; reaching a Stop block ends the run. The run ends (`done`) when no path
  runs and no hat may start one; with a When it runs until `run.cancel` or a time limit.
- `run.progress` can't know the length in advance; it may only send `1` at the end.

## Caching

A station that evaluates once (`hello.run.mode == "once"`) may keep each block's outputs
between the runs of one connection and reuse them: a block is called again only when
something it depends on changed since the run that computed it: its type, params and text
(variables included, once resolved), the values on its wires (so a station object changed
reaches only the blocks it feeds, and a change upstream that gives the same values stops
there), the variables it read, its `file` params' files. A reused block is reported
`node.state: "cached"` with no `running` before it; its signals, scene entities, the logs it
wrote and the `metric` and `monitor.state` messages it sent are sent as when it ran,
and the run's last log says how many blocks it reused. Only blocks that declare themselves pure (pure functions of
those inputs: no clock, keys, domain state, randomness or side effects) are reused; a run on
a clock, a Step flow or a block that reads keys or draws at random always computes. A run
cancelled while a block computes doesn't keep that block's result. The C++ engine does all
this (`engine/core/include/paperboat/core/cache.hpp`).

## Groups

A graph may carry `groups`: `{ id, kind: "visual" | "subsystem" | "story", label?, nodes: [ids],
collapsed?, pos?, params?: { seconds, reset }, release?: [[node, port], ...],
expose?: [{ side: "in" | "out", to: [node, port] }, ...] }`. A block is in at most one group.
Groups nest (`parent`). `expose` lists ports a subsystem or story shows as a block even where no wire
crosses its edge yet (an input or output of a block inside it); the UI sets it, stations ignore it.
A subsystem's or story's ports are mostly its `inport` and `outport` blocks (In and Out, the
toolkit's `group` package, in every catalog): ordinary blocks that pass their value through, so
stations run them like any other. The UI draws each as a port of the group's block, named by its
`name` param.

- **visual** tidies the canvas: the station runs its blocks as if ungrouped. Collapsed,
  the UI draws it as one block whose ports are the wires crossing its edge; the wires
  themselves still join the blocks inside.
- **story** is one step of a Step flow. Its id is a node with step ports `in` and `next`
  (wire Start → a story → the next story). When a path arrives, the story's blocks (signal
  blocks only) run once per clock step for `params.seconds` (0: once), then the path
  leaves by `next`. Its blocks don't run at any other time; what they computed stays on
  their outputs, so later stories read the results. `release` lists outputs to drop when
  the story leaves (useful for a controller's force, while retaining an estimate). With
  `params.reset` its blocks start afresh each time a path arrives (a story in a loop starts
  over). `node.state` reports the story like any step block.

## Conformance

`protocol/smoke_test.py --port <port>` checks any station against this spec without
knowing its domain, every message against the schema included; a mesh's file is asked for and read
(`protocol/mesh_check.py`), and one the page couldn't show fails the test. `protocol/golden.py`
runs each example's starter headless (`--run`) and compares the results with its
`expected.json`. Every station in `paperboat-examples/simplicial/` passes both.

## Why JSON, and what comes next

- **Wire format: JSON text.** Every language has it, it is readable in the browser
  devtools, and it maps directly to TypeScript types and `nlohmann::json` in C++.
- **Bulk data: binary WebSocket frames** with a small JSON header. A mesh's file comes so ([Files](#files)); CFD fields
  and live meshes still go as JSON numbers.
- **Source of truth for types: JSON Schema** (`schema/`). The TypeScript types are
  generated from it (`gen_ts.py`); C++ structs could be next.
- **Authoring block definitions:** in code, next to what the block does (C++
  `define_block`, Python class attributes); the descriptor picks and customises them and
  holds the starters. The engine emits them as this JSON.
- **Scripting (later):** embed Lua (via sol2) in the engine for user expression nodes
  and parametric scenes. Lua is small, sandboxable and fast to embed from C++.
