# engine

The C++20 engine of [Simplicial](../README.md): the run core, the built-in toolkits, the station host, the
`paperboat/0` WebSocket and HTTP server, and the `simplicial-engine` command. Names that start with `paperboat` here
(namespaces, targets, binaries) are this engine's own, not the Paperboat platform's: see
[ARCHITECTURE.md](../ARCHITECTURE.md#simplicial-and-paperboat).

**Docs:** [ARCHITECTURE.md](../ARCHITECTURE.md#the-engine) for the map, then
[Inside Simplicial](https://paperboatlab.org/docs/simplicial/next/technical/index.html) and
[Write stations](https://paperboatlab.org/docs/simplicial/next/guides/stations/index.html) (sources in [`docs/`](../docs/)).

## Build

Requires CMake 3.25+, Ninja and a C++20 compiler:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

From the repository root, `scripts/build.sh` does the same with CI's flags; `scripts/build_wasm.sh` builds the run
core for WebAssembly ([scripts/README.md](../scripts/README.md)).

## Test

From the repository root (the tests refuse to run outside the sandbox `scripts/test.sh` makes):

```sh
scripts/build.sh -DPAPERBOAT_BUILD_TESTS=ON && scripts/test.sh
```

The pbr library (`paperboat::pbr`) is paperboat-devel's, built from paperboat's `src/pbr` at the commit in
`PAPERBOAT_PBR_COMMIT` (`cmake/pins.cmake`); its conformance tests run in paperboat. It brings `paperboat::files`, which
opens and saves the files of a folder beneath it.
