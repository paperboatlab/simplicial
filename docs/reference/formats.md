# File formats

Three files matter: a flow (`.psf`), a subsystem (`.pss`) and a run's results (`.pbr`). A station package (`.pst`) is in [[reference/station-files]].

## Flow files (.psf)

A flow file (`name.psf`) is JSON, small enough to read and to diff: a child of one station (`.pst`), holding only what differs from it. Simplicial writes format 1; it still opens format 0 (full copies of the station's objects and variables) and writes it as format 1 on the next Save.

```json
{
  "paperboat": 1,
  "station": { "name": "cart-pole", "version": "0.2.0", "sha256": "…", "path": "../cart-pole.pst" },
  "overrides": {
    "variables": { "pole_length": 1.2, "cylinders": 6, "kd": { "expr": "kp / 3" } },
    "objects": { "cart-1": { "props": { "mass": 2.5 }, "links": { "b": null }, "pos": [40, 0] } },
    "added": [{ "id": "probe-1", "type": "probe", "props": { "at": "cyl-6" } }],
    "removed": ["cart-2"]
  },
  "variables": [{ "name": "gain", "type": "number", "value": 40 }],
  "flow": { "nodes": [], "edges": [] },
  "board": { "instruments": [] },
  "run": { "duration": 5 }
}
```

- **`paperboat`**: The format: `1`. A newer one is refused, and says so.
- **`station`**: The station it is a child of: its `station.toml` `name` and `version`, the `.pst`'s `sha256` (a station folder, a station under development, has none), and `path`, relative to the flow file with `/`, inside the same hub or folder (absent for an installed station, or one in another hub).
- **`overrides`**: What the flow changed of the station's starter (what it sends first: its variables, its objects), keyed by name and id. A value equal to the station's is left out, and so is an empty part.

  - `variables`: a station variable's new value, or, when more than the value changed, the fields that did (`null`: removed, as a formula's `expr` when it became a value). This is also how a flow picks the make-up a station offers: `cylinders = 6` builds six, as variables are resolved before the station's objects are made.
  - `objects`: the station's objects the flow changed, by id: `props`, `links` (`null`: emptied) and `pos` (its place on the Station's Graph view).
  - `added`: whole objects the user added; `removed`: the ids of the station's objects the user deleted.
- **`variables`**: The flow's own variables (the station's are in `overrides`).
- **`flow`, `board`, `run`**: The Flow canvas (groups included), the user's Board layout, and the run settings changed from the station's defaults.

## How a flow opens

The station is found at `path` first (when its `station.toml` says `name`), then by `name` in the hub, among the installed stations, and the running ones, the exact `version` first, then the newest. The overrides are applied to the station's starter: the variables, then the objects, removed, changed and added, sent to the station as one `variables.set` and one `station.set`. One that no longer fits (a variable or object the station hasn't, a property its type hasn't, an added object of a type it hasn't) is left out and kept in the file, until it is removed in the warning's **Review** or a version has it again.

A station started on a flow file (`paperboat open name.psf`, which gives it `--psf`) sends its own starter and then the whole file (`psf.load`), and the page opens it on the starter the same way, once: the station sends it again after every reconnect or restart, and the page doesn't put it back over what was done since (a reload of the page neither). When the same station comes back (a restart), the page keeps its flow, as it is, and its own Station and variables, the file's overrides and any edit, and sends them back to it, saying so in the Console; another station on the same address takes its own starter. Another file asks first when there are changes, as **Open** does. The page doesn't know where the file is, so Save asks where to write it.

## Running a flow headless

