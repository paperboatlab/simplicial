# Station files

A station is a folder with `station.toml`, `descriptor.toml` and code. Packed, it is one `.pst` file.

## station.toml

| Key in `[station]` | Values | Default | Meaning |
| --- | --- | --- | --- |
| `format` | `0` | required | the version of this file's format |
| `name` | text | required | the station's name |
| `version` | text | `0.1.0` | the station's version |
| `engine` | version range | `>=0.1` | the engine it needs |
| `language` | `cpp`, `python`, `julia` | required | the domain code's language |
| `run` | path | required | the program (C++) or the domain file |
| `port` | number | `51301` | the port the station serves |
| `descriptor` | path | `descriptor.toml` | the descriptor |
| `toolkits` or `toolkit` | name or list | none | optional toolkits it needs |
| `solver` | solver name | | the station's solver |

| Table | Keys | Meaning |
| --- | --- | --- |
| `[run]` | `duration`, `dt`, `emit_every`, `speed`, `mode` (`clock` or `once`), `solver`, `solver_options` | run defaults of a Python or Julia station. A C++ station sets them in code |
| `[view]` | `mode = "2d"` with `center` and `height`, or `mode = "3d"` with `camera` | the scene's camera |
| `[test]` | `golden` | the file `paperboat check` compares a run with |

```toml
[station]
format = 0
name = "demo"
language = "python"
run = "station.py"

[run]
duration = 5.0
```

## descriptor.toml

| Key | Meaning |
| --- | --- |
| `domain` | the package the station's own types join |
| `import` | packages the palette has, for example `["base", "signal", "board"]` |
| `[[blocks]]` | blocks configured from templates: `use`, `type`, `label`, `description`, `params`, `config`, `view`, `flows` |
| `[station]` `view` | `scene` (default), `graph` or `web` |
| `[station]` `page`, `visible`, `orientation` | the web page, whether the Station shows (default true), `cube` or `axes` |
| `[graph]` `nodes`, `edges` | the starting flow |
| `[board]` | the default Board layout |
| `[connectors]` | connector definitions |
| `[[variables]]` | the station's variables |

```toml
domain = "demo"
import = ["base", "signal", "board"]

[graph]
nodes = [
  { id = "wave", type = "sine", pos = [0, 0] },
  { id = "plot", type = "graph", pos = [300, 0] },
]
edges = [{ from = ["wave", "y"], to = ["plot", "in"] }]
```

## How a C++ station is built and started

A C++ station runs in Paperboat's station host, `paperboat-station`, from its WebAssembly module, so every machine computes the same numbers. The host is `$PAPERBOAT_STATION`, else the one on `PATH`, else the one beside `paperboat`.

The module is built again, with `paperboat module build` in Paperboat's build image (Podman or Docker), when it is missing or stale: built from other sources than `main.cpp` and `domain/` now, changed since its build, without its `station.wasm.json`, or for an older station ABI. `run`, `open`, `check` and `pack` all do this. A current module, and a `.pst`, start as they are.

Name the toolkits a station needs with `toolkits` in `station.toml`, in `toolkit_requirements.toml`, or by the descriptor's imports. `paperboat module toolkits <station> --json` says which the build image carries. While it lacks one, the station is built with CMake and a C++ compiler and runs natively, with that toolkit installed; its `.pst` then holds no module, and says why.

## The .pst package

A `.pst` is a zip file. `PACKAGE.json` lists its format, name, version, language, engine, dependencies, its manifest and every file with its size and sha256. A C++ station also holds its WebAssembly module, `station.wasm`, with its sha256, ABI and build image; one that runs natively says why instead. Packing is reproducible. `.git`, build folders, virtual environments, compiled objects and other `.pst` files are left out, and so is what `.paperboatignore` lists. An unpacked package may hold at most 8 GiB.

## See also

- [[reference/formats]]
- [[guides/share/pack-a-station]]
- [Packages (Paperboat)](pb:paperboat/technical/packages)
