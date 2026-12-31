# Toolkit plugins

A [toolkit](pb:paperboat/develop/toolkits) is a set of blocks written in C++. Simplicial itself knows nothing of the toolkits that people install. A station loads their blocks when it starts, each toolkit from one file, its *plugin*. This page explains the kinds of plugin, makes one that runs on every system, and gives a block an instrument of its own on the Board.

The examples go on with the toolkit `labblocks` from [Write a toolkit](pb:paperboat/develop/toolkits). It has one block, Encoder, which turns the counts of an encoder into the angle of a shaft.

## Three ways into a station

![[diagrams/toolkit-plugins-1.diagram.svg]]

*A C++ station has its toolkits inside. The scratchpad and the stations in Python and Julia load them as plugins.*

| Form | File | Compiled |
| --- | --- | --- |
| Native plugin | `lib/libpaperboat_plugin_labblocks.so`, on a Mac with the ending `.dylib` | By CMake on each computer, when the toolkit is installed |
| WebAssembly plugin | `lib/labblocks.plugin.wasm` | Once, by whoever publishes the toolkit |
| Station module | `station.wasm` | In Paperboat's build image, together with [[technical/station-modules\|the station]] |

A native plugin fits only the version of Simplicial that it was compiled for. `paperboat app update simplicial` therefore compiles every installed toolkit again. A WebAssembly plugin goes on working after an update, and needs no compiler on the computers of those who install it.

The build image holds the toolkits `control`, `optimization` and `opencv`. A C++ station with any other toolkit is compiled on each computer and uses the native plugin there.

### Where a plugin is found

An installed toolkit is a folder in `toolkits/` of Paperboat's folder, and its plugin is in the folder `lib/` there. A station looks in these places, in this order, and the first plugin of a name counts:

1. The folders in the environment variable `PAPERBOAT_TOOLKIT_PATH`: whole paths with `:` between them. A folder inside the open hub is left out.
2. `toolkits/` in Paperboat's folder.
3. `toolkit/` in the build folder, for a Simplicial that you have compiled yourself.
4. `lib/paperboat/plugins/` in the folder of Simplicial.

When both kinds lie side by side, the station takes the WebAssembly plugin and falls back on the native one. A plugin that can't be loaded doesn't stop the station. `paperboat run` shows the reason in a line that begins with *toolkit labblocks not loaded*.

## Install a toolkit from its folder

You can install your toolkit straight from the folder that you work in. This needs CMake and a C++ compiler:

```text
$ paperboat addon add toolkit labblocks
[info] installing toolkit "labblocks" version local (local) from /home/mei/labblocks…
[info] building toolkit "labblocks" as a plugin…
[info] installed toolkit labblocks; restart station to load changes
added toolkit labblocks → Simplicial toolkits · Restart the station to load its blocks
```

After {menu}`Run > Restart station` the block is in the search. When you have changed the code, run the same command again. `paperboat addon remove toolkit labblocks` takes the toolkit out.

Simplicial finds `toolkit.toml` at the top of the folder or in `engine/toolkit/labblocks/`, and reads four entries of it:

| Entry | What it says |
| --- | --- |
| `name` | The name of the toolkit, as in the command. It has small letters, digits and `_`, and begins with a letter |
| `version` | A version such as `"0.1.0"`. It must be there, though the installed toolkit counts as version *local* |
| `needs` | The toolkits that this one builds on, such as `["optimization"]`. They are installed first |
| `engine` | The oldest Simplicial that the toolkit works with, such as `"0.17.0"`. It can be left out. An older Simplicial does not install the toolkit |

If the folder has another name than the toolkit, give the name with `--name labblocks`.

