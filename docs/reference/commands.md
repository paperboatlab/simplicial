# Commands

The commands of {kbd}`Ctrl K` and the menus, then the ones for a terminal.

## In the window

```reference commands
```

Some commands are greyed, with the reason as their hint, for example *A run is in progress* or *No station: open the flow on its station*.

## In a terminal

Run these as `paperboat <command>`; toolkit and library commands are also `simplicial <command>`.

| Command | What it does |
| --- | --- |
| `station list [--source all\|toolkit\|installed\|built-in]` | lists stations (also `stations`) |
| `run <station> [--port n] [--no-build] [--clean] [--time s] [--var k=v]` | runs a station |
| `run <flow.psf> [--results file.pbr] [--verbose]` | runs a saved flow headless |
| `open <file or folder> [--run [--results f] [--verbose]]` | opens in Simplicial |
| `new <name> --cpp\|--python\|--julia` | makes a station |
| `build <station> [--clean]` | builds a C++ station |
| `check <station> [--fast]` | tests a station |
| `deps install <station>` | says which packages to add |
| `pack <station>` | writes a `.pst`; `simplicial pack` also takes `--out <file>` and `--bundle-deps` |
| `simplicial unpack <file.pst> [--dir <dir>]` | unpacks and verifies a package |
| `station uninstall <station>` | removes an installed station |
| `toolkit install <toolkit>[@version]` or a git URL or folder | installs a toolkit |
| `toolkit update <toolkit>` or `--all` | updates toolkits |
| `toolkit uninstall <toolkit>` | removes a toolkit |
| `toolkit blocks <toolkit> [--kind flow\|station\|board\|analysis]` | lists its blocks |
| `library list [--json]` | lists subsystem libraries |
| `library install <package> --path <folder>` | installs one |
| `library uninstall <package>` | removes one |

## Ports

The window is served on `http://127.0.0.1:30471`. A station started from a terminal takes `--port`, else the `port` of its `station.toml`, else `51301`. A station already on that port is stopped first. A station started from the window takes a free port from `51301` to `51399`.

## A station's own program

`<program> --run` runs the starting flow once, as fast as it can, and prints each message as one JSON line. It exits 0 when the run is done and 1 when it failed. `--duration S`, `--psf file.psf` and `--var name=value` change what it runs. Only these messages go to standard output; what the station's code or a library prints goes to standard error.

## See also

- [[guides/run/run-from-the-command-line]]
- [Commands in every app](pb:paperboat/reference/commands)
