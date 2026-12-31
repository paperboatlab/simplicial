# File formats

These are the files that Simplicial reads and writes. A flow and a subsystem are plain text, written as JSON. So you can read them, compare two versions with Git, and change them in a text editor.

| File | What it is |
| --- | --- |
| `.psf` | A [flow](#flow-files) |
| `.pss` | A [subsystem or story](#subsystem-files) that any flow can use |
| `.pbr` | The [results](#results-files) of a run |
| `.pst` | A [[reference/station-files#a-packed-station\|station]] in one file |
| `.stl`, `.obj`, `.ply`, `.glb`, `.gltf` | [[guides/stations/draw-a-cad-part\|Parts that a station draws]], from a CAD program. Simplicial only reads them |

A station that isn't packed is a folder with `station.toml` and `descriptor.toml` in it: [[reference/station-files|Station files]] lists their entries.

## Flow files

This is the flow of [[getting-started|Getting started]], as it lies on the disk:

```json
{
  "paperboat": 1,
  "station": { "name": "scratchpad" },
  "flow": {
    "nodes": [
      { "id": "target", "type": "step", "pos": [0, -70], "params": { "value": 100, "at": 1 } },
      { "id": "error", "type": "sum", "pos": [220, 40], "params": { "signs": "+-" } },
      { "id": "controller", "type": "pid", "pos": [420, 40], "params": { "kp": 0.1, "ki": 0.2 } },
      { "id": "motor", "type": "transfer_fn", "pos": [640, 40],
        "params": { "num": "400", "den": "1 12 20" } },
      { "id": "speed", "type": "scope", "pos": [900, -62] }
    ],
    "edges": [
      { "from": ["target", "y"], "to": ["error", "a"] },
      { "from": ["error", "y"], "to": ["controller", "e"] },
      { "from": ["controller", "u"], "to": ["motor", "u"] },
      { "from": ["motor", "y"], "to": ["error", "b"] },
      { "from": ["target", "y"], "to": ["speed", "a"] },
      { "from": ["motor", "y"], "to": ["speed", "b"] }
    ]
  },
  "run": { "duration": 10 }
}
```

`nodes` are the blocks and `edges` the wires. A flow file has these parts:

| Part | What it holds |
| --- | --- |
| `paperboat` | The format, which is 1. Simplicial also opens a flow in the format 0 and saves it as 1. It refuses a higher number |
| `station` | The [station](#the-station) that the flow was made on |
| `overrides` | What the flow changed on the station's objects and variables |
| `variables` | The [variables](#variables) of the flow |
| `flow` | The [blocks](#blocks), [wires](#wires) and [groups](#groups) |
| `board` | The [Board](#the-board), once somebody has arranged it |
| `run` | The [[reference/run-settings#in-a-flow-file\|run settings]] that differ from the station's |

`paperboat`, `station` and `flow` have to be there. A part that isn't there is as the station has it, so a flow stays small.

### Change a flow in a text editor

Close the flow in the window first, and open it again when you are done. A window that still has the old version can't save over what your editor wrote: it says *This flow changed on disk. Save a copy or reopen it.*

Renaming a block is the most common reason, because the window can't do it. A name stands in several places. To call the Scope of the example `speeds`, change `speed` in its line under `nodes` and in the two wires that end there. The name of a block can also stand in the `nodes` of a group and in the `board`.

When the window says *it isn't a flow file (not JSON)*, a comma or a quotation mark is missing, or there is one too many. Run the flow in a terminal with `paperboat run motor-speed.psf`, and the message names the line and the column.

### Blocks

Each entry of `nodes` is a block:

| Entry | What it says |
| --- | --- |
| `id` | Its name. No other block, and no group, has the same one |
| `type` | What kind of block it is. The [[reference/blocks/index\|page of each block]] names its type |
| `params` | Its params. One that isn't there has its default |
| `pos` | Its place, `[x, y]`. x counts to the right and y down |
| `ports` | Ports on another side than usual: `{ "bottom": ["b"] }`. The sides are `left`, `right`, `top` and `bottom` |
| `rotation`, `mirror` | 90, 180 or 270 degrees; `true` for a block that is flipped |
| `commented`, `comment_mode` | `true` for a block that is commented out. With the mode `"through"` it passes its input on |
| `comment` | Its note |
| `unfolded` | `true` for a block that is shown as a card |

A param is a number, `true` or `false`, or text. One that the block doesn't have as a setting, such as `solver` on an Integrator, is left out when the flow is saved: [[guides/run/change-run-settings#flows-and-stations-that-choose-a-solver|Flows and stations that choose a solver]]. In place of a value a param can have one of these:

| Form | What the param takes |
| --- | --- |
| `{ "var": "kp" }` | The value of the variable `kp` |
| `{ "expr": "kp / 0.5" }` | A formula with variables in it |

### Wires

Each entry of `edges` is a wire. `from` is an output and `to` an input, each written as the name of the block and the name of the port. `points` lists the bends of a wire that you moved by hand, `[x, y]` for each.

### Variables

```json
"variables": [
  { "name": "kp", "type": "number", "value": 0.1, "tunable": true },
  { "name": "ki", "type": "number", "expr": "kp / 0.5" }
]
```

A variable has the same entries as [[reference/station-files#variables-variables|one of a station]]. Here its `type` has to be there. A `text` variable that holds a matrix, such as `"[1, 0; 0, 1]"`, and that only matrix settings read, opens as a `matrix` variable, and the next save writes it as one.

### Groups

`groups` stands beside `nodes` and `edges`. It has the subsystems, stories and frames. This is the subsystem of [[guides/write/group-blocks|Group blocks]]:

```json
"groups": [
  { "id": "speed-controller", "kind": "subsystem", "label": "Speed controller",
    "nodes": ["wanted", "measured", "error", "controller", "voltage"], "pos": [200, 10] }
]
```

| Entry | What it says |
| --- | --- |
| `id`, `label` | Its name, and the words that stand on it |
| `kind` | `"subsystem"`, `"story"`, or `"visual"` for a frame |
| `nodes` | The blocks in it. Those of a group inside it aren't listed |
| `parent` | The group that it lies in |
| `pos`, `collapsed`, `ports` | Its place, whether it is folded, and the sides of its ports |
| `params` | For a story: `seconds`, how long it runs when its turn comes, and `reset`, whether its blocks start afresh each time |
| `release` | For a story: outputs that count as not wired once it has ended |
| `mask`, `values` | The parameters of a subsystem, written like variables, and the values that they have here |
| `source` | The `.pss` file that it is linked to: its `path`, `name`, `version` and `sha256` |
| `expose` | Ports that it shows although no wire goes through them |

The blocks of a group stand in the same list as all others, and a wire goes from block to block. The ports of a subsystem are its [[reference/blocks/group/inport|In]] and [[reference/blocks/group/outport|Out]] blocks. A wire from outside ends at the port `outer` of an In, and one that leaves starts at the port `outer` of an Out:

```json
{ "from": ["target", "y"], "to": ["wanted", "outer"] },
{ "from": ["voltage", "outer"], "to": ["motor", "u"] }
```

The turn in a step flow goes to a story itself: into its port `in`, and on from its port `next`.

The blocks of a linked subsystem are in its own file and not in the flow. A wire names them after the group, with a slash between: `["left/wanted", "outer"]`.

### The station

A flow on the scratchpad has only its name. On another station it looks like this:

```json
"station": {
  "name": "cart-pole",
  "version": "0.2.0",
  "path": "../stations/cart-pole.pst"
},
"overrides": {
  "objects": { "cart-pole-1": { "props": { "theta0": 0.3 } } },
  "variables": { "kp_theta": 60 }
}
```

`path` counts from the flow file. It has `/` on every computer, and it never leaves the hub or folder. A station that is installed has no `path`. Beside these there can be `sha256`, a fingerprint that tells whether the `.pst` file is still the same. [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]] says where Simplicial looks for a station.

| In `overrides` | What it holds |
| --- | --- |
| `objects` | The objects of the station that the flow changed. Each has the `props`, `links` and `pos` that differ. A link that was taken away is `null` |
| `variables` | The variables of the station that the flow changed. A new value stands alone. If more than the value changed, the entries that differ stand here, with `null` for one that is gone |
| `added` | The objects that the flow added, written [[reference/station-files#the-scene-station\|as in a station]] |
| `removed` | The names of the objects that it removed |

When a flow opens, these changes are put on the station as it is now. One that has no place there does nothing and stays in the file.

### The Board

`board` has the same entries as [[reference/station-files#the-board-to-start-with-board|the Board of a station]], written as JSON:

```json
"board": {
  "columns": 6,
  "instruments": [
    { "block": "speed", "at": [0, 0], "span": [4, 3], "settings": { "draw": "points" } }
  ]
}
```

A Scope keeps in `settings` what was chosen in its menu:

| Entry | Values | What it says |
| --- | --- | --- |
| `mode` | `"time"`, `"xy"`, `"fft"` | Whether it draws signals over time, one signal over another, or their frequencies |
| `timeSpanMode` | `"squishing"`, `"tracking"` | Whether it shows the whole run or its last seconds |
| `window` | Seconds | How many seconds `"tracking"` shows |
| `draw` | `"line"`, `"line+points"`, `"points"`, `"smooth"` | How it draws a curve |
| `grid`, `ylog` | `true`, `false` | The grid behind the curves, and a logarithmic scale for the values |
| `hidden` | A list | The curves that are hidden. A curve has the name of its input, `"a"`, and one from a vector also that of its element, `"a.left"` |
| `trigger` | A table | `source`, the curve; `level`; `edge`, `"rising"` or `"falling"`; `position`, the place of that moment from the left, in percent; `single`, `true` to stop after the first |

## Subsystem files

A `.pss` file has one subsystem or story, with its parameters. This is `speed-controller.pss` of [[guides/write/save-a-subsystem|Reuse a subsystem]], without the last wires:

```json
{
  "paperboat": 1,
  "kind": "subsystem",
  "name": "speed-controller.pss",
  "label": "Speed controller",
  "note": "A PID that compares the wanted with the measured speed",
  "params": [
    { "name": "kp", "type": "number", "value": 0.1, "label": "Proportional gain", "min": 0 },
    { "name": "ki", "type": "number", "value": 0.2, "label": "Integral gain", "min": 0 },
    { "name": "u_max", "type": "number", "value": 24, "label": "Largest voltage", "unit": "V" }
  ],
  "flow": {
    "nodes": [
      { "id": "wanted", "type": "inport", "pos": [0, 0], "params": { "name": "Wanted" } },
      { "id": "measured", "type": "inport", "pos": [0, 100], "params": { "name": "Measured" } },
      { "id": "error", "type": "sum", "pos": [180, 30], "params": { "signs": "+-" } },
      { "id": "controller", "type": "pid", "pos": [360, 30],
        "params": { "kp": { "var": "kp" }, "ki": { "var": "ki" }, "u_max": { "var": "u_max" } } },
      { "id": "voltage", "type": "outport", "pos": [560, 46], "params": { "name": "Voltage" } }
    ],
    "edges": [
      { "from": ["wanted", "y"], "to": ["error", "a"] }
    ]
  }
}
```

| Part | What it holds |
| --- | --- |
| `paperboat` | The format, which is 1 |
| `kind` | `"subsystem"` or `"story"` |
| `name`, `version` | Its name and version |
| `label`, `note` | What stands on the block, and one line that says what it does |
| `params` | Its parameters. Each is a variable whose `value` is the default, and `label` is what the block shows |
| `toolkits` | The toolkits that its blocks need, apart from the built-in ones |
| `flow` | Its blocks, wires and groups, as in a flow file |
| `ports`, `expose`, `release` | As in a [group](#groups) |
| `seconds`, `reset` | For a story: how long it runs, and whether it starts afresh |

A param inside takes a value or a name from `params`, never a variable of a flow or a station. So the file works in any flow.

A linked subsystem names its file by its path from the flow. If the file isn't there any more, Simplicial looks for one with the same content in the folder or hub, and the flow follows it.

### Versions of a toolkit

An entry of `toolkits` has the name of a toolkit and the versions that fit, for example `{ "name": "control", "version": "^0.3.1" }`:

| Range | What fits |
| --- | --- |
| `"^0.3.1"` | 0.3.1 and newer, below 1.0.0 |
| `">=1.0.0 <2.0.0"` | What meets both parts. `<=` goes too |
| `"1.2.3"` or `"=1.2.3"` | This version only |
| `"*"`, or no `version` | Every version |

A version always has three numbers. `^0.1` and `1.x` aren't ranges, and with one of them in the file none of its toolkits is checked.

## Results files

A `.pbr` file is a zip archive of plain text:

| In it | What it holds |
| --- | --- |
| `tables/main.csv` | The signals. The first column is the time `t`, and each signal has a column of its own |
| `parameters.csv` | The variables, params, properties and run settings, with the values that they had |
| `events.csv` | What happened at one moment: the end of the run, a lamp that went on, a step that had its turn |
| `log.csv` | The messages of the Console |
| `sources/` | The flow file, and the text files of the station, up to 8 MiB. A file saved in the window doesn't have them |
| `extensions/simplicial/run.json` | The flow, the objects and the settings as they were, for a replay |
| `manifest.toml` | What made the run: Simplicial, the station and its toolkits with their versions, the computer, the solver, and the seeds of random blocks. It also lists all other parts |

What looks like a key, a token or a password is written as `[removed]` in all of these parts, and the last line of `log.csv` says how many there were. These are taken out:

- what has a known form: a private key, a token of a service such as GitHub, the password in a web address, and what stands after `password=`, `token=` and the like;
- a text whose name ends in `password`, `passwd`, `secret`, `token`, `api_key` or `apikey`, in capitals too: a variable, a param or a property, every text of a block or an object with such an `id`, and every param that takes its value from such a variable;
- the same text wherever else it stands, also in a signal, in a message or in the middle of a longer text, if it has at least 8 characters with a letter and a digit among them.

Anything else stays, also a password with no such form or name. Numbers, names, paths, units and times are never changed.

A flow file or a file of the station with a secret in it isn't copied to `sources/`. The manifest names it with its SHA-256, and `log.csv` says that it was left out.

The table of the motor begins to move after the first second:

```text
t,speed.a,speed.b
1,100,0
1.01,100,0.19343333333333335
1.02,100,0.7482465621500002
```

In a Scope, a signal has the name of the block and of the input: `speed.b`. In a Graph or a Display it has the name of the block alone. The elements of a vector are counted from 1: `swing.a[1]`, `swing.a[2]`.

[[guides/see-results/save-results|Save results to a file]] says how to use such a file in Julia, Python, MATLAB or a spreadsheet, and [Work with results files](pb:paperboat/guides/terminal/check-results) how to look into one.

## See also

- **Topics:** [[guides/organise/open-and-save|Open and save flows]], [[guides/write/save-a-subsystem|Reuse a subsystem]], [[guides/see-results/save-results|Save results to a file]]
- **Reference:** [[reference/station-files|Station files]], [[reference/run-settings|Run settings]]
- **Paperboat:** [File formats](pb:paperboat/reference/formats)
