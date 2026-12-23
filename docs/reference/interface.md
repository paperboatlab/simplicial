---
help: ["simplicial.page.start#station-page-at-start", "simplicial.panel.pages#page-rail", "simplicial.panel.station#station-panel", "simplicial.panel.flow#flow-panel", "simplicial.panel.board#board-panel", "simplicial.panel.variables#variables-card", "simplicial.panel.run-controls#run-controls", "simplicial.panel.example-banner#example-banner", "simplicial.panel.needs#subsystem-toolkit-notice", "simplicial.dialog.search#command-search", "simplicial.dialog.settings#settings-window", "simplicial.dialog.about#about-window", "simplicial.dialog.console#console", "simplicial.dialog.choose-station#choose-a-station", "simplicial.dialog.toolkits#toolkits-window", "simplicial.dialog.run-settings#run-settings-dialog", "simplicial.dialog.block-library#block-library", "simplicial.dialog.mask#subsystem-parameters", "simplicial.dialog.open#open-a-flow-or-a-station", "simplicial.dialog.open-from-hub#open-from-the-hub", "simplicial.dialog.save-to-hub#save-in-the-hub", "simplicial.dialog.open-subsystem#place-or-find-a-subsystem-file", "simplicial.dialog.find-station#find-the-station", "simplicial.dialog.open-folder#open-folder", "simplicial.dialog.open-file#open-a-local-file", "simplicial.dialog.choose-folder#choose-a-folder", "simplicial.dialog.copy-example#copy-the-example", "simplicial.dialog.example-offer#install-an-example-s-package", "simplicial.dialog.make-package#make-a-package", "simplicial.dialog.app-switcher#app-switcher", "simplicial.dialog.unsaved#save-changes", "simplicial.dialog.flow-station#flow-and-station-notice", "simplicial.dialog.review#review-changes-that-do-not-fit", "simplicial.dialog.server-gone#simplicial-stopped"]
---

# Interface

Every panel, page and dialog, in the order you meet them. {kbd}`F1` in Simplicial opens the section of the one that has the focus.

> [!note] Picture: simplicial-interface-block-card
> **Shows:** the card of a block, floating beside its plate.
> **State:** `motor-speed.psf`; the PID double clicked, so that its card floats; the pointer nowhere.
> **Labels:** 1 what the block is for, 2 a setting with its unit, 3 unfold, 4 the note
> **Crop:** the PID and its card.
> **Alt:** A small PID block and beside it a card with its settings.
> **Caption:** A double click opens the card of a block.

## Station page at start

The page you see with no flow open. It names the station, or the **Scratchpad** when no station is used, and lists its flows.

Where to find it: it opens with Simplicial, and {menu}`File > Close file` returns to it.

| Part | What it does |
| --- | --- |
| Name, version and path | which station this window is on, and where its package is |
| **Choose a station…** | switches station |
| **Open .pst…** | opens a station package |
| **New blank flow** ({kbd}`Ctrl N`) | starts a flow from the station's starting flow |
| Blocks and signals | what the station provides |
| **Flows on** the station | saved flows that use it, newest first; **Open** marks the one open elsewhere |
| **Import a flow…** | in a hub: brings in a `.psf` file from your computer |
| **Open folder…**, **Open file…**, **Connect to a hub…** | open somewhere to work |
| **Folders**, **Hubs**, **Files** | what you opened last; with nothing yet, *Nothing opened yet: what you open shows here.* |

## Page rail

The rail at the left with the three pages: **Station** ({kbd}`Alt 1`), **Flow** ({kbd}`Alt 2`) and **Board** ({kbd}`Alt 3`). The Board shows *live* while a run is going. Station is greyed when the window has no station. In a narrow window the rail is a bar at the bottom.

## Station panel

The station's objects, in 3D or as a graph.

| Control | What it does |
| --- | --- |
| **3D** / **Graph** | how the objects are shown |
| **Grid** | shows or hides the floor grid, in 3D |
| Object properties | click an object; a dot marks a value the flow changed, and pressing it puts the station's back |

A station with no objects shows *No station objects: this station draws its scene from code*. See [[guides/write/edit-station-objects|Edit station objects]].

## Flow panel