`<station> --run --psf name.psf` (and `paperboat open name.psf --run`) runs a flow file without the page, reading it as the page does: its `flow` and `run`, and, in format 1, the station's starter with the `overrides` applied (the variables, then the objects removed, changed and added) and the flow's own `variables` after the station's. A format 0 file's `station_objects` are taken whole, and its `variables` replace the station's of the same name (the others are kept); in a file that says format 1 they are not read, and a `warn` line says so. An override that no longer fits is left out of the run, said as a `warn` log line and listed in the record's `left_out`; the file is not changed. `--var name=value` is set over the flow's variables. A file whose parts don't have their shape (`overrides` not an object, an added object without an `id`, a node whose `id` isn't text…) or of a newer format is refused: the station says why on stderr and exits with 2. A run's record (`--record`) keeps the objects and variables the run had, overrides applied, and the Station's motion on the run clock (even with no Scope), within the replay's memory budget.

## Subsystem files (.pss)

A subsystem file (`name.pss`) is one subsystem or story on its own, JSON as a flow file is: its inside, the parameters it shows (its mask) and the optional toolkits its blocks come from. It is not a child of a station.

```json
{
  "paperboat": 1,
  "kind": "subsystem",
  "name": "level-controller",
  "version": "0.1.0",
  "toolkits": [{ "name": "control", "version": "^0.3.1" }],
  "params": [{ "name": "kp", "label": "Proportional gain", "type": "number", "value": 2.4, "min": 0, "max": 50, "group": "Controller" }],
  "flow": { "nodes": [{ "id": "pid", "type": "pid", "params": { "kp": { "var": "kp" }, "ki": 0.8 } }], "edges": [] }
}
```

- **`kind`**: `subsystem`, or `story`: one step of a Step flow, with `seconds` and `reset`.
- **`params`**: Variables (`value` is the default) with an optional `label`; `unit`, `min`, `max`, `options` and `group` shape the field in an instance's inspector.
- **`toolkits`**: The optional toolkits its blocks come from, each a `name` and a `version` range, which Save writes as `^x.y.z`. A range is Paperboat's (`paperboat package check` reads it): `^1.2.3` (that version or newer with the same major; a 0.x is not locked to its minor), `>=`, `<=` or `<` a version, `1.2.3` or `=1.2.3` exactly, `*` or none for any; parts separated by spaces or commas must all fit (`>=1.0.0 <2.0.0`). Every version has its three numbers (a `v` before them and a `-` or `+` suffix after are read): `^0.1`, `0.1`, `>=0.1`, `~0.1.0`, `>1.0.0` and `1.x` aren't ranges, and one of them makes the check refuse the file's whole list.
- **`flow`**: The inside, with its In and Out blocks as its ports, and `ports`, `expose` and `release` as a group has them.

It is self-contained: a param inside is a value or refers to the file's own `params`; so does a parameter's formula default (`expr`) and a nested `.pss`'s `values`, and a default is never a reference (`{"var"}`: opening refuses it). Save refuses one that uses a flow's, a station's or Julix's variable, or a block linked to a station object, and lists them: each can be exposed as a parameter or take its value.

Placing one ({menu}`Edit > Place a subsystem file…`) links a group to it: the `.psf` keeps the group with its `source` (the `.pss`'s path relative to the flow file, with `/`, inside the same hub or folder; its `name`, `version` and `sha256`), its `values` and the wires that reach it, whose block ids are under the group's (`ctl/in1`). Its inside is read from the file when the flow opens, read-only (**unlink** keeps it as a copy). Saving a group as `.pss` links it the same way. A `.pss` holds others by link too, their paths relative to it.

On opening, a file found at its path whose `sha256` differs has changed: its instances take the new inside, and a value for a parameter it no longer has is kept and said. One not at its path is looked for by its `sha256` among the hub's or folder's `.pss` files (never by its name alone: another file may have it); found once, the reference follows it (written on the next Save). Otherwise the group keeps its ports and wires, Run says why, and its card offers **locate**. A path never leaves the hub or folder: one that does goes missing, and a `.pss` from elsewhere is placed as a copy. Its `toolkits` are asked of `paperboat package check` , which holds the one version rule every app uses, and what isn't met shows in a line at the top of the bay, one row per toolkit: what it is and the file's blocks it brings that this station hasn't, its state in words, and the one install known to fit (**Install control 0.3.1**, **Update control to 0.4.0**; with several, **Install all (2)**). A toolkit no index has offers **Find in Packages…** (the Launcher's Packages page); a newer major version than the file was made with is said and nothing is offered. Installing runs `paperboat package install` in the background (a build can take minutes), the row showing its latest line meanwhile (*installing control 0.3.1: building control 0.3.1*), and restarts the station to load the blocks; a refusal says the resolver's words, with **Details** in the Console. Its blocks stay lost blocks until then. The line stays until every need is met or you hide it (×), which lasts until the file opens again. When the check itself is refused (a range it can't read refuses the whole list), the line still shows, each row saying it couldn't be checked in the CLI's words, with nothing offered and **Details** in the Console.

## Results files (.pbr)

A `.pbr` file is Paperboat's results format. While a run goes it is a folder of plain-text files; saved, it is a zip of them. It holds:

- one table per time base: `t`, then a column per signal, a vector a column per element (`pos[1]`, `pos[2]`);
- `parameters.csv`: the variables, block settings, station properties and run settings, with the values the run had;
- `events.csv`: the stop, a Lamp's changes, a step flow's steps;
- `log.csv`: what the run said in the Console;
- the seed of each Random Number and Random Boolean block;
- the toolkits, the station's module, Simplicial's version, the OS and the CPU;
- copies of the flow file and of the station's text files, 8 MiB at most.

## See also

- [[guides/see-results/save-results]]
- [[guides/organise/open-and-save]]
- [[technical/page-server]]
