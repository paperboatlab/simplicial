# Commands

This page lists every command of Simplicial: first the ones in the window, menu by menu, and then the ones for a terminal. {kbd}`Ctrl K` finds the commands of the window by their names, and by other words too: type *tidy*, and it offers **Arrange blocks**. A command that can't run now is grey and says why, for example *A run is in progress*.

```reference commands
```

## What they do

Most names say it. These need a few words more:

| Command | What it does |
| --- | --- |
| **Place a subsystem file…** | Puts a [[guides/write/save-a-subsystem\|subsystem]] from a `.pss` file on the canvas |
| **Undo**, **Redo** | Take back a change on the Flow, and make it again. They are grey while the Flow isn't in view |
| **Comment out** | Leaves the selected blocks out of the run. The same command brings them back |
| **Bypass** | Leaves them out as well, and lets the signal pass as if they were not there |
| **Subsystem**, **Frame** | Puts the selected blocks into one block, or draws a frame with a title round them: [[guides/write/group-blocks\|Group blocks]] |
| **Navigator**, **Commander**, **Lookout** | Changes the [[reference/interface#views\|view]] |
| **Focus mode** | Hides the panels at the sides, and brings them back |
| **Arrange blocks** | Lines the blocks up along their wires |
| **Sample times** | Colours the blocks by how often they run: [[concepts/sample-times-and-solvers\|Sample times and solvers]] |
| **Arrange the Board** | Lets you move and size its instruments, as **Arrange** on the Board does |
| **Run controls** | Opens the controls at the foot of the window and puts the keyboard there |
| **Toolkits…** | Installs and removes [[guides/run/install-toolkits\|toolkits]] |
| **Restart station** | Starts the station again. It loads the toolkits as they are now, and the changed code of a Python or Julia station. When the code of a C++ station has changed since it was compiled, it says so, with the command that compiles it |
| **Manage runtimes…** | Opens the page of the Launcher with the Python and the Julia that run stations |

**Comment out**, **Bypass**, **Subsystem** and **Frame** have no menu. You find them in the search and on the plate above the selection.

## In every Paperboat app

These commands are in Simplicial's menus too, and they do the same in every app.

| Command | Keys | What it does |
| --- | --- | --- |
| **File › New flow** | {kbd}`Ctrl N` | Makes a flow from the starting flow of the station |
| **File › Open file…** | {kbd}`Ctrl O` | Opens a flow or a station, with the folder around it |
| **File › Open folder…** | {kbd}`Ctrl Shift O` | Opens a folder to work in |
| **File › Open recent** | | Opens what you had open before |
| **File › Connect to a hub…** | | Opens one of your hubs. The entry isn't there in a browser |
| **File › Save** | {kbd}`Ctrl S` | Writes the flow to its file |
| **File › Save as…** | {kbd}`Ctrl Shift S` | Saves a copy, and goes on in it |
| **File › Close file** | {kbd}`Ctrl W` | Closes the flow and shows the station's page |
| **File › Close folder**, **Close hub** | | Leaves the folder or the hub. Its files stay |
| **File › Settings…** | {kbd}`Ctrl ,` | Opens the [[reference/settings\|settings]] |
| **View › Show files** | {kbd}`Ctrl Shift E` | Shows the files of the folder or hub, where you also [[guides/organise/manage-files\|delete them and get them back]] |
| **View › Switch app…** | {kbd}`Alt A` | Goes to another app on the same folder |
| **View › Screenshot and annotate…** | | Takes a picture of the window to draw on |
| **View › Screenshot the window to the clipboard** | | Copies a picture of the window |
| **View › Retake the last screenshot** | | Takes it again, with your marks |
| **Help › Search…** | {kbd}`Ctrl K` | Opens the search |
| **Help › Docs** | {kbd}`F1` | Opens this guide in a window over your work. The key goes to the page for the place you are in: [[reference/interface#help-f1\|Help]] |

## Only in the search

| You type | What {kbd}`Enter` does |
| --- | --- |
| The name of a block | Adds the block to the flow |
| The name of a variable | Opens the **Variables** card. The row in the list shows the value already |
| The name of a station | Goes to that station |
| `example` | Opens one of the [[guides/write/open-an-example\|examples]] |
| The name of a block, a package or an app you don't have | Offers to install it. Such rows stand under *Not installed* |
| The name of another app | Opens it on the same folder |
| A setting | Opens the settings on its page |
| A word from this guide | Opens the page |

## In a terminal

The command `paperboat` runs flows and stations without a window. A *station* is the folder of its code, its `.pst` file, or the name of an installed one. A name means the newest version that is installed, and the command says which it took: *tank 0.2.0; 0.1.0 is here too*.

### Run and open

| Command | What it does |
| --- | --- |
| `paperboat run <flow.psf>` | Runs the flow once and ends: [[guides/run/run-from-the-command-line\|Run a flow from the terminal]] |
| `paperboat run <station>` | Builds the station if it has to, and starts it, in place of a station that runs on the same port. It runs until {kbd}`Ctrl C` |
| `paperboat run <station> --run` | Runs the starting flow of the station once and ends |
| `paperboat open <flow.psf>` | Opens the flow in a window, on its station |
| `paperboat open <file.pst or folder>` | Serves the window for a station or a folder, and prints its address |

These options go with `run`:

| Option | Goes with | What it does |
| --- | --- | --- |
| `--results <file.pbr>` | A flow, or `--run` | Saves the signals of the run |
| `--verbose` | A flow, or `--run` | Prints every message of the run |
| `--var <name>=<value>` | A flow, or `--run` | Gives a variable of the flow or of the station another value. Write it once for each variable. A station that you start to stay refuses it: change the value under **Variables** in its window |
| `--port <number>` | All | Listens on this port |
| `--no-build` | A C++ station | Takes the program as it was built last |
| `--clean` | A C++ station | Builds everything anew |
| `--time` | A station | Prints how long the build and the start took |

`paperboat run` ends with 0 when the run went to its end, with 1 when it failed or when the flow or its station can't be found, and with 2 when an option, a variable or a parameter doesn't exist. A flow whose length is **∞** runs until you press {kbd}`Ctrl C`.

An option that a command doesn't have is refused, and the message names the one that comes closest: *run has no option --prot (--port?)*.

### Make and share stations

| Command | What it does |
| --- | --- |
| `paperboat new <name> --python` | [[guides/stations/create-a-station\|Makes a station]] in a new folder. `--julia` and `--cpp` for the other languages, `--dir <folder>` for another place |
| `paperboat check <station>` | [[guides/stations/check-a-station\|Checks a station]]. `--fast` only reads its files |
| `paperboat pack <station>` | [[guides/share/pack-a-station\|Packs a station]] into one file. `--out <file>` for another name |
| `paperboat build <station>` | Compiles a C++ station with the CMake of this computer. `run` doesn't need it |
| `paperboat deps install <station>` | Says how to add the packages that the code of a Python or Julia station needs |
| `paperboat station list` | Lists the stations that you can run by name from every folder: the scratchpad, the [[guides/share/pack-a-station\|packages]] that you have opened, and what toolkits brought. `--json` for a script |

### Toolkits and subsystems

| Command | What it does |
| --- | --- |
| `paperboat toolkit list` | Lists the toolkits, with the ones you don't have |
| `paperboat toolkit info <toolkit>` | Shows its version, its licence and its blocks |
| `paperboat toolkit blocks <toolkit>` | Lists the blocks of a toolkit that is installed |
| `paperboat toolkit install <toolkit>` | Installs one. `control@0.1.0` for one version |
| `paperboat toolkit install <folder or address>` | Installs a toolkit from its folder, or from the address of its Git repository: [[guides/run/install-toolkits#install-one-from-a-folder-or-a-repository\|Install a toolkit]] |
| `paperboat toolkit update <toolkit>` | Installs its newest version. `--all` for every toolkit. One that you installed from a folder is installed from there again, with `paperboat toolkit install <folder>` |
| `paperboat toolkit uninstall <toolkit>` | Removes it |
| `paperboat library list` | Lists the subsystems that packages brought |
| `paperboat library install <name> --path <folder>` | Puts the `.pss` files of a folder into the Block library |
| `paperboat library uninstall <name>` | Takes them out again |

The Paperboat guide has [every other command](pb:paperboat/reference/commands).

## Ports

Simplicial answers on this computer only. The window is served on port 30471, or the next free one up to 30499. A station takes the port of `--port`, or the one in its `station.toml`, or else 51301. A station that runs on that port already is stopped first. The scratchpad of a window takes any free port. When the window starts another station, it looks for a free port from 51301 to 51399 by itself, and stops nothing there. If another program takes that port before the station is on it, the window starts it again on another.

## See also

- **Topics:** [[guides/run/run-from-the-command-line|Run a flow from the terminal]], [[guides/stations/index|Write stations]]
- **Reference:** [[reference/shortcuts|Keyboard shortcuts]], [[reference/station-files|Station files]], [[reference/messages|Messages]]
- **Paperboat:** [Commands of `paperboat`](pb:paperboat/reference/commands)