The canvas with the blocks and wires.

| Control | What it does |
| --- | --- |
| **Add block** | opens the Block library |
| **Arrange** | lays the blocks out from left to right along their wires |
| **Edit live** | opens the flow for editing with others; see [[guides/share/edit-a-flow-together\|Edit a flow together]] |
| Canvas tools | **Gestures** (`?`), zoom out, zoom in, fit to view |
| Minimap | a small map of the whole flow; on or off in [[reference/settings\|Settings]] |

The panel's head names the flow file. A dot after the name means there are changes not saved.

## Board panel

Instruments and controls of a run. A monitor block on the Flow puts its instrument here, and a run fills it. See [[guides/see-results/use-the-board|Use the Board]].

## Variables card

The values that blocks and objects share. The same card serves the Station and the Flow.

Where to find it: {kbd}`Ctrl Alt B`. See [[guides/write/use-variables|Use variables]].

| Field | Values | Meaning |
| --- | --- | --- |
| name | a name not yet used | what settings refer to |
| type | number, boolean, matrix, enum and others | the kind of value |
| Value or formula | a value, or a formula such as `kp / 5` | number and boolean only for formulas |
| options | a list | the choices of an enum |
| unit | text such as `m` | number only |
| tunable | on or off | it can change during a run |

**From Julix** lists the variables of a running Julix session, read-only.

## Run controls

The control at the top of the window that starts, stops and replays runs.

Where to find it: always in the window; {kbd}`Ctrl .` opens it.

| Part | What it does |
| --- | --- |
| **Run** / stop | {kbd}`Ctrl R` runs, {kbd}`Esc` cancels |
| Run line | progress; after a run, the replay slider |
| Speed | the speed of a run, or of the replay |
| Solver and clock step | opens Run settings |
| **Start station** | shown while a station waits for you to start it |
| **More** | run length, **Run until cancelled**, speed, loop the replay, Run settings…, Save results… |

See [[guides/run/run-and-replay|Run and replay]].

## Example banner

The line at the top of a window that shows an example. An example is read-only. Run it as it is, or press **copy it to** *folder* to make a copy that is yours. See [[guides/write/open-an-example|Open an example]].

## Subsystem toolkit notice

A notice for a subsystem file that needs toolkits you do not have, or other versions of them. It lists each toolkit, with a key to install the one asked for. **Details** puts what the install said in the Console. See [[guides/write/save-a-subsystem|Save and reuse a subsystem]].

## Command search

Finds commands, blocks, variables, stations and examples by name.

Where to find it: {kbd}`Ctrl K`, or {menu}`View > Command search…`.

## Settings window

Where to find it: {menu}`File > Settings…` ({kbd}`Ctrl ,`). Pages: **General**, **Simplicial**, **Hub** (in a hub) and **Shortcuts**. A change applies at once. See [[reference/settings|Settings]].

## About window

Where to find it: {menu}`Help > About Simplicial`. It shows the version and the versions under it, **Copy version info**, **Check for updates**, the source and every library used, with its licence.

## Console

What the station and the app logged: what each block runs at, warnings and errors. Clicking a line that names a block shows that block.

Where to find it: {kbd}`` Ctrl ` ``, or {menu}`View > Console`.

## Choose a station

Picks the station this window works on.

Where to find it: {menu}`Run > Choose a station…`, or **Choose a station…** on the start page.

The list holds the stations of this hub, or the stations on this machine and the ones you used. **Station address** takes a port, `host:port` or a `ws://` address. **Open .pst…** opens a station package.

## Toolkits window

Installs and removes optional toolkits in the engine that serves the station.

Where to find it: {menu}`Run > Toolkits…`, or **Toolkits…** in Settings. See [[guides/run/install-toolkits|Install a toolkit]].

Installed toolkits have an update key when a newer release is out, and a remove key, unless the station needs the toolkit. The registry lists the toolkits you can add. **Restart station** loads the new blocks.

## Run settings dialog

How the next run goes: time, output and solver.

Where to find it: {menu}`Run > Run settings…`, or the solver chip in the run controls. Every option is in [[reference/run-settings|Run settings]].

## Block library

Every block the station offers, as cards under its toolkit.

