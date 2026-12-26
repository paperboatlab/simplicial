# Results, servers and help ids

This page describes three things that reach from the engine into the window: how a run becomes a results file, how a window makes sure that it still talks to its own server, and how {kbd}`F1` finds the right page of this guide.

## Results files

A results file, `.pbr`, holds [[guides/see-results/save-results|the results of a run]]. Every run writes one while it goes, in the window and in the terminal, whether somebody saves it later or not. `core::RunResults` takes the samples and the messages of the run and writes them into a folder that has the form of an unpacked results file:

```text
~/.local/share/paperboat/cache/pbr/spool/simplicial/
  20261014-091502-118-48211-000000-run-1.pbr
  20261014-091733-604-48211-000001-run-2.pbr
  .20261014-092010-377-48211-000002-run-3.pbr.writing
```

The name begins with the date and time of the start, in UTC, so the runs sort by age. Until the run has finished, the name begins with a dot and ends with `.writing`. A shared hub has a folder of its own for its runs, `simplicial-<the share's folder>`. Runs that an earlier Simplicial kept in `cache/simplicial/runs/` are removed when a new run starts.

Paperboat's results service writes the folder when it runs and keeps the runs of this home. It gets the same calls that the engine would make, sent by `ServiceWriter` from a thread of its own, so the run doesn't wait for them, and the file is the same. Otherwise the engine writes the folder itself. A run starts no service and needs none.

Old runs are cleared when a new one starts. A run that somebody writes, shows or saves is held by a shared lock on its folder (`flock`, in `core::RunHold`) and stays; the lock ends with the program that has it. Of the others the last three stay. On Windows, and on a network drive without such locks, only the last three stay.

The page tells its station which run it shows, in `results` of the message `flow.watch`, so that a station that has started again holds the run too.

**Save results…** asks the results service for a copy of this folder (`subset`), all of it or a range and some signals, after it has looked whether the range has a sample. The message `run.finished` names the folder in `results.run`. A guest of a shared hub gets a run by this name alone, and gets no list of them. `paperboat run … --results run.pbr` zips the finished folder to `run.pbr`: the command hands the name to the station in the environment variable `PAPERBOAT_RESULTS`.

### Where each part comes from