`paperboat toolkit install` does the same without a name, for the folder of a toolkit or for the address of its Git repository: [[guides/run/install-toolkits#install-one-from-a-folder-or-a-repository|Install one from a folder or a repository]].

## Make a WebAssembly plugin

The same C++ code makes the plugin for all systems. It is compiled in the image that also compiles stations, so you need Podman or Docker and no compiler of your own. Add a folder `wasm/` with two files beside `engine/`. The first names the function that registers the blocks:

```cpp
// wasm/plugin.cpp
#include <paperboat/toolkit/labblocks.hpp>
#include <paperboat/toolkit/plugin.hpp>

PAPERBOAT_TOOLKIT_PLUGIN(paperboat::toolkit::labblocks::register_labblocks)
```

The second lists the sources. `LIBRARIES` would name libraries that the toolkit needs, compiled for WebAssembly too:

```cmake
# wasm/CMakeLists.txt
cmake_minimum_required(VERSION 3.25)
project(labblocks_plugin LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)
find_package(Paperboat CONFIG REQUIRED PATHS "$ENV{PAPERBOAT_SDK}" NO_DEFAULT_PATH)

set(toolkit "${CMAKE_CURRENT_SOURCE_DIR}/../engine/toolkit/labblocks")
paperboat_add_toolkit_plugin(labblocks_plugin NAME labblocks
  SOURCES plugin.cpp "${toolkit}/src/labblocks/encoder/encoder.cpp"
  INCLUDE_DIRS "${toolkit}/include")
```

Compile it in the folder of the toolkit. This takes about 15 seconds and leaves `wasm/out/labblocks.plugin.wasm`:

```sh
image=ghcr.io/paperboatlab/paperboat-runtime-wasm-build@sha256:d5e7406a…
mkdir -p wasm/out
podman run --rm --network=none -v "$PWD:/src:ro,z" -v "$PWD/wasm/out:/out:z" "$image" sh -ec '
  cmake -S /src/wasm -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$WASI_SDK_PREFIX/share/cmake/wasi-sdk-p1.cmake"
  cmake --build /build
  cp /build/labblocks.plugin.wasm /out/'
```

The digest names one exact image. That of the image which your Paperboat uses stands as `build_digest` in the [[technical/station-modules#what-is-in-a-module|station.wasm.json]] of any station that it has compiled. On Intel and ARM computers the image gives the same file, byte for byte.

Try the file before you publish it. A flow with a **Constant** of 1024, the Encoder and a **Display** gives a quarter turn, 1.5708 rad:

```sh
PAPERBOAT_TOOLKIT_PATH="$PWD/wasm/out" paperboat run quarter.psf --results quarter.pbr
```

To publish it, attach the file to a release and name it in the [package index](pb:paperboat/develop/toolkits#without-a-compiler), with its address and its SHA-256. `paperboat package install` then fetches it, checks it and compiles nothing. Simplicial loads the file once before it writes anything, and refuses one that can't be loaded or whose blocks belong to another toolkit. [simplicial-toolkit-optimization](https://github.com/paperboatlab/simplicial-toolkit-optimization/tree/main/wasm) is a complete example with two solver libraries.

> [!note]
> **Add toolkits** in the Toolkits window always compiles a toolkit, also when its release has a WebAssembly plugin.

## Write a file from a block

A block that writes a file asks the station where it may, right before it writes and with the final name: `paperboat::toolkit::output_file(file)` in `paperboat/toolkit/output.hpp` gives the name back, or throws what to do. A station that isn't shared may write anywhere. The station of a shared hub may write only where the people of the hub may save, and elsewhere the run fails at that block.

## What a WebAssembly plugin can hold

A WebAssembly plugin runs apart from the station, and each call to a block crosses over with its values. This sets some limits:

| Part of a toolkit | In a WebAssembly plugin |
| --- | --- |
| Blocks and [[reference/cpp-api#step\|steps]], with numbers, vectors, tables and texts | Work as in a native plugin |
| Station objects, models, shared state, analyses, ports for physical connections | Can't be in it. The plugin isn't loaded, and the message names the part |
| Images and other [[reference/cpp-api#values\|handles]] | Can't cross |
| The variables of the run | A block can set one. It can't read one |
| Files | Only those in the open folder on the scratchpad, or in the folder of a Python or Julia station. There it may also write into `output/` |
| Memory | 1 GiB at most, and one thread |

A toolkit with a part that isn't possible keeps its native plugin. `opencv` does so because of its images. The toolkits that yours builds on are inside its WebAssembly plugin, so it doesn't change when one of them is updated.

A call takes about 2.5 µs longer than in a native plugin: a flow of 20 blocks with numbers needs some 60 µs for a step instead of 10. The first start on a computer translates the file to machine code, 0.13 s for `optimization`. The result is kept in `cache/modules/` of Paperboat's folder and is used from then on; `paperboat runtime prune` clears what no plugin or station needs any more.

## An instrument of its own

A monitor names the instrument that shows it on the Board. Besides Simplicial's own, such as `"graph"` and `"display"`, that can be an instrument from your toolkit. This block has a dial with a hand:

```cpp
// src/labblocks/dial/dial.cpp
struct Dial final : NumericBlock {
  void step_into(const Context&, Ports) override {}
};

void add_dial(Registry& registry) {
  registry.add(define_block<Dial>(
      "labblocks", {.type = "dial",
                    .label = "Dial",
                    .kind = Kind::Monitor,
                    .inputs = {{"in", "signal", "rad"}},
                    .instrument = "dial",
                    .description = "Shows an angle as a hand on a dial."}));
}
```

A monitor shows what comes in at `in`, so the input must have this name. `register_labblocks` calls `add_dial(registry)`, and `CMakeLists.txt` lists the file.

The dial itself is a React component in the folder `web` of the block. `register` gives it to the page under the name that the block uses:

```tsx
// src/labblocks/dial/web/index.tsx
import type { InstrumentProps, ToolkitWebHost } from "@paperboat/host";

function Dial({ name, latest, idle }: InstrumentProps) {
  const angle = typeof latest === "number" ? latest : 0;
  return (
    <svg viewBox="-50 -50 100 100" role="img" aria-label={name} opacity={idle ? 0.4 : 1}>
      <circle r="44" fill="none" stroke="currentColor" strokeWidth="2" />
      <line x2={40 * Math.cos(angle)} y2={-40 * Math.sin(angle)}
        stroke="currentColor" strokeWidth="4" />
    </svg>
  );
}

export function register(host: ToolkitWebHost): void {
  host.registerInstrument("dial", Dial, { size: "compact", order: 0 });
}
```

`latest` is the newest value, and `idle` is true until the first one arrives. The other properties, such as the history of the signal and the size of the place on the Board, are in [host.ts](https://github.com/paperboatlab/simplicial/blob/main/web/src/board/host.ts).

When the toolkit is installed, Simplicial bundles every `web/index.ts` and `web/index.tsx` in it into one file, `web-dist/index.js`. This needs `npx`, which comes with [Node.js](https://nodejs.org). Without it the blocks work and only their instruments are missing.

React isn't in the bundle, and neither are Paperboat's own parts for the window: the page lends its copies of `react`, `react-dom` and `@paperboatlab/ui` with `/plot`, `/scope` and `/stage`. A bundle that imports another part of `@paperboatlab/ui` isn't loaded.

## Where it is in the code

These files are in `engine/toolkit/` of Simplicial's repository:

| Part | What it does | Where |
| --- | --- | --- |
| Search and loading | Finds the plugins and registers their blocks | `src/plugin.cpp` |
| The interface | Names every call of a WebAssembly plugin (`PB_PLUGIN_ABI`, version 1) | `include/paperboat/plugin.h` |
| The format of a call | Writes values as bytes, in both directions | `src/plugin_wire.cpp` |
| The plugin's side | Answers the calls inside the `.wasm` file | `src/plugin_module.cpp` |
| The station's side | Runs the file in Wasmtime, with the limits above | `src/wasm_plugin.cpp` |
| The cache | Keeps the machine code of a plugin | `src/module_cache.cpp` |
| Installation | Copies, compiles, bundles and removes toolkits | `src/installer.cpp` |

`addons.toml` tells Paperboat which commands of Simplicial install, list and remove a toolkit. A WebAssembly plugin that Paperboat has fetched and checked is handed over in the environment variable `PAPERBOAT_ADDON_PLUGIN`.

The list of toolkits that people can add comes the other way. Simplicial reads no package index itself and asks `paperboat toolkit list --json`. A command waits up to 10 s for the answer. A station and the page server ask in the background, and use the last answer until the next one is there.

## Troubleshooting

| Message | Cause and fix |
| --- | --- |
| *unknown toolkit "labblocks", and … has no toolkit.toml to say what it is* | The folder isn't the toolkit's. Give the one that holds `toolkit.toml` or `engine/toolkit/labblocks/`. |
| *… names it "encoders": install it under that name* | The folder and `toolkit.toml` disagree. Add `--name encoders`. |
| *… takes the name of a package built into Simplicial* | `signal`, `math` and the other built-in toolkits keep their names. Choose another one. |
| *… takes the name of one of Simplicial's headers* | A toolkit's header is `paperboat/toolkit/<name>.hpp`, where Simplicial's own are, such as `station.hpp` or `model.hpp`. Choose another one. |
| *cmake build failed* | The lines below it come from the compiler. Correct the code and install again. |
| *its web part did not bundle; its blocks work, its instruments will not show* | `npx` is missing or `index.tsx` has a mistake. The rest of the message says which. |
| *plugin ABI …, this Simplicial reads ABI 1* | The WebAssembly plugin was made for another interface. Compile it with the image of your Paperboat. |

## See also

- **Topics:** [[guides/run/install-toolkits|Install a toolkit]], [[guides/share/make-a-package|Make a package]]
- **Reference:** [[reference/cpp-api|C++ API]], [[reference/blocks/index|Blocks]]
- **For developers:** [[technical/station-modules|Station modules]], [[technical/development|Work on the code]]
- **Paperboat:** [Write a toolkit](pb:paperboat/develop/toolkits), [Package indexes](pb:paperboat/develop/package-index)