Where to find it: **Add block** on the Flow. `/` or a double click on the canvas opens a short search instead.

| Part | What it does |
| --- | --- |
| Toolkit list | **All**, **Built in**, the station's own blocks, then installed toolkits |
| Search | looks in names, descriptions, ports and settings |
| Card | name, kind, what it does, inputs → outputs |
| **Subsystems** | subsystem files that packages hold |
| **Not installed** | toolkits you can add, with their blocks |

Arrows choose a card. {kbd}`Enter` or a click adds it. You can drag a card onto the canvas: on a wire it fits, it goes into the wire. {kbd}`Esc` closes.

## Subsystem parameters

The parameters of a subsystem, its mask.

Where to find it: select a group, then the key for its parameters. A table holds **Name**, **Label**, **Default**, **Unit**, **Min**, **Max** and **Heading**. **Save as .pss** writes the subsystem as a file. See [[guides/write/save-a-subsystem|Save and reuse a subsystem]].

## Open a flow or a station

Asks what to open outside a hub: a local file, or a hub to connect to. Where to find it: {menu}`File > Open file…` ({kbd}`Ctrl O`).

## Open from the hub

The file picker of a hub. **By station** shows each station package with its flows under it, and **No station** holds the rest. **Folders** shows the hub's tree. Where to find it: {menu}`File > Open file…` in a hub.

## Save in the hub

Asks where in the hub to write a flow. It also serves **Import a flow…**. Where to find it: {menu}`File > Save as…` ({kbd}`Ctrl Shift S`) in a hub.

## Place or find a subsystem file

Picks a `.pss` file, to place it on the Flow or to find one a flow links to. Where to find it: {menu}`Edit > Place a subsystem file…`.

## Find the station

Picks the `.pst` of a flow whose station was not found. A package with another name asks before it is used. See [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]].

## Open folder

Takes the path of a folder to work in, in a browser. A Paperboat window uses your system's dialog. Where to find it: {menu}`File > Open folder…` ({kbd}`Ctrl Shift O`).

## Open a local file

Takes the path of a flow or station on this computer, in a browser. A Paperboat window uses your system's dialog.

## Choose a folder

Takes the path of a folder that a command needs, for example where to make a package.

## Copy the example

Takes the folder to copy an example into. It opens when the window has no folder of its own. The copy opens in a new window.

## Install an example's package

Opens for an example whose package is not installed. It says what the package adds. **Install and open** installs it and opens the example.

## Make a package

Builds a package from subsystem files you chose in **Show files**. See [[guides/share/make-a-package|Make a package]].

## App switcher

The apps running on this folder or hub, and recent files. Where to find it: {kbd}`Alt A`.

## Save changes

Asks before a flow with changes not saved is closed or replaced: **Save**, **Don't save** or **Cancel**. An empty untitled flow asks nothing.

## Flow and station notice

Shown when a flow and a station do not match as expected, for example another station name or a moved file. Its keys offer the ways on. See [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]].

## Review changes that do not fit

Lists the changes a flow holds that no longer fit its station, such as a variable that is gone. Each can be kept in the file, unused, or removed. Keys: **Keep**, **Remove**, **Cancel**.

## Simplicial stopped

The window says **Simplicial stopped** when its server or its station's server is gone, or another session took its place. Keys: **Reload** and **Close window**. See [[troubleshooting|Troubleshooting]].

## View modes

| Mode | What shows |
| --- | --- |
| **Navigator** | one page at a time |
| **Commander** | Station and Flow side by side, the Board under them; {kbd}`Ctrl J` shows or hides the Board |
| **Lookout** | the Board fills the window, with Station and Flow at its sides |

Where to find it: the view switch, the **View** menu, or {kbd}`Alt M` for the next mode. **Focus mode** ({kbd}`Ctrl Shift F`) folds every drawer, and the same key opens them again.

## Narrow windows

The pages keep at least 360 px: side panels that would squeeze them fold to slim bars, the last opened kept longest. Below 860 px the page rail moves to the bottom. The top bar folds step by step. The least width is 560 px.

## See also

- [[reference/shortcuts|Keyboard shortcuts]]
- [[reference/commands|Commands]]
- [[getting-started|Getting started]]
