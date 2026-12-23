# Docs 1.0.0: review

Branch `docs/1.0.0`. Remove this file before merging. 71 pages, 18 screenshot placeholders. Docs check with all five guides: 0 errors, 0 warnings. Help ids: 125 of 125 (non-kit) resolve, all on a section.

**Nothing here was tried in a window.** Facts come from the code. What could be run from the command line was run; see the next section.

## What needs you

1. Walk **Getting started** and the two **tutorials** in the window: the clicks, keys and names. Their numbers were checked headless.
2. At the merge, change the old addresses listed below.
3. When 1.0.0 is cut, make the SDK version changes listed below.
4. Should the block reference have one entry per block (Syntax, Inputs, Outputs, Example)? It is a catalogue here, as the task asked; the entries live on `/toolkits/`.
5. The block reference is written from the toolkits' sources, and this repo has no generator for it. Should one be added?

## Tried from the command line

With the installed Simplicial 0.12.2, a scratch `PAPERBOAT_HOME` and no app installed:

- `simplicial new` for C++, Python and Julia writes the files listed. The Python and Julia stations pass the full `check`; the C++ one passes `check --fast` and builds against the installed SDK.
- The C++ sample (`Scale`, `Tank` and the program from the C++ API page) compiles and runs.
- The tank tutorial's code and `[graph]` run with `host --run`: the level ends at 1.84.
- The control loop of Getting started and of the tuning tutorial, written as a `.psf`, runs: the set value steps at 1 s; `kp` 12 overshoots more (1.36) than `kp` 4 (1.23); `ki` 0.5 settles more slowly; the output passes 0.95.

## Must change when 1.0.0 is cut

A 1.x SDK refuses a station that asks for 0.x, on purpose (`engine/tests/sdk_version_test.cmake`). These still ask for `0.1`:

- `find_package(Paperboat 0.1 CONFIG REQUIRED)`: `engine/tools/templates/cpp/CMakeLists.txt.in:13`; `engine/bench/stations/{Blocks,MotorMSD,MotorMSDLumped,MotorMSDPID,Parity}/CMakeLists.txt:24`; `engine/tests/sdk-station/CMakeLists.txt:14`; `engine/tests/deprecation-station/CMakeLists.txt:9`; Articula `server/src/generate.cpp:3299`.
- `engine = ">=0.1"` in `station.toml` needs no change for the loader: nothing enforces it (`check` only reports it, `package_station.py` copies it into `PACKAGE.json`), and 1.0 satisfies it. It is in the three templates, the bench stations and Articula `generate.cpp:3419` and `server/tests/generate_test.cpp:445`, if you want it to read `>=1.0`.

The error and the fix are in Troubleshooting, reproduced with a copy of the SDK marked 1.0.0. It shows for native builds only: a module build does not read the station's `CMakeLists.txt`. "Export again from Articula" works once Articula writes `1.0`.

## Old addresses to change at the merge

Site base: `https://paperboatlab.org/apps/simplicial/`. The base address itself stays. None of these was changed.

