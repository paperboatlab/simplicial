# Results, servers and help ids

The results library, and how a window finds its server and its help.

## Results files

`paperboat::pbr` ([simplicial#464](https://github.com/paperboatlab/simplicial/issues/464), in paperboat-devel since [paperboat#586](https://github.com/paperboatlab/paperboat/issues/586)) is the Paperboat container, `.pbr`, and its first kind, results, as Paperboat's `docs/pbr/` specifies them (`container.md`, `results.md`). It is the C++ one of the four libraries (the kit's TypeScript, JulixBase's Julia, paperboat's Python) held byte for byte to one set of conformance fixtures, and it needs nothing else of the engine: it lives in paperboat's `src/pbr`, and the engine builds it from there at the paperboat commit in `PAPERBOAT_PBR_COMMIT` (`engine/cmake/pins.cmake`), with `FetchContent` and `SOURCE_SUBDIR src/pbr`. toml++ reads a manifest, miniz deflates and inflates, and the zip itself is the library's own, so what an entry may be (stored or deflated, Zip64, no link, the manifest first) is the container's rule, not a zip library's.

```cpp
#include <paperboat/pbr/results.hpp>
namespace pbr = paperboat::pbr;

auto r = pbr::Results::open("runs/motor-step.pbr");   // a zip or its folder; pbr::Refused names why not
for (const auto& col : r.columns("main")) { /* col.id, col.values: one pbr::Datum a row */ }
auto speed = r.series("motor.w");                      // speed.t, speed.value

pbr::ResultsWriter w("run.pbr", manifest);             // .run.pbr.writing/ while it writes
auto& rows = w.open_table("main", {"t", "motor.w"});
rows.append({0.0, 1.5});                               // every double in its one spelling
w.close();                                             // the manifest complete, zipped, renamed in one step
```

`pbr.hpp` is the container: `Container` reads, `Writer` writes the folder form while it runs and zips it at the end, `rewrite` writes a file again keeping every part and key it doesn't know, `format_double` and `parse_double` are the number spelling, `Rows` the CSV dialect read row by row. `results.hpp` is the results kind on it: `Results`, `ResultsWriter` and `rewrite_results`. A part is read as a stream, never all at once, so a large run's tables don't have to fit in memory.

Its conformance tests, every `read/` and `write/` fixture, run in paperboat (`tests/pbr_test.cpp`); here `results_test` and `cli_test` hold the engine's runs to it.

What the spec left to each library, as this one does it:

- **Paths.** A path is checked as UTF-8 but not for Unicode NFC, and a case clash is found by the default lower-case mapping of ASCII, Latin-1, Latin Extended-A, Greek and Cyrillic: the engine carries no Unicode tables. A clash in another script is not found.
- **A writer with no origin** is a script: `app = "script"`, and the compiler in `engine_version` (`"c++ gcc 14.2.0"`), as container.md 2.2 asks a script to name its language.
- **Dates and times** read with an offset are given in UTC with `Z`, as the other libraries give them; a local one stays as written.
- **Numbers** come from `std::to_chars`' shortest digits and `std::from_chars`; a libc++ without a floating-point `from_chars` (Xcode 16) reads with `strtod_l` in the C locale, which rounds the same.
- **A zip entry's CRC** is checked when its part is read to its end: a mismatch is an error, as a broken deflate is.

## A run's results

Every run writes its results with this library ([simplicial#465](https://github.com/paperboatlab/simplicial/issues/465)): `core::RunResults` (`core/include/paperboat/core/results.hpp`, `core/src/results_sink.cpp`, in the host) takes the run's messages and its samples, as a `Records` sink, and writes them as they come, the folder form in `<PAPERBOAT_HOME>/cache/simplicial/runs/<started>-<pid>-<n>-<run>.pbr` (`.<name>.writing/` until the run finishes). A new run removes the oldest past `kKeptRuns` (3), a crash's folder too. The session makes one for every `graph.run`; `run_starter` (a headless `--run`) one for its run, and zips it to `PAPERBOAT_RESULTS` when the CLI's `--results` set it (`run <flow.psf> --results <file>`, `open <flow.psf> --run --results <file>`); a headless run asked for a file that it couldn't write fails. Such a run does not echo the station's JSON lines (each sample is in the file): `StationManager` passes on only the run's `run.finished`, its warnings and errors (an error to stderr), and prints `results: <file>` when the run is done, failed or not, if it wrote the file; `--verbose` passes every line on, as the station host check (`scripts/station_host_check.py`) needs to compare them with the file.

- **Tables.** A series is a monitor input (`node`, or `node.port` for a Scope's), as JulixBase's `FlowRun` names it. The series first sampled at one time make a table (`main`, then `main2`…), its columns in id order, so a guaranteed run saved here and by JulixBase's `save_results` give the same table bytes. A row ends when a sample of another time, or of a series already in it, comes; a series missing from a row is missing there. A vector is a `shape = [n]` signal (columns `id[1]`…), text a `text` one; its unit is its components' when they share one. Every sample is written as it came, in the container's one spelling of numbers. Tables are flushed at most every 100 ms, so a crash loses at most that much.
- **Samples.** The session and `run_starter` give the page a `Records` sink that writes the samples and sends them on as `signal` messages, so the file has every double as computed (a `signal` message's NaN is `null`). A page that ignores the sink sends `signal` messages, and those are read instead.
- **Seeds.** `Block::seed()` is the seed a random block draws from, the one given or the one it drew (`random_seed` in `math/arithmetic_shared.hpp`: from `std::random_device`, never 0). After `plan()` the run sends `run.seeds` (each block's, in id order), which `[[seed]]` keeps as `<node>.seed`. A story's block made again when a path arrives draws again, unreported.
- **What made it.** `parameters.csv`: the variables (`variable`), every node's `params` (`parameter`), the station objects' `props` (`prop`) and the run's settings (`setting`), with the value the run had (a param or prop given by a variable or a formula has the value it got, not the reference, and a formula variable has the value the run computed); `[results.solver]`: the settings, the solver's options flattened. `events.csv`: `monitor.state` (kind `monitor`), `node.state` running, done and failed (`state`), and the stop. `log.csv`: `log` messages, the first 10 000 and the last 1 000. `[[component]]`: the station's module (the station host's `--module`, else the station's program, `station_module_path()`, hashed once a process) and each toolkit the station uses, an installed one with its plugin's hash. `[[source]]`: the `.psf` (`--psf`), the station's folder by its module's hash and its text files (not `build*` folders, hidden files or binary ones, 8 MiB in all), paths relative to the target's folder, else the flow's hub. `extensions/simplicial/run.json`: the graph, station, variables and settings as given, so a run from the page, which has no file, still says what ran.
- **Guaranteed.** `results.guaranteed` is true when a station's module computed the run (a page that never rebuilds: Paperboat's station host) and nothing live fed it: no live variables from Julix, no key, no tuning while it ran.
- **The kept bench run.** `engine/bench/results/pid-position.pbr` is a guaranteed run of the `pid-position` bench flow (MotorMSDLumped, rk4, 0.5 s) in Paperboat's station host, kept for JulixBase.jl's cross-check. CI's station host check (`scripts/station_host_check.py`) writes it again with `--results` and fails unless its tables hash the same; when a change means they shouldn't, take `pid-position.pbr` from the job's `station-host-results` artifact and commit it. `results_test.cpp` reads it with `paperboat::pbr`, and `web/scripts/results-read.ts` with the kit's TypeScript reader (CI's Page job).
- `record.json` (`--record`) stays as it is, for the Station's replay.

## Which server a window is on

A window keeps the server it was opened from ([simplicial#395](https://github.com/paperboatlab/simplicial/issues/395)). When its session stops, another session can take the same ports: the app opened again, or another Paperboat home's. Each engine process has an id that is new each time it starts (`server_id`). A restart keeps it: `station.restart` starts the same command again with the id in `PAPERBOAT_SERVER_ID`, and the new process takes it out of its environment, so nothing it starts inherits it. A station the CLI supervises (on Windows it asks the CLI to start it again) gets one id from the CLI for all of its starts.

- A station says its id in its hello (`server`). The page keeps the first id it hears on the station's address. The page sends nothing on a connection until its hello has said it is that station, and when another id answers there, the page stops reconnecting and sends nothing more.
- Every HTTP answer, from the page server or a station, carries the id in `X-Paperboat-Server`. The page sends its server's id with each request (the kit's `serverFetch`). A server whose id is different refuses that request with 409, so nothing the page asks reaches the wrong server.

When either server has changed, the window shows the kit's `ServerGone` notice: Simplicial stopped, with Reload and Close window. A station or server that sends no id, an older one, is never treated as a different server.

A station host serving for an older engine sends only what that engine's schema accepts. Simplicial 0.3.0's schema refuses the hello's `server`, a toolkit's `plugin` and a log's `msg`, so its `paperboat check` would fail the smoke test of a station in a newer Paperboat's station host. The host reads, from that engine's `protocol/schema/paperboat-0.schema.json`, the properties of each definition that allows no others, by name (a message's `type`, such as `hello` or `log`, and `ToolkitStatus`), and gives them to `core::set_schema_keys` before `core::main`. Each message after that leaves out every key its type's definition doesn't list, and each entry of its `toolkits` every key `ToolkitStatus` doesn't; `type` always stays, and a definition not given keeps all its keys. Given none, every message is sent whole.

## The page server's routes

`simplicial-engine web start` serves the page from `web/dist/` and answers plain HTTP on the same port as the WebSocket (`engine/core/src/web/`). Every route is under `/__paperboat/`. A request must come from this computer (its `Host` and `Origin`), or it is refused with 403. A `POST` that changes something must also carry the page's own `X-Paperboat-Page` header, which a form on another site can't send, or it is refused with 405. Most routes ask the `paperboat` command, so they answer an empty list when Paperboat isn't installed.

| Route | What it does |
| --- | --- |
| `workspace` | `GET`: the folder or hub the window works in. `POST {folder}`, `{hub}`, `{file}` or `{}` switches it |
| `recent`, `settings` | The store every app shares: Recent, and the settings (`POST` writes through `paperboat settings set`) |
| `hubs`, `hub/files`, `hub/file` | The hubs (`paperboat hub list`), a hub's or folder's tree with its stations, one `.psf` or `.pss` to read or write, and a screenshot to save in `screenshots/`. A hub is `?hub=<id>`, a folder `?folder=<absolute path>` |
| `hub/apps`, `hub/sessions`, `hub/open`, `hub/malachite` | Other apps: those installed and running, opening a file in another app, and Open in Malachite |
| `station/find`, `station/start`, `station/log`, `station/install` | A flow's station: where it is, starting it in the background, its start log, and installing the optional toolkits a failed start was missing |
| `stations`, `status` | The stations running now, and what each station is doing, starting ones included |
| `examples`, `example/open`, `example/copy` | Paperboat's examples for Simplicial: the list, opening one in place, copying one to a folder |
| `package/check`, `package/install`, `package/plan`, `package/make`, `package/pack` | Packages: what a flow needs, installing one in the background (`202 {id}`, then `GET ?id=`), what an install would add, and Make a package from these… |
| `subsystems` | The block library's Subsystems shelf: the `.pss` files packages installed |
| `toolkits`, `toolkits/<name>/index.js` | The installed toolkits' web parts, which the page loads before its first draw, and their files |
| `launcher` | Opens Paperboat's Launcher on its Runtimes or Packages page |
| `variables.remote`, `share` | Live variables from Julix: the merged list, and the WebSocket Julix sends them on |

## Help ids and messages

Every panel, page and dialog of the page has a help id, and every message the user can see has an id with what it means and what to do. Both are declared in the page and checked by CI:

- `web/src/docs.ts` names every panel, page and dialog. F1 opens the docs page of the one around the focus, else Simplicial's docs. The docs version in that address is the release's when the commit is its tag, else `next`.
- `web/src/messages.ts` is the message catalogue: every toast the page shows and every error the engine sends.
- `npm run docs:export` writes the keys, the Ctrl K commands, the settings, the messages and the help ids to `docs/export/`, where the docs build reads them, and the engine's messages to `engine/core/include/paperboat/core/said.hpp`. The engine fills one in with `say("simplicial.msg.<id>")`, and an HTTP refusal carries its id in `X-Paperboat-Msg` so the page's toast can link to it. CI fails when either output is stale.

The behaviour behind them (F1, toasts, the message format) is the UI kit's, `@paperboatlab/ui`.

## See also

- [[technical/page-server]]
- [[reference/formats]]
