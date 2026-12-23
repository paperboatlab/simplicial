# Docs 1.0.0: review

Branch `docs/1.0.0`. Remove this file before merging. 71 pages, 18 screenshot placeholders. Docs check: 0 errors, 19 warnings (all `pb:` links into guides that are not exported here). Help ids: 125 of 125 (non-kit) resolved before, 125 of 125 after, all now on a section.

**Nothing here was tried in the running app.** Every fact comes from reading code, the old pages or the command line's help.

## Look at these first

1. **`engine = ">=0.1"` and `find_package(Paperboat 0.1)`** in the `paperboat new` C++ template and Articula's exports. The SDK's version file uses SameMajorVersion (`engine/CMakeLists.txt:305`), so a 1.0.0 SDK refuses them. This looks like a release blocker. The docs say only "same major, no older".
2. **Old page addresses die.** `getting_started.html`, `user_manual.html#flow` and others are named in `scripts/docs-offline.ts` (lines 169, 209; its test will fail), `README.md:24`, the toolkits' `doc.rst` files (`engine/toolkit/src/group/docs/index.rst`, `step/docs/index.rst` and others), code comments and templates (`docs/stations.md`), `ARCHITECTURE.md`, `engine/README.md`. None changed (docs only).
3. Walk **Getting started** and the two **tutorials** by hand.

## What changed

| Old page | Now |
| --- | --- |
| `index.md` | rewritten: one paragraph and the categories |
| `getting_started.md` | rewritten as `getting-started.md`, now the hub's start page (`start` in `.paperboat/reader.toml`), with the contents at its end |
| `user_manual.md` | removed; split into `guides/`, `concepts/`, `reference/` |
| `stations.md` | removed; `guides/stations/`, `reference/station-files.md`, `cpp-api.md`, `python-julia-api.md` |
| `flow_files.md` | removed; `reference/formats.md`, `technical/page-server.md` |
| `technical_manual.md` | removed; `technical/` |
| `tutorials.md` | removed (it was a placeholder); `tutorials/` |
| `messages.md` | moved to `reference/messages.md` |

Every other page is new.

## Old section → where its facts are now