| File and line | Old | New |
| --- | --- | --- |
| `README.md:24` | `getting_started.html` | `getting-started.html` |
| `README.md:55` | `technical_manual.html` | `technical/index.html` |
| `README.md:56` | `stations.html` | `guides/stations/index.html` |
| `engine/README.md:9` | `technical_manual.html` | `technical/index.html` |
| `engine/README.md:10` | `stations.html` | `guides/stations/index.html` |
| `engine/toolkit/README.md:9` | `../../docs/technical_manual.md` | `../../docs/technical/index.md` |
| `engine/toolkit/README.md:10` | `stations.html`, `../../docs/stations.md` | `guides/stations/index.html`, `../../docs/guides/stations/index.md` |
| `engine/toolkit/src/base/docs/index.rst:36` | `stations.html#the-definition` | `reference/cpp-api.html#blockdef` |
| `engine/toolkit/src/math/docs/index.rst:5` | `stations.html#the-definition` | `reference/cpp-api.html#blockdef` |
| `engine/toolkit/src/list/docs/index.rst:17` | `stations.html#the-definition` | `reference/cpp-api.html#blockdef` |
| `engine/toolkit/src/board/docs/index.rst:5` | `user_manual.html#run` | `guides/see-results/use-the-board.html` |
| `engine/toolkit/src/group/docs/index.rst:9` | `user_manual.html#flow` | `guides/write/group-blocks.html` |
| `engine/toolkit/src/step/docs/index.rst:8` | `user_manual.html#flow` | `guides/write/write-a-step-flow.html` |
| `ARCHITECTURE.md:4` | `docs/technical_manual.md` | `docs/technical/index.md` |
| `ARCHITECTURE.md:74` | `docs/technical_manual.md` | `docs/technical/results-and-servers.md` ("The page server's routes") |
| `ARCHITECTURE.md:192` | `docs/stations.md` | `docs/reference/station-files.md` |
| `ARCHITECTURE.md:200` | `docs/flow_files.md` | `docs/reference/formats.md` |
| `scripts/docs-offline.ts:169` | `getting_started.html` | `getting-started.html` |
| `scripts/docs-offline.ts:199` | `flow_files.html` | `reference/formats.html` |
| `scripts/docs-offline.ts:202-204` | `technical_manual.html`, `#results-files` | `technical/architecture.html`, whose "Results files" link goes to `technical/results-and-servers.html` |
| `scripts/docs-offline.ts:209` | `user_manual.html#flow` | `reference/interface.html#flow-panel` |
| `engine/tools/templates/python/station.py.in:3`, `julia/station.jl.in:3` | `docs/stations.md` | `https://paperboatlab.org/apps/simplicial/reference/python-julia-api.html` (the file lands in the user's folder) |
| `engine/tools/templates/cpp/domain/blocks.hpp.in:2`, `engine/core/include/paperboat/sdk.hpp:5` | `docs/api (C++ API)` | `.../reference/cpp-api.html` |
| `engine/core/include/paperboat/core/remote.hpp:27` | `docs/stations.md` | `docs/reference/python-julia-api.md` |
| `engine/core/src/main.cpp:271` | `docs/stations.md` | `docs/reference/commands.md` (the note on what a library prints at load was left out: drop the pointer) |
| `engine/bench/README.md:49`, `engine/bench/numbers/motor_msd_lumped.cpp:1`, `motor_msdpid.cpp:1` | `docs/stations.md` | `docs/technical/station-modules.md` |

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

- [ ] `concepts/blocks-ports-and-values.md`: Read only.
- [ ] `concepts/flows-and-stations.md`: Read only.
- [ ] `concepts/index.md`: Read only.
- [ ] `concepts/runs-and-results.md`: Read only.
- [ ] `concepts/sample-times-and-solvers.md`: Read only.
- [ ] `concepts/trust-and-starting-stations.md`: Read only.
- [ ] `getting-started.md`: Try: the whole task in the window, then "Try a change".
- [ ] `guides/organise/index.md`: Read only.
- [ ] `guides/organise/open-a-flow-on-its-station.md`: Try: open a flow whose station is missing.
- [ ] `guides/organise/open-and-save.md`: Try: New, Open, Save, Save as, and Show files.
- [ ] `guides/organise/use-the-station-page.md`: Try: the Station page on an example with objects.
- [ ] `guides/organise/work-in-a-hub.md`: Try: open a hub and save into it.
- [ ] `guides/run/change-run-settings.md`: Try: change length and speed in the dialog and run.
- [ ] `guides/run/index.md`: Read only.
- [ ] `guides/run/install-toolkits.md`: Try: add and remove one toolkit from Run > Toolkits.
- [ ] `guides/run/run-and-replay.md`: Try: the run controls and the replay keys.
- [ ] `guides/run/run-from-the-command-line.md`: Try: run a flow saved by the window, with --results.
- [ ] `guides/see-results/index.md`: Read only.
- [ ] `guides/see-results/plot-with-the-scope.md`: Try: cursors, span, export.
- [ ] `guides/see-results/record-and-play-signals.md`: Try: record a signal and play it back.
- [ ] `guides/see-results/save-results.md`: Try: Run > Save results.
- [ ] `guides/see-results/use-the-board.md`: Try: arrange instruments on the Board.
- [ ] `guides/see-results/watch-the-station.md`: Try: the 3D view on an example.
- [ ] `guides/share/edit-a-flow-together.md`: Try: two people editing one flow.
- [ ] `guides/share/index.md`: Read only.
- [ ] `guides/share/make-a-package.md`: Try: package one .pss file.
- [ ] `guides/share/pack-a-station.md`: Try: pack a new station.
- [ ] `guides/share/take-a-screenshot.md`: Try: the screenshot tool.
- [ ] `guides/share/work-in-a-shared-hub.md`: Try: with a second person.
- [ ] `guides/stations/check-a-station.md`: Try: check on a C++ station (Python and Julia were run).
- [ ] `guides/stations/create-a-station.md`: Try: run a new station and open it in the window.
- [ ] `guides/stations/index.md`: Read only.
- [ ] `guides/stations/make-a-station-from-modelica.md`: Try: export a model from Articula and open it.
- [ ] `guides/stations/write-a-cpp-station.md`: Try: paperboat run on the module build (only the native build was run).
- [ ] `guides/stations/write-a-julia-station.md`: Try: add a block of your own and run.
- [ ] `guides/stations/write-a-python-station.md`: Try: change a block and restart the station.
- [ ] `guides/write/add-and-wire-blocks.md`: Try: the canvas gestures.
- [ ] `guides/write/edit-station-objects.md`: Try: add an object and edit its properties.
- [ ] `guides/write/group-blocks.md`: Try: group, rename and open a group.
- [ ] `guides/write/index.md`: Read only.
- [ ] `guides/write/open-an-example.md`: Try: open an example and save a copy.
- [ ] `guides/write/save-a-subsystem.md`: Try: save a subsystem and add it to another flow.
- [ ] `guides/write/select-and-arrange.md`: Try: the selection and arrange keys.
- [ ] `guides/write/use-variables.md`: Try: a variable, a formula, a tunable change during a run.
- [ ] `guides/write/write-a-step-flow.md`: Try: build and run a two-step flow.
- [ ] `index.md`: Read only.
- [ ] `reference/blocks.md`: Read only.
- [ ] `reference/commands.md`: Read only.
- [ ] `reference/cpp-api.md`: Read only.
- [ ] `reference/formats.md`: Read only.
- [ ] `reference/index.md`: Read only.
- [ ] `reference/interface.md`: Try: F1 in a few panels.
- [ ] `reference/messages.md`: Read only.
- [ ] `reference/python-julia-api.md`: Read only.
- [ ] `reference/run-settings.md`: Read only.
- [ ] `reference/settings.md`: Read only.
- [ ] `reference/shortcuts.md`: Read only.
- [ ] `reference/station-files.md`: Read only.
- [ ] `release-notes.md`: Read only.
- [ ] `technical/architecture.md`: Read only.
- [ ] `technical/development.md`: Read only.
- [ ] `technical/index.md`: Read only.
- [ ] `technical/page-server.md`: Read only.
- [ ] `technical/results-and-servers.md`: Read only.
- [ ] `technical/station-modules.md`: Read only.
- [ ] `technical/toolkit-plugins.md`: Read only.
- [ ] `troubleshooting.md`: Read only.
- [ ] `tutorials/closed-loop-control.md`: Try: the whole tutorial, above all tuning while it runs.
- [ ] `tutorials/index.md`: Read only.
- [ ] `tutorials/python-tank-station.md`: Try: paperboat run tank and the steps in the window.
- [ ] `with-other-apps.md`: Read only.


## Could not confirm

- Docker Desktop on a Mac is untested (#580); the docs say so.
- Nothing was run on macOS, and no C++ station was built as a module (a heavy build).

## Screenshot placeholders

| Name | Page | Shows |
| --- | --- | --- |
| `simplicial-getting-started-window` | `getting-started.md` | the whole Simplicial window in Navigator, on the Flow page. |
| `simplicial-getting-started-result` | `getting-started.md` | the Flow page with the finished loop and the Scope's two traces. |
| `simplicial-open-a-flow-on-its-station-not-found` | `guides/organise/open-a-flow-on-its-station.md` | the notice for a station that was not found. |
| `simplicial-use-the-station-page-page` | `guides/organise/use-the-station-page.md` | the station page. |
| `simplicial-change-run-settings-dialog` | `guides/run/change-run-settings.md` | the Run settings dialog. |
| `simplicial-install-toolkits-window` | `guides/run/install-toolkits.md` | the Toolkits window. |
| `simplicial-run-and-replay-controls` | `guides/run/run-and-replay.md` | the run controls, open, after a run. |
| `simplicial-plot-with-the-scope-cursors` | `guides/see-results/plot-with-the-scope.md` | a Scope with two traces and two cursors. |
| `simplicial-save-results` | `guides/see-results/save-results.md` | the Save results dialog. |
| `simplicial-use-the-board-arrange` | `guides/see-results/use-the-board.md` | the Board while arranging. |
| `simplicial-watch-the-station-3d` | `guides/see-results/watch-the-station.md` | the Station panel in 3D. |
| `simplicial-edit-a-flow-together-live` | `guides/share/edit-a-flow-together.md` | the Flow panel in live editing. |
| `simplicial-make-a-package-dialog` | `guides/share/make-a-package.md` | the Make a package dialog. |
| `simplicial-add-and-wire-blocks-library` | `guides/write/add-and-wire-blocks.md` | the Block library dialog, with **All** chosen at the left. |
| `simplicial-edit-station-objects-properties` | `guides/write/edit-station-objects.md` | the Station panel in 3D with an object's properties open. |
| `simplicial-use-variables-card` | `guides/write/use-variables.md` | the Variables card with two variables, one opened. |
| `simplicial-closed-loop-control-board` | `tutorials/closed-loop-control.md` | the Board with a Graph, a Display and a Lamp, and the Variables card. |
| `simplicial-python-tank-station-flow` | `tutorials/python-tank-station.md` | the Flow page with the Number, Tank and Graph, and the plot. |

## Possible app bugs

- Find… and Export station… are greyed with "Not in v0.1 yet" (`web/src/menus.ts`); the Board's placeholder also says "not on the Board in v0.1 yet" (`web/src/board/Board.tsx`).
- "New blank flow" opens the station's starter, which on the Scratchpad holds Sine → Graph (`App.tsx` `fresh`, `engine/scratchpad/scratchpad.cpp`).
- Headers say Values blocks and Models are "removed at 1.0"; the code still runs them.
- The station picker looks only at ports 51301–51312 (`web/src/stations.ts:11`); starts use up to 51399.
- A hand-written `.psf` that gives a text setting a list (`"num": [1]`) fails with `invalid graph: [json.exception.type_error.302] type must be string, but is array`, naming no block.
- Python and Julia templates and `remote.hpp` point at files that are not in a user's folder (see the addresses above).
- The optimization toolkit's main branch solves `nlp` with NLopt; its release (0.2.3) uses Ipopt. The docs describe the release. If a new release is out by 1.0.0, change the `nlp` row in Blocks and the line in Install a toolkit.
- Open issues a user can meet: #655 (two starts take one port), #618 (a run on the Scratchpad ends an open window's), #630 (Restore/Replace strips settings from 0.9.0 flows), #604 (no Delete or Trash in Files).

## Links

Checked with all five guides' `docs/1.0.0` exported together and `--guides` given: every `pb:` link written in a page, with its heading, resolves. The shared line that a `reference` block draws still links old Paperboat pages (below). `https://paperboatlab.org/toolkits/<name>/`: all 14 answered 200 on 2026-12-23.

## Meant for 1.0.0 but not on main

Open pull requests, not documented: #698 (a shared hub says a station folder is the host's alone), #697 (CI), #696 (version 0.12.3), #683 and #682 (C++ and Python levels), #680 (peer marks), #678 (app.toml), #648 (start-up phases). Issues that may be 1.0.0: #456 (rename the C++ names; it would change `reference/cpp-api.md`), #229 (code generation), #462 (F1 opens a docs panel), #542 and #466 (results).

## Cross-check of the five guides

Changed:

- Six broken links to Paperboat's old pages now point at its 1.0.0 pages.
- `guides/share/take-a-screenshot`: {kbd}`Alt S` removed; the screenshot commands have no key (`docs/export/commands.json`).
- `reference/shortcuts`: {kbd}`Ctrl J`, the Board drawer of the Commander view (`web/src/menus.ts`), which Paperboat's page leaves to this guide.
- `reference/settings`: the table of shared settings is now a link to Paperboat's.
- `guides/share/make-a-package`: the dialog's shared defaults moved to Paperboat's Make a package page.
- `guides/share/work-in-a-shared-hub`: guests forward the share's port over SSH.
- `with-other-apps`: Julix's variables also go when its session restarts.
- Category pages: descriptions are the contents list's labels, so titles no longer show twice. 15 screenshot placeholders renamed to `simplicial-<page>-<what>`.

**App bug (Malachite's reader, `shared/reader/reference.ts`), affects the four app guides:** the line a `reference` block writes about shared entries links `user/shortcuts`, `user/commands`, `user/settings` and `user/messages-launcher` in the Paperboat guide. At 1.0.0 those pages are `reference/...`, so 16 links (four in each app guide) lead nowhere on the site. The export's `--check` does not report them. No docs change can fix it without stand-in pages at the old addresses.

To check by hand:

- [ ] `reference/shortcuts`: {kbd}`Ctrl J` in the Commander view.

## Since the cross-check: main merged (ded2ce7)

No page changed.

- #688: the engine keeps a shared run for a late or slow watcher, and keeps a flow's last run (`protocol/README.md`, Watching runs). The page does not send `flow.watch` yet (nothing in `web/src` does), so a user sees none of it. When it does, `guides/share/work-in-a-shared-hub` should say that others see a run, may stop it, and see the last run when they open the flow.
- #695: a test only.
- `paperboat share --run-code` (paperboat #800) now sets `PAPERBOAT_SHARE_RUN_CODE=1` for this app's server. Nothing here reads it, and no open pull request does, so the docs do not say it decides anything in Simplicial.
