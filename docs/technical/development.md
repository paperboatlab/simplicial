# Working on the code

Tests, the benchmark and the tools of the repository.

## The engine benchmark

`engine/bench/` measures the run core. It is where the engine fast path ([simplicial#258](https://github.com/paperboatlab/simplicial/issues/258)) is measured: WebAssembly at most 1.5 times native. `paperboat_bench` runs four fixtures, each a flow on a station:

- `pid-position`: QA's MotorMSDLumped, a generated Modelica model, under a PID.
- `modelica-pid`: QA's MotorMSDPID, a model holding its own PID.
- `block-chain`: 22 built-in blocks.
- `discrete`: discrete blocks at several rates.

The bench runs each fixture through `core::run` with a record sink, as a host runs a flow headless. For each fixture and solver it gives the median of seven runs after a warm-up, the time per major step, and an FNV-1a digest of every record. A NaN is counted as one value in the digest.

```sh
scripts/bench.sh                    # native and Wasmtime, 60 s of each fixture, and the table
NATIVE_ONLY=1 scripts/bench.sh --fixture block-chain --solver rk4
```

The digests make a test, `bench_identity`, over 3 s of each fixture. A change that should leave the numbers alone keeps them. A change that alters the numbers on purpose rewrites them with `paperboat_bench engine/bench --write <file>` and says why. The committed digests (`identity.txt`) are WebAssembly's, the same bits on every platform, and the test runs in the `wasm-tests` build, as CI's. Native bits depend on the compiler and the C library until [simplicial#257](https://github.com/paperboatlab/simplicial/issues/257) pins them (CI's Linux x86\_64 and a developer's differ). So natively a change is checked against the digests of the build before it, with `--write` on the base and `--check` after. `engine/bench/README.md` says where each fixture came from.

## The run core's tests

`paperboat_core_tests` holds the test files that need only the run core: solvers, blocks, steps, the station, events, variables, connections, maths, vectors and lists. Natively, ctest runs them like every other test. CI also builds them for WebAssembly and runs them under the pinned Wasmtime:

```sh
PRESET=wasm-tests scripts/build_wasm.sh && scripts/test_wasm.sh
```

The `wasm-tests` preset makes Wasmtime the cross-compiling emulator, with exceptions on and the test data folder mapped in at its own path. That run is deliberately outside `scripts/test.sh`'s sandbox: the module can reach nothing but the test data, while natively `paperboat_core_tests` runs in the sandbox with the rest. `paperboat_tests` keeps everything that needs the host (the session and server, records, processes, installers, plugins, hubs), and those tests stay native. This build only checks that the module passes the tests; it doesn't compare its bits with native ones. That proof belongs to [simplicial#257](https://github.com/paperboatlab/simplicial/issues/257).

## Checks

- The engine's help, usage lines and messages name `simplicial` (`simplicial new`, `simplicial start <station>`), not `paperboat`: `paperboat` is the platform's CLI and runs only the commands `commands.toml` lists, while `simplicial <command>` reaches every one. So do `--version`, the scratchpad's start line and the web app's.
- `ARCHITECTURE.md` maps the code: what each folder holds, how data moves, and where to make common changes. `scripts/README.md` lists every script and what CI runs.
- The repository is formatted and linted with Biome (TypeScript, JavaScript, CSS and JSON) and clang-format (C++). `npm run check` runs the formatters' check, the linter and the type check, as CI's `checks` job does; `npm run format` rewrites what it complains about.
- Before a release publishes, the parity fixtures' modules are run in `paperboat-station` on Linux and macOS, x86\_64 and arm64, and must give the same bits on every platform (`parity.yml`, [simplicial#257](https://github.com/paperboatlab/simplicial/issues/257)).
- `engine/tests/release_toolkits_test.sh` checks toolkit stations on a release install, in CI: the cart-pole example starts from its module in Paperboat's station host with the build image's toolkits and runs its starter, and, when the image lacks a toolkit, the wait screen's Install builds it as a plugin and the station starts.

## See also

- [[technical/architecture]]