| Old section | Now | Left out |
| --- | --- | --- |
| Getting started: Install | getting-started, guides/run/install-toolkits, guides/share/pack-a-station | "no macOS release" (false); version numbers |
| Getting started: Examples | guides/write/open-an-example | the link to a platform pull request; minimum runtime version |
| Getting started: Ports | reference/commands | |
| Getting started: Files | guides/organise/open-and-save, reference/interface, concepts/flows-and-stations, technical/page-server | "From 0.4.1" history |
| Getting started: A flow and its station, When Simplicial stops | guides/organise/open-a-flow-on-its-station, troubleshooting, reference/interface | |
| User manual: Setup, Flow | guides/write/*, reference/interface | "Not written yet" notes |
| User manual: Variables | guides/write/use-variables, with-other-apps (Julix) | |
| User manual: Block library | reference/interface, guides/write/add-and-wire-blocks, save-a-subsystem | |
| User manual: Run, Run settings | guides/run/run-and-replay, reference/run-settings, concepts/sample-times-and-solvers | the notch's rounding of the clock step |
| User manual: Run results | concepts/runs-and-results, reference/formats, guides/run/run-from-the-command-line, guides/see-results/save-results | "From 0.5.x" history |
| User manual: Runtimes and toolkits | guides/run/install-toolkits, technical/toolkit-plugins, reference/commands | the Windows install row (no Windows release); Paperboat older than 0.6.0 installing optimization 0.2.0; Simplicial 0.4.1 opening no file in the scratchpad |
| User manual: Make a package | guides/share/make-a-package | some wording of the dialog's warnings |
| User manual: Settings, Shortcuts, Help, Screenshots | reference/settings, shortcuts, interface, guides/share/take-a-screenshot | keys and behaviour shared by all apps (Show files, Switch app, back): linked to the Paperboat guide |
| Stations: C++ (SDK, pack, start) | guides/stations/write-a-cpp-station, reference/station-files, reference/cpp-api | ABI 1, 0.2.0 and 0.3.0 history, the dead `native =` line, "removed at 1.0" (main still runs Values blocks) |
| Stations: blocks and Models of numbers, Articula's generator | reference/cpp-api, technical/station-modules | |
| Stations: Python and Julia | guides/stations/write-a-python-station, -julia-, reference/python-julia-api, technical/toolkit-plugins | the planned shared-memory path (paperboat#438) |
| Stations: Running headless | reference/commands | per-OS notes on static constructors and Windows line ends |
| Flow files (all) | reference/formats, technical/page-server | |
| Technical manual (all sections) | technical/* | version history; a "Not written yet" note on the protocol lifecycle |

## Checklist, page by page

- [ ] `concepts/blocks-ports-and-values.md`: An input takes one wire; unwired number reads 0.
- [ ] `concepts/flows-and-stations.md`: Flow holds only the difference.
- [ ] `concepts/index.md`: Category page.
- [ ] `concepts/runs-and-results.md`: Last three runs kept (`results_sink.cpp`).
- [ ] `concepts/sample-times-and-solvers.md`: Engine run core; colours under View > Sample times.
- [ ] `concepts/trust-and-starting-stations.md`: #667, #687, #689.
- [ ] `getting-started.md`: Supported systems (release notes, CI matrix); the loop's port and setting names (`engine/toolkit/src/*`); a new Scratchpad flow holds Sine → Graph (`engine/scratchpad/scratchpad.cpp`). Please walk the task once.
- [ ] `guides/organise/index.md`: Category page.
- [ ] `guides/organise/open-a-flow-on-its-station.md`: `ProjectNotice.tsx`, `Review.tsx`, station search order.
- [ ] `guides/organise/open-and-save.md`: `menus.ts`, kit file menu, Show files behaviour.
- [ ] `guides/organise/use-the-station-page.md`: `web/src/StationPage.tsx`.
- [ ] `guides/organise/work-in-a-hub.md`: Hubs window (#693).
- [ ] `guides/run/change-run-settings.md`: `RunSettingsDialog.tsx`.
- [ ] `guides/run/index.md`: Category page.
- [ ] `guides/run/install-toolkits.md`: `web/src/Toolkits*`, WebAssembly plugin facts (kept from the old manual, not re-run), tool install commands.
- [ ] `guides/run/run-and-replay.md`: `RunNotch.tsx`, `runNotch.ts`, `replay.ts`: speeds, replay keys, 20 000 frames / 64 MB.
- [ ] `guides/run/run-from-the-command-line.md`: `commands.toml`, `engine/tools/simplicial_engine.cpp`.
- [ ] `guides/see-results/index.md`: Category page.
- [ ] `guides/see-results/plot-with-the-scope.md`: Kit `plot/scope`: keys, Span 10 s, export list.
- [ ] `guides/see-results/record-and-play-signals.md`: `base/from_series/doc.rst`, `to_series/doc.rst`.
- [ ] `guides/see-results/save-results.md`: `SaveResultsDialog.tsx`, `saveResults.ts`.
- [ ] `guides/see-results/use-the-board.md`: Kit `board/Board.tsx`, `web/src/board/Board.tsx`.
- [ ] `guides/see-results/watch-the-station.md`: `station/StationPanel.tsx`.
- [ ] `guides/share/edit-a-flow-together.md`: `web/src/flow/liveFlow.ts`; scope from #629.
- [ ] `guides/share/index.md`: Category page.
- [ ] `guides/share/make-a-package.md`: Kept from the old manual; `MakePackage`.
- [ ] `guides/share/pack-a-station.md`: `scripts/package_station.py`.
- [ ] `guides/share/take-a-screenshot.md`: Kit screenshot tool.
- [ ] `guides/share/work-in-a-shared-hub.md`: Shared hub limits (#634, #647, #651, #652, #658). Needs two people to check.
- [ ] `guides/stations/check-a-station.md`: `core/src/station_manager/check.cpp` (`--fast` skips smoke and golden).
- [ ] `guides/stations/create-a-station.md`: `engine/tools/templates`. Run `paperboat new` once.
- [ ] `guides/stations/index.md`: Category page.
- [ ] `guides/stations/make-a-station-from-modelica.md`: Articula's export page.
- [ ] `guides/stations/write-a-cpp-station.md`: `toolkit/block.hpp`, `model.hpp`; the sample compiles? Not compiled here.
- [ ] `guides/stations/write-a-julia-station.md`: Same as Python.
- [ ] `guides/stations/write-a-python-station.md`: Template and old station guide; container facts from paperboat#580.
- [ ] `guides/write/add-and-wire-blocks.md`: Canvas gestures (kit `canvas/CanvasTools.tsx`), setting autocomplete keys.
- [ ] `guides/write/edit-station-objects.md`: `web/src/station/StationPage.tsx`.
- [ ] `guides/write/group-blocks.md`: `flow/Groups.tsx`, `flow/SelectionDialog.tsx`.
- [ ] `guides/write/index.md`: Category page.
- [ ] `guides/write/open-an-example.md`: Example names (`paperboat example list --app simplicial`, read 2026-12-23); read-only rules.
- [ ] `guides/write/save-a-subsystem.md`: `flow/MaskDialog.tsx`, `flow/subsystemFiles.tsx`.
- [ ] `guides/write/select-and-arrange.md`: Keys (`web/src/menus.ts`, `docs/export/keys.json`), `flow/SelectionDialog.tsx`.
- [ ] `guides/write/use-variables.md`: `web/src/Variables.tsx`.
- [ ] `guides/write/write-a-step-flow.md`: `engine/toolkit/src/step`. Walk it once.
- [ ] `index.md`: Category list and one line each. Not the start page any more.
- [ ] `reference/blocks.md`: Generated: built-ins from `paperboat-catalog`, optional toolkits parsed from their sources. Spot-check a few rows.
- [ ] `reference/commands.md`: `commands.toml`, `simplicial_engine.cpp`; ports.
- [ ] `reference/cpp-api.md`: `toolkit/include/paperboat/toolkit/*.hpp`.
- [ ] `reference/formats.md`: Flow and subsystem text moved from the old Flow files page; `.pbr` list.
- [ ] `reference/index.md`: Category page.
- [ ] `reference/interface.md`: All panel and dialog ids (`web/src/docs.ts`), view modes (`windowLayout.ts`). The F1 targets are here: try F1 in a few panels.
- [ ] `reference/messages.md`: Generated block, unchanged.
- [ ] `reference/python-julia-api.md`: From the old station guide, not re-checked against paperboat_runtime.
- [ ] `reference/run-settings.md`: `web/src/runSettings.ts`, `engine/core/src/run.cpp` limits.
- [ ] `reference/settings.md`: Generated block plus two hand tables.
- [ ] `reference/shortcuts.md`: Window keys are generated; canvas, scope and replay tables are written by hand.
- [ ] `reference/station-files.md`: `core` `load_manifest`, `descriptor.hpp`, `package_station.py`; C++ build/start rules.
- [ ] `release-notes.md`: GitHub link.
- [ ] `technical/architecture.md`: Moved text; new section on the pass on slots (`executor.hpp`, `graph.hpp`).
- [ ] `technical/development.md`: Moved text.
- [ ] `technical/index.md`: Category page.
- [ ] `technical/page-server.md`: Moved from Flow files.
- [ ] `technical/results-and-servers.md`: Moved text.
- [ ] `technical/station-modules.md`: Moved text.
- [ ] `technical/toolkit-plugins.md`: Moved text.
- [ ] `troubleshooting.md`: Each cause and fix.
- [ ] `tutorials/closed-loop-control.md`: Lamp `threshold`, tunable variables, paced speed. Walk it once; the described effect of kp and ki is from control theory, not from a run.
- [ ] `tutorials/index.md`: Two tutorials.
- [ ] `tutorials/python-tank-station.md`: Not run. Template files (`engine/tools/templates/python`), `ctx['dt']`, level tends to inflow/drain.
- [ ] `with-other-apps.md`: Julix limits (4096 values), Malachite embeds (their reference page).

## Could not confirm, and questions

- Station ports: `StationPicker` looks at 51301 to 51312, starts use 51301 to 51399. The docs say "from 51301 up".
- Docker Desktop on a Mac is untested (#580); the docs say so.
- Does a Python block instance start afresh each run? The tank tutorial assumes so.
- The old pages' toolkit registry, WebAssembly plugin and Python/Julia facts were carried over, not re-run.
- `reference/python-julia-api.md` was not checked against `paperboat_runtime` (it lives in the platform repo).
- The block reference parses optional toolkits from their main branches (control 0.3.0, optimization 0.2.3, opencv 0.2.2, meshop 0.1.1), not from released packages. There is no generator in the repo: should one be added?
- `origin/main` gained #688 after the branch was made (engine only, no page sends `flow.watch`): nothing documented.
- Should the block reference have one entry per block (Syntax, Inputs, Outputs, Example)? It is a catalogue here, as the task asked; the entries live on `/toolkits/`.

## Screenshot placeholders

| Name | Page | Shows |
| --- | --- | --- |
| `simplicial-getting-started-window` | `getting-started.md` | the whole Simplicial window in Navigator, on the Flow page. |
| `simplicial-getting-started-result` | `getting-started.md` | the Flow page with the finished loop and the Scope's two traces. |
| `simplicial-station-not-found` | `guides/organise/open-a-flow-on-its-station.md` | the notice for a station that was not found. |
| `simplicial-station-page` | `guides/organise/use-the-station-page.md` | the station page. |
| `simplicial-run-settings` | `guides/run/change-run-settings.md` | the Run settings dialog. |
| `simplicial-toolkits-window` | `guides/run/install-toolkits.md` | the Toolkits window. |
| `simplicial-run-replay-controls` | `guides/run/run-and-replay.md` | the run controls, open, after a run. |
| `simplicial-scope-cursors` | `guides/see-results/plot-with-the-scope.md` | a Scope with two traces and two cursors. |
| `simplicial-save-results` | `guides/see-results/save-results.md` | the Save results dialog. |
| `simplicial-board-arrange` | `guides/see-results/use-the-board.md` | the Board while arranging. |
| `simplicial-station-3d` | `guides/see-results/watch-the-station.md` | the Station panel in 3D. |
| `simplicial-edit-live` | `guides/share/edit-a-flow-together.md` | the Flow panel in live editing. |
| `simplicial-make-package` | `guides/share/make-a-package.md` | the Make a package dialog. |
| `simplicial-add-block-library` | `guides/write/add-and-wire-blocks.md` | the Block library dialog, with **All** chosen at the left. |
| `simplicial-station-object-properties` | `guides/write/edit-station-objects.md` | the Station panel in 3D with an object's properties open. |
| `simplicial-variables-card` | `guides/write/use-variables.md` | the Variables card with two variables, one opened. |
| `simplicial-tutorial-loop-board` | `tutorials/closed-loop-control.md` | the Board with a Graph, a Display and a Lamp, and the Variables card. |
| `simplicial-tutorial-tank` | `tutorials/python-tank-station.md` | the Flow page with the Number, Tank and Graph, and the plot. |

## Possible app bugs

- C++ template and `find_package` version (above).
- Find… and Export station… are greyed with "Not in v0.1 yet" (`web/src/menus.ts`); the Board's placeholder also says "not on the Board in v0.1 yet" (`web/src/board/Board.tsx`).
- "New blank flow" opens the station's starter, which on the Scratchpad holds Sine → Graph (`App.tsx` `fresh`, `engine/scratchpad/scratchpad.cpp`).
- Headers say Values blocks and Models are "removed at 1.0"; the code still runs them.
- Per-toolkit docs link to `user_manual.html#flow`, which no longer exists.
- Open issues a user can meet: #655 (two starts take one port), #618 (a run on the Scratchpad ends an open window's), #630 (Restore/Replace strips settings from 0.9.0 flows), #604 (no Delete or Trash in Files).

## Reader limitations

- A toctree cannot be hidden, so category pages show each task title twice.
- The site build opens `getting-started.html` for the guide on its own; the hub's `start` now agrees.

## Links not confirmed

- `pb:paperboat/...`, `pb:julix/...`, `pb:articula/...`, `pb:malachite/...`: checked against each repo's `docs/1.0.0` tree where it exists, not by the export. `paperboat/user/shortcuts`, `settings`, `commands` and `messages-launcher` are still on old paths there and may move; Malachite's reference blocks point at the same ones.
- `https://paperboatlab.org/toolkits/<name>/`: all 14 answered 200 on 2026-12-23.

## Meant for 1.0.0 but not on main

Open pull requests, not documented: #696 (version 0.12.3), #695, #683 and #682 (C++ and Python levels), #680 (peer marks), #678 (app.toml), #648 (start-up phases). Issues that may be 1.0.0: #456 (rename the C++ names; it would change `reference/cpp-api.md`), #229 (code generation), #462 (F1 opens a docs panel), #542 and #466 (results).