[[reference/formats#results-files|File formats]] lists the parts of a results file. This is where Simplicial gets them:

| Part | Source |
| --- | --- |
| `tables/` | The samples of the monitors and the To series blocks. Signals that are first sampled at the same time share a table: `main`, then `main2` and so on |
| `parameters.csv` | The variables, params, properties and settings of the run. A param that is bound to a variable or a formula stands there with the value that it got |
| `events.csv` | The messages `monitor.state` and `node.state`, for instance when a lamp goes on or a step of a step flow is done, and the end of the run |
| `log.csv` | The messages `log`: the first 10,000 and the last 1,000 |
| `[[seed]]` in the manifest | The message `run.seeds`, with the seeds that random blocks were given or have drawn |
| `[[component]]` in the manifest | The station's module with its SHA-256, and the toolkits that the station imports |
| `[[source]]` and `sources/` | The flow file and the text files of the station, up to 8 MiB. Each file that a block has read is listed with its size and its SHA-256 |
| `extensions/simplicial/run.json` | The flow, the objects, the variables and the settings as the run got them. With it, a flow that was never saved can still be read back |

### Rules for results

- **Every sample is written as it was computed.** Nothing is left out or rounded. The tables reach the disk at least every 100 ms while samples come in, so a crash costs no more than that.
- **A number is written in one way only,** the shortest one that reads back as the same number. The same run therefore gives the same bytes, also when Julix has run the flow and `save_results` has written the file.
- **Secrets are taken out where the library writes.** What looks like a key, a token or a password becomes `[removed]` in every part, also in the tables, in `run.json` and in the manifest, and a last line in the log counts them. A text counts as one by its form, by the name beside it, or because the same text was taken out for its name elsewhere: [[reference/formats#results-files|File formats]] has the rule in full. A source file with a secret in it is listed with its hash and not copied.
- **`guaranteed = true` in the manifest is a promise** that the run gives the same numbers on every computer. It stands there when a [[technical/station-modules|station module]] computed the run and nothing reached it from outside while it ran: no variable from Julix, no changed value, and no key that a block listens to.

The engine writes with `paperboat::pbr`, the C++ library for results files. Its code lives in Paperboat's repository in `src/pbr`. The build fetches it at the commit `PAPERBOAT_PBR_COMMIT`, which stands in `engine/cmake/pins.cmake`. The Paperboat guide shows how to [read and write such files in C++](pb:paperboat/develop/results#read-and-write-in-c).

### The page and results files

The page reads and writes no `.pbr` itself. It asks Paperboat's results service, which `paperboatd` runs (`docs/pbr/api.md` in Paperboat's repository), through the kit's `pbrClient`. The page server passes each request under `/__paperboat/pbr/` on to it with `paperboat::pbr::Relay` (`engine/core/src/web/pbr_routes.cpp`), starts `paperboatd` when it isn't running, and sends the answer to the page piece by piece.

- **Which folder.** The service gets the folder or hub that the window has open, whatever root a request names. It refuses a path that leaves the folder, a hidden one and a link.
- **Read only.** An example, also one in a folder that is open. For a guest of a shared hub also every folder that `hub.toml` names as a package, `packages/`, and a hub that lies inside the hub. While `hub.toml` can't be read, a guest writes nowhere. A guest's changes carry the name that the hub's gateway gives.
- **No service.** The answer is 502 with the reason, and the page says that Paperboat has to be started or updated. A run doesn't need the service: it writes its results itself then, and From series and To series read and write their files with the library.

The tests of these routes ask the real service. `scripts/build_pbr_service.sh` builds it from the pinned Paperboat commit, and `PBR_SERVICE` tells the tests where it is.

## How a window keeps to its server

When a session ends, the next one can get the same ports. A window that was left open would then talk to a stranger: another flow, or the Paperboat home of somebody else. Each server therefore has an id, a random text that it makes when it starts. *Server* means both programs that a window talks to here, the page server and the station.

- The station says its id in its first message, `hello`, in the field `server`.
- Every HTTP answer has the id in the header `X-Paperboat-Server`.
- The window keeps the first id that it hears from each address. It sends the id of the page server along with every request, and it sends nothing to a station before its `hello` has shown the right id.

| What happens | The id | The window |
| --- | --- | --- |
| You restart the station from the menu | Stays, because the new process gets it in the variable `PAPERBOAT_SERVER_ID` | Goes on |
| The connection breaks for a moment | Stays | Connects again |
| Simplicial is closed and opened again on the same port | Is another one | Stops asking and shows [[reference/interface#simplicial-stopped\|Simplicial stopped]] |

A server refuses a request that names another server with the status 409, so a click in an old window can't change anything in a new session. A server that sends no id is never taken for another one.

Both servers also answer only the programs of the user they run as: [[technical/page-server#whose-connection-it-is|Page server]] says how.

Paperboat's station host can be newer than the Simplicial it works for. It then leaves out of every message what that Simplicial wouldn't understand. The host reads the known fields from `protocol/schema/paperboat-0.schema.json` of the installed version and hands them to `core::set_schema_keys`.

## Help ids and messages

Each panel, dialog, block and message has a *help id*. {kbd}`F1` with the focus in a panel or on a block, and **Learn more** on a message, open the page of the guide that has the id, in a window over the app.

The guide comes with the page. The build exports `docs/` into `web/dist/docs`, and the file `reader/help.json` there names the page and the section of each id. So the window shows the guide of its own version, without a connection. Each id also has an address on the website:

```text
https://paperboatlab.org/docs/simplicial/next/help/simplicial.panel.flow.html
```

In place of `next` a release has its own version.

| Kind | Example | Declared in | Its place in the guide |
| --- | --- | --- | --- |
| Panel, page, dialog | `simplicial.panel.flow` | `INTERFACE` in `web/src/docs.ts` | A section of [[reference/interface\|Interface]], named in the front matter of the page |
| Built-in block | `simplicial.block.state-space` | `blockHelp` in `web/src/docs.ts`: the type, with a hyphen for each underscore. `web/src/flow/blockPages.ts` says which blocks have one: those of the built-in toolkits | [[reference/blocks/continuous/state_space\|The page of the block]] |
| Message | `simplicial.msg.run-failed` | `web/src/messages.ts` | An entry in [[reference/messages\|Messages]] |

`web/src/messages.ts` is the only place for the words of a message, also when the engine says it. Each entry has a title, what the message means and what helps. In C++ you name the message and fill in its values:

```cpp
throw say("simplicial.msg.no-installed-station", {{"name", name}});
```

Over HTTP the words are the body of the answer, and the id goes along in the header `X-Paperboat-Msg`. There the window finds it, and offers **Learn more** for an error of the engine too.

After a change, `npm run docs:export` writes the ids and messages into the guide, and the messages of the engine into `engine/core/include/paperboat/core/said.hpp`. [[technical/development#after-you-change-a-text|Work on the code]] says what else is made from other files.

## See also

- **Topics:** [[guides/see-results/save-results|Save results to a file]], [[guides/run/run-from-the-command-line|Run a flow in the terminal]]
- **Concepts:** [[concepts/runs-and-results|Runs and results]]
- **Reference:** [[reference/formats#results-files|Results files]], [[reference/messages|Messages]]
- **For developers:** [[technical/page-server|Page server]], [[technical/development|Work on the code]]
- **Paperboat:** [Results in Python and C++](pb:paperboat/develop/results)
