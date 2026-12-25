# Architecture

How Simplicial is built, and what happens inside it when you open a flow and run it. What each folder and file of the code is for is in [ARCHITECTURE.md](https://github.com/paperboatlab/simplicial/blob/main/ARCHITECTURE.md) in the repository.

## The parts

Simplicial is a web page with two kinds of programs behind it. One *page server* gives the window its files. Each station in use is a program of its own, and it computes the runs:

![[diagrams/architecture-1.diagram.svg]]

*The window talks to the page server and to the station itself. The code of a Python or Julia station runs in a container beside it.*

| Part | What it does | Where |
| --- | --- | --- |
| Window | Draws the Station, the Flow and the Board, and holds the open file | `web/`, in TypeScript with React |
| Page server | Reads and writes files, lists hubs, examples and packages, and starts stations | `engine/core/src/web/`, in C++ |
| Station | Says which blocks and objects there are, and computes every run | `engine/core/` and `engine/toolkit/`, in C++ |
| `paperboat` | Knows the hubs, the packages and the other apps. The page server runs it as a command | [Paperboat](https://github.com/paperboatlab/paperboat) |

The window and the station send each other JSON messages over a WebSocket. Only the files of [[guides/stations/draw-a-cad-part|CAD parts]] come as binary messages, in pieces of 1 MB at most. This protocol is called `paperboat/0`. One schema defines every message, and [its README](https://github.com/paperboatlab/simplicial/blob/main/protocol/README.md) explains them.

The window knows nothing about motors or tanks. The blocks, their settings, the scene and the first flow all come from the station when the window connects.

### Which program is the station

| Station | Program | Your code |
| --- | --- | --- |
| None: the scratchpad | `paperboat-scratchpad` | There is none. Toolkits that you installed are loaded as [[technical/toolkit-plugins\|plugins]] |
| C++ | `paperboat-station`, which comes with Paperboat | Compiled into the file `station.wasm`, together with the engine: [[technical/station-modules\|Station modules]] |
| C++ with a toolkit that Paperboat's build image doesn't have | The station's own program | Compiled by the CMake of this computer |
| Python or Julia | `simplicial-engine host` | Runs in a container of Paperboat. The engine calls it over the protocol `paperboat-runtime/0` |

All of them speak `paperboat/0`, so the window treats them alike.

## What happens when you open a flow

1. The window gets the file from the page server and asks for the station that the file names. The page server looks at the file's `path`, then in the hub, among the installed stations and among the running ones. It takes the same version if there is one, else the newest.
2. If the station doesn't run yet, the page server starts it on a free port from 51301. Code that has never run on this computer waits until you allow it: [[concepts/trust-and-starting-stations|Trust and starting stations]].
3. The window connects. The station sends its blocks and objects, its variables, its scene and the flow it starts with. For the parts in the scene that come from a file, the window asks the station for the file.
4. The window puts the file's changes on top of that: first the variables, then the objects that were removed, changed and added. A change that no longer fits, because the station has lost that object for example, is left out. It stays in the file until you remove it under **Review**.
5. The window sends the result to the station, as `variables.set` and `station.set`. The station checks both and answers with the new scene.

When a station restarts, the window keeps the open flow as it is and sends these two messages again.

## What happens when you run a flow

1. The window sends `graph.run` with the flow, the objects, the variables and the run settings. The station computes the run in a thread of its own.
2. The variables are worked out, and every binding is replaced by its value. A block never sees a variable.
3. The objects are made, then the blocks. The graph is sorted, so that a block comes after those that feed it. Blocks in a loop that nothing breaks become a group, which is [[concepts/sample-times-and-solvers#jumps-and-loops|solved together]].
4. `Run::plan` finds the place of every input's value. From here on, no step looks anything up by its name.
5. Each step has two parts. In the *pass*, every block gives its outputs once, in order. Then the run *advances*: the objects that compute their own steps take one, and the solver brings all continuous states to the next time. The step ends early when a discrete block is due or an event happens.
6. Samples go into the results file and to the window. A frame of the scene has only the entities that changed.
7. The results file is closed, and `run.finished` says how the run ended.

Keys and changed variables reach the run between two steps. So all blocks of a pass see the same values.

A Step flow and a run that computes once are driven by other loops over the same parts. All three are in `engine/core/src/executors.cpp`, and a station can bring a fourth, as `Station::executor`. A run without a window, with `paperboat run`, takes the same way. There `flow_file.cpp` puts the file's changes on the station, by the same rules as `project.ts` in the window.

## The run core and the host

The engine has two halves. The *run core* computes every number of a run, and it is compiled twice: for your computer, and to WebAssembly for the modules of C++ stations. The *host* does everything that touches the computer, such as files, processes and sockets.

| CMake target | What it holds | In a module |
| --- | --- | --- |
| `paperboat::toolkit` | The types of the C++ API, the descriptor, variables, expressions and the built-in blocks | Yes |
| `paperboat::solvers` | The explicit solvers, and CVODE and IDA from SUNDIALS | Yes |
| `paperboat::run` | The station, the sorted graph, the run and the analyses | Yes |
| `paperboat::toolkit_host` | Installing toolkits, loading plugins, processes and updates | No |
| `paperboat::core` | The servers, hubs, results of runs, and starting stations | No |
| `paperboat::pbr` | [[technical/results-and-servers#results-files\|Results files]] | No |

A station's `CMakeLists.txt` links `paperboat::core`, which brings the others. A file of the run core never includes a header of the host. The test `run_core_reaches_no_host` checks this.

## The same numbers on every computer

A C++ station gives the same results on every computer, bit for bit. WebAssembly defines the result of each operation, and a module brings its own C library, so that a sine is the same everywhere too. The modules are compiled without fused multiply-add, threads and relaxed SIMD, three things that change last digits. Before each release, the same modules run on Linux and on the Mac, on Intel and Arm processors, and one different bit stops the release.

One thing WebAssembly leaves open: the sign and the payload of a NaN, the value of 0/0. The run core never looks at them.

- It compares numbers with `toolkit::same_number`, for which all NaNs are the same number.
- It prints them with `toolkit::number_text`, which writes `nan` and never `-nan`.
- `scripts/nan_lint.py` finds code that does it another way. If that is fine in one place, a comment `// nan-ok:` there says why.

The scratchpad and the Python and Julia stations are native programs. The last digits of their results depend on the compiler and the C library of the computer.

## What keeps a step short

A run can take millions of steps. So a step allocates no memory where it can be avoided, and it handles no names and no text:

- **All outputs in one array.** The outputs of blocks that compute with single numbers stand side by side in one array of doubles, the *slots*. An input is a place in this array. Slot 0 is always 0, and inputs without a wire read it.
- **Numbers as arrays.** A `NumericBlock` and a `NumericModel` get inputs and states as arrays and write their results into arrays. Blocks that carry vectors, tables or text use `Values`, a map by name, which is slower.
- **JSON at the edge.** Inside the engine, a sample is a record with a series, a time and a value. It becomes a message where it leaves for the window. The progress of a run is sent when it has moved by a thousandth.
- **Events asked once.** The event functions at the end of a step are those of the next start, unless something changed between.

[[technical/development#measure-the-speed|A benchmark]] measures the steps, and a test makes sure that a faster engine still computes the same bits.

## Rules the code keeps

| Rule | What follows from it |
| --- | --- |
| The window knows nothing of your subject | A new toolkit or station needs no change to the window. |
| One engine | The descriptor, variables, expressions, sorting and pacing are written once, in C++. A Python or Julia station brings only its blocks, steps and objects. |
| A flow reaches an object only through its block | The Station shows every connection between equipment and procedure. |
| Loops are allowed | A loop that a block breaks runs as it is, and any other is solved. |
| Variables come first | Blocks and objects are made after all bindings are values. A live value from Julix is never written into a flow file. |
| Two readers of flow files, one meaning | `project.ts` and `flow_file.cpp` change together. |
| The schema decides | `web/src/protocol.ts` is made from `protocol/schema/`, and nobody edits it. |
| Examples are read-only | Nothing that Simplicial does writes into an example's folder. |

ARCHITECTURE.md has the complete list, and a table that says where to make the usual changes.

## See also

- **Concepts:** [[concepts/flows-and-stations|Flows and stations]], [[concepts/sample-times-and-solvers|Sample times and solvers]], [[concepts/runs-and-results|Runs and results]]
- **Reference:** [[reference/cpp-api|C++ API]], [[reference/formats|File formats]]
- **For developers:** [[technical/station-modules|Station modules]], [[technical/page-server|Page server]], [[technical/development|Work on the code]]
- **Paperboat:** [How Paperboat fits together](pb:paperboat/develop/architecture)
