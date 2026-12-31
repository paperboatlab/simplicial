# Work on the code

Build Simplicial from its source, try your build, and check a change before you send it. For a station or a toolkit of your own you need none of this: [[guides/stations/index|Make a station]] and [[technical/toolkit-plugins|Toolkit plugins]] work with the installed app.

## Build it

The engine needs CMake 3.25 or newer, Ninja and a C++20 compiler, and the page needs Node.js 22.18 or newer. [Build from source](pb:paperboat/develop/building) in the Paperboat guide says how to install them.

```sh
git clone https://github.com/paperboatlab/simplicial.git
cd simplicial
scripts/build.sh -DPAPERBOAT_BUILD_TESTS=ON   # the engine and its tests, into engine/build
npm ci && npm run build                       # the page, into web/dist
```

The first build downloads the C++ libraries and takes longest. It uses two processor cores, so that you can go on working. `JOBS=8 scripts/build.sh` uses eight.

`npm run build` also makes this guide into `web/dist/docs`, which {kbd}`F1` opens in the window. The first time, it downloads the release of [Malachite](pb:malachite/index) that does this, and keeps it in `~/.cache/paperboat-docs`. Set `MALACHITE` to the folder of another one to use that. A fault in a page, such as a link that leads nowhere, stops the build.

While you work on the page, `npm run dev` builds it again each time you save a file. Load the window again to see the change.

An engine built like this loads only [[technical/toolkit-plugins|toolkit plugins]] that were made for your computer. To load WebAssembly plugins too, build it with Wasmtime, which `scripts/wasmtime.sh` downloads:

```sh
scripts/build.sh -DPAPERBOAT_BUILD_TESTS=ON -DPAPERBOAT_WASMTIME="$(scripts/wasmtime.sh)"
```

## Try your build

`bin/simplicial` starts the engine and the page from this folder. The port is free to choose:

```text
$ bin/simplicial ~/flows --port 30480
Simplicial web app on http://localhost:30480/  (Ctrl+C stops it)
```

Open that address in a browser. The window works with your own hubs and packages, as the installed Simplicial does.

To let Paperboat open your build in place of the installed one, link the folder:

```sh
paperboat app install simplicial --from .
```

## Test a change

| Command | What it checks |
| --- | --- |
| `npm run check` | Format, common mistakes and types, in seconds. Run it before every commit |
| `scripts/test.sh` | The engine |
| `npm test` | The parts of the page that need no browser |
| `npm run e2e` | The page in a browser without a window, together with the engine |
| `PRESET=wasm-tests scripts/build_wasm.sh && scripts/test_wasm.sh` | The [[technical/architecture#the-run-core-and-the-host\|run core]] as WebAssembly |
| `scripts/test_wasm_plugins.sh` | A toolkit as a WebAssembly plugin: the same results as compiled in, and the time that a call takes |

To run a part of the engine's tests, add words of their names after `-R`. A test file of the page runs alone too:

```sh
scripts/test.sh -R "PID"
scripts/sandbox.sh -- node --import ./web/scripts/kit.ts --test web/test/menus.test.ts
```

The tests put themselves into a sandbox with its own Paperboat, so they don't touch your hubs, packages or containers. `npm run format` corrects what `npm run check` says about the format.

On GitHub, a pull request runs the first three and exports this guide. The slow ones run on `main` after the change is merged, and every night. To have them earlier, start the workflow *ci* on your branch by hand.

## Measure the speed

`engine/bench/` is a benchmark of the run core. It runs nine flows, among them a PID on a Modelica motor, a chain of 22 blocks, and discrete blocks with several sample times. Use it when you change a solver, the sorting of a flow, or how a step is computed.

```sh
scripts/bench.sh                                                      # everything
NATIVE_ONLY=1 scripts/bench.sh --fixture block-chain --solver rk4     # one flow
```

Each flow runs seven times, for 60 simulated seconds, as native code and as WebAssembly. You get a table with the median time of each, their ratio, and whether both gave the same bits. The aim is that WebAssembly takes at most 1.5 times as long.

### Check that the results stayed the same

A faster engine should still compute the same numbers. The benchmark can write a *digest* of each run, a short number made from all its results. Two runs with the same digest gave the same results, to the last bit.

```sh
engine/build/bench/paperboat_bench engine/bench --write /tmp/before.txt   # before your change
engine/build/bench/paperboat_bench engine/bench --check /tmp/before.txt   # after it
```

Compare native builds only on one computer, because their last digits depend on the compiler. The digests of WebAssembly are the same everywhere, so they lie in the repository, in `engine/bench/identity.txt`. The test `bench_identity` compares them.

### When the results change on purpose

Two files in the repository change then, in the same pull request, and its text says why:

- **`engine/bench/identity.txt`:** write it again with `--write`, with the benchmark running under Wasmtime. `scripts/bench.sh` shows how to start it there.
- **`engine/bench/results/pid-position.pbr`:** the results file of one of these runs, which the tests read. A run on GitHub makes the new one. Take it from the artifact *station-host-results* of the job *Stations in paperboat-station*.

## After you change a text

Some files in the repository are made from others. Make them again after a change, and commit them with it. A pull request fails when one is out of date.

| What you changed | What to run |
| --- | --- |
| A key, a menu, a command, a setting, a message or a [[technical/results-and-servers#help-ids-and-messages\|help id]] | `npm run docs:export` |
| The `doc.md` of a built-in block, its ports or its params | `npm run docs:blocks -- --engine engine/build/tools/paperboat-catalog` |
| A message of the protocol, in `protocol/schema/` | `python3 protocol/gen_ts.py` |

A new block, or a block with another name, needs the first two. For a toolkit in a repository of its own, `npm run docs:toolkits` makes the same pages, as a hub.

This guide is the hub `docs/` in the repository. [Write docs](pb:paperboat/develop/writing-docs) in the Paperboat guide shows how to correct a page and look at it.

The engine's own help names `simplicial <command>`, because `paperboat` knows only the commands that `commands.toml` lists. When you write a message that names one of those, say `paperboat <command>`, as in `paperboat build`: that is what people type.

## See also

- **For developers:** [[technical/architecture|Architecture]], [[technical/page-server|Page server]], [[technical/toolkit-plugins|Toolkit plugins]]
- **In the repository:** [ARCHITECTURE.md](https://github.com/paperboatlab/simplicial/blob/main/ARCHITECTURE.md), the map of the code, and [scripts/README.md](https://github.com/paperboatlab/simplicial/blob/main/scripts/README.md), every script
- **Paperboat:** [Build from source](pb:paperboat/develop/building), [Write docs](pb:paperboat/develop/writing-docs)
