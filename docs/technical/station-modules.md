# Station modules

A C++ station is compiled to one file of WebAssembly, its *module* `station.wasm`. This page is about the module itself: what is in it, when it is built again, and how a program of yours can run it. The commands around it, the build image and the program `paperboat-station` are in Paperboat's guide, under [Write a station](pb:paperboat/develop/stations).

![[diagrams/station-modules-1.diagram.svg]]

*One file for every computer. Simplicial runs it in `paperboat-station`, and Julix in JulixBase.jl.*

## What is in a module

| Part | Where it comes from |
| --- | --- |
| Your code | `main.cpp`, and every `.cpp` and `.c` file in `domain/`. The station's `CMakeLists.txt` is for a native program, and the module's build doesn't read it |
| The run core | The half of the engine that computes, with the built-in blocks and the solvers: [[technical/architecture#the-run-core-and-the-host\|The run core and the host]] |
| Toolkits | Those that the station names, and those that they need, as static libraries |
| The station ABI | The functions by which another program uses the module. `paperboat/system.h` declares them |

The module of the station `water` from the [[reference/cpp-api|C++ API]] has 5.7 MB. It contains no folder names of the computer that built it. So the same code and the same build image give the same file everywhere, byte for byte.

## When a module is built again

Simplicial puts the module into the folder `build-wasm/`. Beside it lies `station.wasm.json`, which says what it was built from:

```json
{
  "abi": 3,
  "build_digest": "sha256:d5e7406ad1833d47d12e8c3300ae48d1bf429c17437441b95eb6fbda6b145337",
  "build_image": "paperboat-runtime-wasm-build:0.13.0-dev-r1",
  "sha256": "f15488368e370a5983342cff91fdacdc6811cf5d06a33848c415af2e9f6be2d3",
  "sources": "8cd929cd3afe31992510caa4c3fd902ff2f937cc690e54e728e9c117067cd56c"
}
```

Before a station starts, is checked or is packed, Simplicial compares these entries with the station. In five cases it builds the module again:

| What happened | Entry that shows it |
| --- | --- |
| `main.cpp` or a file in `domain/` changed, came or went | `sources` |
| A toolkit in the module has another version now | `sources` |
| Somebody changed the module after its build | `sha256` |
| The module has ABI 1, which can't serve the window | `abi` |
| Paperboat was updated and has another build image | `build_digest` |

Only a build needs Podman or Docker. A station with a current module starts without them. If only the build image is another one and there is no Podman or Docker, the module that is there runs on.

{menu}`Run > Restart station` builds nothing. It starts the module that is there, and when the code is newer than the module, the Console says so and names the command that builds it.

`descriptor.toml` and `station.toml` aren't part of the module. You can change them without a new build.

An installed example can't be written to. Its module lies in Paperboat's folder instead, under `cache/simplicial/examples/`. In a `.pst` package the module stands at the top, and the entry `module` of `PACKAGE.json` repeats what `station.wasm.json` says. So whoever receives the package can run it without Podman or Docker: [[reference/station-files#a-packed-station|A packed station]].

### How the hash of the sources is made

If you write a tool that builds modules, it has to give the same `sources`. It is the SHA-256 of a text with one line for each file, its path and its own SHA-256, sorted by the path. A line for each toolkit follows. This is the text for the station `cart-pole`, with the hashes cut short:

```text
domain/cart_pole.cpp 625386af…
domain/cart_pole.hpp e6f2341c…
main.cpp 37f4c8ea…
toolkit/control 0.3.0 30185c86…
toolkit/optimization 0.1.1 e5d73e16…
```

Paths begin at the station's folder and have `/` between their parts. One space separates the words, and every line ends with a line feed. The last word of a toolkit's line is a hash of the same kind, over its `CMakeLists.txt`, its `toolkit.toml` and all files in `include/` and `src/`. `paperboat module toolkits <station> --json` prints the toolkits with their hashes.

## Run a module from your own program

A program that loads a module is its *host*. This one is in Python. It uses the station `water` from the [[reference/cpp-api|C++ API]], which has two tanks, one above the other, and it needs the package `wasmtime`, from `pip install wasmtime`.

First it loads the module. A module calls four functions of its host, so a host has to offer them, even if it has nothing to do in them:

```python
import struct
import wasmtime as wt

engine = wt.Engine()
store = wt.Store(engine)
store.set_wasi(wt.WasiConfig())
linker = wt.Linker(engine)
linker.define_wasi()

i32, f64 = wt.ValType.i32(), wt.ValType.f64()

def offer(name, takes, gives, answer=None):
    kind = wt.FuncType(takes, gives)
    linker.define_func("paperboat_host", name, kind, lambda *_: answer)

offer("input", [i32, i32, f64], [f64], 0.0)
offer("emit", [i32, i32, i32], [])
offer("records", [i32, i32], [])
offer("poll", [i32], [i32], 0)

module = wt.Module.from_file(engine, "water/build-wasm/station.wasm")
exports = linker.instantiate(store, module).exports(store)
memory = exports["memory"]
```

Text and numbers go through the memory of the module. Four small functions do that, and turn an error into an exception:

```python
def text(at):
    data = memory.read(store, at, memory.data_len(store))
    return data[:data.index(0)].decode()

def call(name, *args):
    answer = exports[name](store, *args)
    if answer is not None and answer < 0:
        raise RuntimeError(text(exports["pb_error"](store)))
    return answer

def put(data):
    at = call("pb_alloc", len(data))
    memory.write(store, data, at)
    return at

def doubles(at, count):
    return struct.unpack(f"<{count}d", memory.read(store, at, at + 8 * count))
```

Now the station can be opened. The module gets the text of `descriptor.toml` from the host. Then the program asks for the tanks and computes how fast the levels change, at 0.4 m and 0.2 m, with an inflow of 0.05 m³/s:

```python
call("_initialize")
descriptor = open("water/descriptor.toml", "rb").read()
call("pb_open", put(descriptor), len(descriptor))

tanks = call("pb_system_new", put(b"two_tanks"), 9, put(b"{}"), 2)

x = put(struct.pack("<2d", 0.4, 0.2))  # the levels, in m
u = put(struct.pack("<d", 0.05))       # the inflow, in m³/s
dx = put(bytes(16))
call("pb_system_f", tanks, 0.0, x, u, dx)
print(doubles(dx, 2))
```

```text
(0.043971435856341994, 0.01641038649753198)
```

The module can also run the tanks. Their inflow is a table with two rows, and `pb_run_step` takes one step after the other until it answers 1:

```python
settings = b'{"dt": 0.1, "duration": 60}'
run = call("pb_run_system", tanks, put(settings), len(settings))

times = put(struct.pack("<2d", 0, 60))
inflow = put(struct.pack("<2d", 0.05, 0.05))
call("pb_run_table", run, 0, times, inflow, 2, 1)

y, t = put(bytes(16)), put(bytes(8))
while call("pb_run_step", run, y, t) == 0:
    pass
print(doubles(t, 1), doubles(y, 2))
```

```text
(60.0,) (1.1835821138638647, 0.9916217547482327)
```

A flow in Simplicial that feeds the same inflow to the same tanks ends at 0.9916217547482327 m in the lower one as well. The same code computes both.

A complete host in C++, which checks every function, is `engine/tests/module-host/host.cpp` in the repository.

## The functions of a module

[paperboat/system.h](https://github.com/paperboatlab/simplicial/blob/main/engine/core/include/paperboat/system.h) describes each function with its arguments. In WebAssembly, an address and a `size_t` are an `i32`, and a `double` is an `f64`.

### The module

| Function | What it does |
| --- | --- |
| `pb_abi` | Gives the version of these functions, 3 |
| `pb_open` | Opens the station. It takes the text of `descriptor.toml` and runs the station's `main()`, once |
| `pb_alloc`, `pb_free` | Get memory in the module, and give it back |
| `pb_error` | Gives the words for the last error |

### A system

An object of the station that is a [[reference/cpp-api#numericmodel|model]] can be used by itself, without a flow. It is a *system* then:

| Function | What it does |
| --- | --- |
| `pb_system_new`, `pb_system_free` | Make a system from an object's type and its properties as JSON, and drop it |
| `pb_system_count`, `pb_system_name`, `pb_system_unit` | List its states, inputs, outputs, parameters and discrete states |
| `pb_system_start`, `pb_system_parameters` | Give the states at the start, and the values of the parameters |
| `pb_system_f`, `pb_system_g` | Compute the derivatives of the states, and the outputs |
| `pb_system_kind`, `pb_system_matrices` | Say whether it is linear, and give its matrices A, B, C and D |
| `pb_system_events`, `pb_system_event` | Compute the event functions, and do what an event does. An event is where one of the functions changes its sign |
| `pb_system_discrete`, `pb_system_set_discrete` | Read and set the numbers that change in events alone. Save them together with the states |

### A run in steps

A run can be of a system or of a flow. The host decides when the next step comes:

| Function | What it does |
| --- | --- |
| `pb_run_system`, `pb_run_flow` | Begin a run of a system, or of a flow with its objects and variables as JSON |
| `pb_run_table`, `pb_run_callback` | Give an input of a system as a table, or ask the host for it at each time |
| `pb_run_data` | Gives a [[guides/see-results/record-and-play-signals\|series block]] of a flow its data |
| `pb_run_step` | Takes one step. The answer is 1 for the last one |
| `pb_run_records` | Says how many samples there are since the last call. `pb_run_record_data`, `pb_run_values`, `pb_run_text` and `pb_run_name` read them |
| `pb_run_messages` | Gives the log and the other messages of the run |
| `pb_run_free` | Drops the run |

Runs on the clock can be taken in steps. A Step flow and a run that computes once need `pb_page_run`.

### The Station page

With these functions, `paperboat-station` answers the window:

| Function | What it does |
| --- | --- |
| `pb_page_new`, `pb_page_free` | Make a page over the station, and drop it |
| `pb_page_info`, `pb_page_hello` | Give what the window needs first: the blocks, the objects, the variables and the starting flow |
| `pb_page_show`, `pb_page_values` | Give the scene and the values of the variables, for objects and variables that the window sent |
| `pb_page_flow_start`, `pb_page_analyse` | Read a flow file, and answer an analysis of a toolkit |
| `pb_page_run` | Computes a whole run of any flow in one call |
| `pb_page_keys`, `pb_page_tune`, `pb_page_speed` | Hand keys, variables and the speed to the run, while it calls `poll` |
| `pb_page_data`, `pb_page_data_discard` | Put data for series blocks ready for the next run, and drop it |
| `pb_run_board` | Gives the values of a [[#A model behind a board's pins\|board's step]], while the module asks for one |

### What the module calls

The module imports four functions from `paperboat_host`:

| Function | When |
| --- | --- |
| `input(run, input, t)` | A run needs an input that `pb_run_callback` left to the host. The answer is its value at `t` |
| `emit(run, text, size)` | `pb_page_run` has a message, as JSON |
| `records(run, count)` | `pb_page_run` has samples |
| `poll(run)` | `pb_page_run` is between two steps. Any answer but 0 stops the run |

The module also uses WASI, the usual system functions of WebAssembly. It gets no arguments and no environment.

### A model behind a board's pins

A host that holds the line to a board can have the module compute the rest of the flow. In the flow of that `pb_page_run`, the blocks that the board runs are one block of the type `~board`. Its parameters `names` and `gives` list its inputs and outputs: what the board reads from its pins and what it writes on them.

For each step of that block, the module calls `input(run, -1, t)` and waits. The number -1 is not an input of a system. `pb_run_board(run)` now gives the step's values: one double for each input, which the module has filled, then one for each output, which the host fills. The answer 0 says that the step is done. Any other answer ends the run. If `poll` then says to stop, the run is cancelled, else it has failed. The run does not follow the computer's clock, because the board is its clock.

A host finds out whether a module can do this from the export `pb_run_board`. A module that was built before has none, and has to be built again.

### Rules for a host

- A function that makes something answers with a handle, a number above 0. The others answer 0, or 1 from the last step of a run. A number below 0 is an error.
- Text goes in as an address and a length, in UTF-8. It comes out with a zero at its end, and is valid until the next call.
- Numbers go in and out as arrays of doubles, in the order in which `pb_system_name` lists them.
- A module has one thread. Make one call after the other.
- Two NaNs are the same value, even if their bits differ.
- Read `abi` in `station.wasm.json` before you load a module. ABI 1 has no Station page, and ABI 2 has no functions for series data.

## Build a module without Paperboat

In a clone of Simplicial, a script builds a module with a compiler that it downloads itself:

```sh
scripts/build_station_module.sh ~/water
```

It writes `station.wasm` and `station.wasm.json` into `~/water/build-wasm/`. `scripts/test_station_module.sh` builds a small test station in this way, runs it in the C++ host and compares every number. Then it builds the station again in another folder and checks that the file is the same. [scripts/README.md](https://github.com/paperboatlab/simplicial/blob/main/scripts/README.md) has the scripts for the SDK and for the toolkits in the build image.

## See also

- **Topics:** [[guides/stations/write-a-cpp-station|Write a C++ station]], [[guides/share/pack-a-station|Pack a station]]
- **Reference:** [[reference/cpp-api|C++ API]], [[reference/station-files|Station files]]
- **For developers:** [[technical/architecture|Architecture]], [[technical/toolkit-plugins|Toolkit plugins]]
- **Paperboat:** [Write a station](pb:paperboat/develop/stations), [Build a station module](pb:paperboat/guides/terminal/build-module)
