---
help: ["simplicial.page.start#start", "simplicial.panel.pages#pages", "simplicial.panel.station#station", "simplicial.panel.flow#flow", "simplicial.panel.board#board", "simplicial.panel.variables#variables", "simplicial.panel.run-controls#run-controls", "simplicial.panel.example-banner#example-banner", "simplicial.panel.needs#what-a-subsystem-needs", "simplicial.dialog.search#search-ctrl-k", "simplicial.dialog.settings#settings", "simplicial.dialog.about#about-simplicial", "simplicial.dialog.console#console", "simplicial.dialog.choose-station#choose-a-station", "simplicial.dialog.toolkits#toolkits", "simplicial.dialog.run-settings#run-settings", "simplicial.dialog.upload#upload-to-a-board", "simplicial.dialog.block-library#block-library", "simplicial.dialog.mask#parameters-of-a-subsystem", "simplicial.dialog.tune#tune-a-pid", "simplicial.dialog.open#open-a-flow-or-a-station", "simplicial.dialog.open-from-hub#open-from-a-hub", "simplicial.dialog.save-to-hub#save-in-a-hub", "simplicial.dialog.open-subsystem#place-a-subsystem-file", "simplicial.dialog.find-station#find-the-station", "simplicial.dialog.open-folder#type-a-path", "simplicial.dialog.open-file#type-a-path", "simplicial.dialog.choose-folder#type-a-path", "simplicial.dialog.copy-example#copy-an-example", "simplicial.dialog.example-offer#install-an-example", "simplicial.dialog.make-package#make-a-package", "simplicial.dialog.app-switcher#switch-app", "simplicial.dialog.unsaved#save-changes", "simplicial.dialog.flow-station#a-flow-and-its-station", "simplicial.dialog.review#changes-that-dont-fit", "simplicial.dialog.server-gone#simplicial-stopped"]
---

# Interface

The window of Simplicial, part by part, and then its dialogs. {kbd}`F1` opens the section for the panel or the dialog you are in, in a window over your work: [Help](#help-f1) says more.

Much of the window is the same in every Paperboat app. The [Paperboat guide](pb:paperboat/reference/interface) describes those parts in full. Here they are short, with what Simplicial adds.

![The Simplicial window with a cart-pole in 3D, its flow beside it, two plots below, and numbers at the parts.](../shots/simplicial-interface-window-light.webp)

*The window in the view **Commander**.*

At the top lies [the bar](#the-bar) with the parts 1 to 6. Below it are the [Station](#station) (7), the [Flow](#flow) (8) and the [Board](#board) (9), at the right the [Variables](#variables) (10), and at the foot the [run controls](#run-controls) (11).

## The bar

The strip at the top of the window.

| Part | What it does |
| --- | --- |
| **File**, **Edit**, **View**, **Run**, **Help** (1) | The menus. [[reference/commands\|Commands]] lists every entry. A grey one says why you can't use it now |
| The sign of the folder or hub | For a folder, a menu to open another one or to close it. For a hub, the list of your hubs |
| The name of the folder or hub (2) | Shows its [files](#show-files), as {kbd}`Ctrl Shift E` does |
| **Navigator**, **Commander**, **Lookout** (3) | The three [views](#views) |
| Discs with letters | In a [[guides/share/work-in-a-shared-hub\|shared hub]], the people who are in it. A click lists them with the flow that each has open, and says since when somebody is disconnected. Click one to open the same flow |
| **Console** (4) | Shows and hides the [Console](#console). A red number counts its errors |
| **Notifications** (5) | What happened, the newest first, with the keys that each message had. A red dot means that something failed |
| **Panels** (6) | Shows and hides the panels of the view |

A window that is too narrow for all of this folds the menus into one key and shows the views as pictures.

## Views

A view says which panels you see. Choose one in the bar or in the **View** menu, or press {kbd}`Alt M` for the next one.

| View | What you see |
| --- | --- |
| **Navigator** | One page at a time: the Station, the Flow or the Board |
| **Commander** | The Station and the Flow side by side, with the Board under them. {kbd}`Ctrl J` hides and shows the Board |
| **Lookout** | The Board in the middle, with the Station and the Flow at its sides |

A station without a Station page, such as the scratchpad, leaves its place to the others. {kbd}`Ctrl Shift F` is the *focus mode*: it hides all panels at the sides and brings them back.

In a small window, panels at the sides fold to bars, the one you opened last stays longest, and in Navigator the pages move to the foot.

## Pages

The three keys at the left edge in **Navigator**: **Station** ({kbd}`Alt 1`), **Flow** ({kbd}`Alt 2`) and **Board** ({kbd}`Alt 3`). A dot on **Board** says that a flow runs. **Station** is grey when the station has no page of its own.

## Start

The page you see while no flow is open, and the one a new window starts with. It describes the [[concepts/flows-and-stations|station]] of the window and lists what you can open. {menu}`File > Close file` brings you here.

![A page with the name cart-pole, its block and signals at the left, and a list of two flows at the right.](../shots/simplicial-use-the-station-page-page-light.webp)

*The station page of a cart-pole: what it brings (4), and the flows made on it (5).*

| Part | What it does |
| --- | --- |
| The name at the top (1) | The station, its version, and the package it came from |
| **Choose a station…** (2) | Goes to another station: [Choose a station](#choose-a-station) |
| **Open .pst…** | Opens a station from its file |
| **New flow** (3), {kbd}`Ctrl N` | Makes a flow from the starting flow of the station |
| **Blocks**, **Signals** (4) | What the station adds to the built-in blocks. The scratchpad shows its **Toolkits** |
| **Open folder…**, **Open file…**, **Connect to a hub…** | Opens another place to work in |
| **Flows on** the station (5) | The flows of the folder or hub that were made on it, the newest first. **Open** marks the one that this window has open |
| **Import a flow…** | Copies a flow from your computer into the hub. The key is there in a hub |
| **Folders**, **Hubs**, **Files** (6) | What you opened last, in any Paperboat app |

Task: [[guides/organise/use-the-station-page|Use the station page]].

## Station

The machine that the flow works on, in 3D or as a graph of its objects.

![A cart with a pole on a rail in a 3D scene, and the run controls with the replay at 1.6 s.](../shots/simplicial-watch-the-station-3d-light.webp)

*The cart at 1.6 s of the run (5), farthest from the middle of its rail.*

| Part | What it does |
| --- | --- |
| **3D**, **Graph** (1) | The scene, or a card for each object with wires between the ones that are joined |
| **Grid** (2) | Shows and hides the grid on the floor |
| The scene | Drag to turn it, turn the wheel to come closer. The cube in the corner (3) looks at it from one side, and the house under the cube (4) goes back to the first view. A box of thin lines stands for a part whose file can't be read |
| An object, after a click | Shows its properties. A dot marks a value that the flow has changed; click the dot to take the station's value again. The name of a variable in a property works as on [the card of a block](#the-card-of-a-block) |
| **Show**, under the properties | Goes to the block of the object on the Flow |

What you change on the Station page can't be undone. {menu}`Edit > Undo` and {kbd}`Ctrl Z` take back changes on the Flow only, and wait until the Flow is in view.

A station can also draw its scene in its own code, without objects. The Graph then says *No station objects: this station draws its scene from code*. When there is no scene either, it says *This station has no objects*. Tasks: [[guides/see-results/watch-the-station|Watch the station]], [[guides/write/edit-station-objects|Change the station's objects]], [[guides/stations/draw-a-cad-part|Draw a CAD part]].

## Flow

The canvas with the blocks and wires. Its head has the name of the file, with a dot while something isn't saved, and the number of blocks and wires.

| Part | What it does |
| --- | --- |
| **Edit live** | Opens the flow for [[guides/share/edit-a-flow-together\|editing together]]. Then the key says how it goes, for example **Live · saved**. While you share a hub, a saved flow of the hub joins by itself |
| **Arrange** | Lines the blocks up along their wires, from left to right. A loop keeps its main path on one line, with the way back under it |
| **Add block** | Opens the [Block library](#block-library) |
| **Flow › …** at the top left | Inside a [[guides/write/group-blocks\|subsystem or a story]]: the way back out. Click a name to go there; the last one is a field that renames the group |
| **?** at the bottom left | Lists what the mouse and the keys do on the canvas |
| **−**, **+**, fit | Zoom out, zoom in, show the whole flow |
| The small map | The whole flow in the corner, in Navigator. Drag in it to move the view. The [[reference/settings\|Settings]] can hide it |

A plate appears above the blocks and groups that you pick. It has **Comment**, **Group** and **Delete**, and over a single PID also **Tune**, which opens [Tune a PID](#tune-a-pid). [[guides/write/select-and-arrange|Select and arrange blocks]] describes the others.

### The card of a block

Most blocks are small plates with a picture. A double-click opens the card of the block over the plate. {kbd}`Esc` closes it, and so does a click beside it.

Two blocks say more on the canvas itself. A [[reference/blocks/board/display|Display]] shows its last value on the plate, or the value of the moment that you replay. A [[reference/blocks/base/comment|Note]] is its text and has no card: double-click it to write.

![The card of a PID with its params, two of them with the name of a variable, and the keys unfold and tune in its head.](../shots/simplicial-interface-block-card-light.webp)

*The card of a PID. Its `kp` takes the value of a variable (5).*

| Part | What it does |
| --- | --- |
| The note (1) | Opens a field for notes. The key is dark when there is one |
| The kind (2) | What the block is: *source*, *fn* for a function, *monitor*, *step*, *linked* for the block of a station object. It also says *running*, *missing*, *// commented* or *// bypass* |
| **unfold**, **fold** (3) | Puts the card on the canvas in place of the plate, and back. Blocks that it would cover move aside |
| **tune** (6) | On a PID: opens [Tune a PID](#tune-a-pid), where you find its gains |
| A param (4) | Its name, its value and its unit. Type a number, the name of a variable, or a formula. It counts when you press {kbd}`Enter` or click outside the card, and {kbd}`Esc` leaves the value as it was. The same goes for a matrix, and for a text that makes the ports of the block, such as the signs of a [[reference/blocks/math/sum\|Sum]]. Any other text counts with each letter you type |
| The name of a variable in a param (5) | An outline marks it, and the value of the variable stands beside it. In a number or a matrix, type a value over the name. In a text, a switch or a choice, click the name for two keys: **Show** leads to the variable in the **Variables** card, or to the subsystem whose parameter it is. **Unbind** takes the name out and keeps the value that it has now. Where there is no value to keep, it puts the default of the param |

## Board

The instruments of the flow: its plots, numbers, gauges, lamps, switches and sliders. A block such as a [[reference/blocks/board/scope|Scope]] puts its instrument here.

![The Board with a grid behind its instruments, a bar of things to add, and the key Done.](../shots/simplicial-use-the-board-arrange-light.webp)

*While you arrange, each instrument shows its sizes.*

| Part | What it does |
| --- | --- |
| **Arrange**, **Done** (4) | Lets you move the instruments, choose their sizes (1), drag the corner of a plot (2), and add frames, texts and tabs from the bar (3) |
| The tabs | The pages of a Board that has several |
| The buttons above a plot | One for each signal, with its value: a click hides the line or shows it. **+** adds a signal |
| The bar under a plot | Freeze, the kind of plot, the time shown, move, zoom, fit, measure, and **More** with the rest. [[reference/shortcuts#scope\|Keyboard shortcuts]] lists the keys |
| **Board** | The wiring of a [[guides/run/run-on-a-board\|board]], when the flow runs on one: its pins with the blocks that use them |

Tasks: [[guides/see-results/use-the-board|Arrange the Board]], [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]].

## Variables

The named values of the flow, at the right of the window. {kbd}`Ctrl Alt B` shows and hides the card. The Station and the Flow share it.

![The Variables card with kp and ki, and a PID whose params show their names.](../shots/simplicial-use-variables-card-light.webp)

*Two params of the PID take their values from variables (4). `ki` is a formula, so it follows `kp`.*

| Part | What it does |
| --- | --- |
| **Variable** | Adds one, called *x* until you name it |
| A row | The name, the type and the value. Point at it, and the blocks that use it get a ring. Click it for its fields |
| **name** (1) | What params and formulas call it |
| **type** | **number**, **boolean**, **text**, **enum** or **matrix** |
| **value**, **ƒ formula** (2) | A fixed value, or one computed from other variables, such as `kp / 0.5` |
| **unit** | Shown behind the value of a number |
| **options** | The words of an **enum** |
| **tunable** (3) | Lets you change the value during a run |
| **Remove** | Deletes the variable |
| **Reset to the station's** | For a variable that the station brings: takes back what the flow changed |
| **From Julix** | The variables of the [[with-other-apps\|session in Julix]]. You can use them, and not change them here |

Task: [[guides/write/use-variables|Use variables]].

## Run controls

They start and stop a run and play it back. They stand at the foot of the window, folded to one line that says how the run is: *Run*, the time it has reached, a tick with the time at which it ended, or *failed*. Point at them, or press {kbd}`Ctrl .`, and they open.

![The run controls after a run, with the replay at 1.8 s.](../shots/simplicial-run-and-replay-controls-light.webp)

*The run controls stand at the foot of the window. After a run they play it back.*

| Part | What it does |
| --- | --- |
| **Run**, **Stop** (1) | {kbd}`Ctrl R` runs the flow, {kbd}`Esc` stops it. Point at a grey **Run** to read why it can't run |
| The play key (2) | Plays the last run back, or pauses |
| The time and the line (3) | How far the run is, and how long it goes: your own, or the one of somebody else that you watch. After it, the moment you look at: drag the point to another one |
| The speed (4) | Of the next run, of the one that goes, or of the replay. **max** is as fast as the computer can, **1×** is real time |
| The solver and the clock step (5), such as **RK4 · dt 0.01 s** | Opens the [run settings](#run-settings) |
| {menu}`⋮` (6) | The length after **for**, **∞** for a run until you stop it, **Loop the replay**, **Run settings…** and **Save results…** |

When the flow runs on a [[guides/run/run-on-a-board|board]], the board joins these keys:

| Part | What it does |
| --- | --- |
| The board, such as **Uno R3 · Ready** | Where the flow runs, and how the board stands: **Not plugged in**, **No access**, or **Not installed** when its package is missing. An [[guides/run/run-on-a-board#run-on-an-emulated-board\|emulated board]] reads **Emulated Uno R3**. A click opens the [run settings](#run-settings). For a station with [[guides/run/try-against-a-model\|pins on its block]] it reads **Uno R3 · Model** or **Simulation**, and a click chooses where the flow runs and what is behind the pins |
| **Upload** | Leaves the flow on the board, where it goes on without the computer. An emulated board has no such key |
| **Uploaded** and a time, **End it** | The flow that you left on the board, and the key that ends it |

Sometimes there is more to see:

| What you see | What it means |
| --- | --- |
| *starts with your first run* | The station waits for you. Click it to start the station without a run |
| *native* | The station runs outside a WebAssembly module. The menu {menu}`⋮` says why |
| A disc on the line | Somebody else in the shared hub started this run |
| *after*, and **Queued · Cancel** | Your run waits until theirs has ended |

Task: [[guides/run/run-and-replay|Run and replay a flow]].

## Console

What the station and the window report: which clock each block runs on, why a run is live, and warnings and errors. {kbd}`` Ctrl ` `` opens it, and {kbd}`Esc` closes it.

Click the name of a block at the start of a line to see the block on the Flow. **Copy all** at the top copies every line, and a key at each line copies that one.

## Show files

The folder or hub as a tree, over the canvas. {kbd}`Ctrl Shift E` opens it, and so does its name in the bar (1). A click unfolds a folder (2), opens a flow or a station, and shows a file of another app. {kbd}`Ctrl` and {kbd}`Shift` with a click choose several files. Files and folders that you drag from your computer onto a folder are copied into it. In a hub, the list follows what others do: a file that a run, another program or another person makes, renames or deletes shows so within a second or two.

![A tree of files over the canvas, with four flows in the folder flows.](../shots/simplicial-manage-files-tree-light.webp)

***Show files** lists what is in the folder or hub. The open flow is marked (3).*

A right click on a file has **Open**, **Make a package from these…** and **Move to trash**. The menu {menu}`⋮` at the top (4) closes all folders, takes back what you deleted, and opens the **[[guides/organise/manage-files#get-back-what-you-deleted|Trash]]**.

Task: [[guides/organise/manage-files|Manage files]].

## While a station starts

The window shows the sign of Simplicial, and under it what it waits for: the station itself, Podman or Docker, the download of Python or Julia, or a file of code such as `station.py`, with the time that it has run. A station in Python or Julia starts when its file has run to its end. If it hasn't after 10 minutes, the window gives up. After a while it says *Taking longer than usual*.

| Key | What it does |
| --- | --- |
| **Show log** | Opens the Console with what the start has printed |
| **Start station** | For a station that [[concepts/trust-and-starting-stations\|waits for you]]: starts it |
| **Retry** | Tries again after a start that failed |
| **Install** and the name of a toolkit | Installs what the station needs, and starts it |
| **Open without a station** | Shows the flow to look at. It can't run then |

## Search (Ctrl K)

One field for everything Simplicial can do. {kbd}`Ctrl K` opens it. Type what you want in your own words: it finds commands, settings, blocks, variables, stations, examples and the pages of this guide, and forgives a typo. A variable that you choose is marked in the **Variables** card.

{kbd}`↑` {kbd}`↓` choose a row and {kbd}`Enter` runs it, or adds the block. A grey row says why it can't run, and sometimes what has to come first, such as *Its blocks come when the run ends* for a toolkit that you installed during a run. [Search](pb:paperboat/reference/interface#search) in the Paperboat guide has the rest.

Under **Not installed** stand up to three things that you could get: a block of a toolkit, an example or an app. A block asks before it installs its toolkit, and then [[guides/run/install-toolkits#install-a-toolkit-from-the-search|lands on the Flow]].

## Help (F1)

{kbd}`F1` opens this guide in a window over your work, at the page for the place you are in. The guide comes with Simplicial, so you read it without a connection to the internet.

| Where you are | What opens |
| --- | --- |
| A block is selected, or its card is open | The page of the block |
| A dialog is open, or you last clicked a key or a field in a panel | Its section on this page |
| Anywhere else | The window as you left it, at first on the first page of the guide. When it is open, it closes |

{menu}`Help > Docs` opens the window where you left it. **Learn more** on a message opens the message's entry in [[reference/messages|Messages]] there, and so does a page of the guide that you choose in the [search](#search-ctrl-k).

The window has a **Search** and the **Contents** of the guide. Drag it by its bar, and size it by its edges: it comes back where you left it. {kbd}`Esc` closes it. With a dialog open, it stands beside the dialog where there is room.

## Block library

Every block that the station offers, each as a card with its name, what it does, and its inputs and outputs. **Add block** on the Flow opens it. The head says how many blocks there are.

![The Block library with a list of toolkits, a search field and the cards of the blocks found.](../shots/simplicial-add-and-wire-blocks-library-light.webp)

*The Block library, with what a search for `minimum` finds.*

| Part | What it does |
| --- | --- |
| **Toolkits**, the list at the left (1) | **All**, or one toolkit: **Built in**, the ones of the station, the ones you installed, and **Subsystems** |
| The field (2) | Searches names, descriptions, ports and params |
| A card (3) | Click it, or press {kbd}`Enter`, to add the block. Or drag it onto the canvas: into a wire, to a port, or beside another block |
| Under **Subsystems** | The [[guides/write/save-a-subsystem\|`.pss` files]] of the hub or folder you work in, as **This hub** or **This folder**, and those that packages brought. A card says which toolkits its file needs. A file of yours is placed as a link to it, a package's as a copy |
| *1 on the Flow* | How many of them the flow has already |
| **Not installed** | Toolkits you can get, with the blocks they would bring. **Toolkits…** installs them |

{kbd}`/`, or a double-click on the canvas, opens a small search in the same place, which is quicker when you know the name. Task: [[guides/write/add-and-wire-blocks|Add and wire blocks]].

## Parameters of a subsystem

Here you decide which params of the blocks inside a subsystem or a story appear on its card. **params** on the card opens the dialog.

![A dialog with a list of params at the left and a table of three parameters at the right.](../shots/simplicial-save-a-subsystem-parameters-light.webp)

*Tick a param inside the subsystem (1) to make it one of its parameters (2), then save the subsystem to a file (3).*

| Part | What it does |
| --- | --- |
| The list at the left | The params of the blocks inside. Tick one to make it a parameter of the group |
| **Name** | What the blocks inside call it |
| **Label** | What stands on the card in place of the name |
| **Default**, **Unit**, **Min**, **Max** | Its value until you give another, its unit and its limits |
| **Heading** | Puts the parameters with the same heading under it on the card |
| **Save as .pss** | Writes the subsystem into a file beside the flow |
| **Expose**, **Use its value** | After a **Save as .pss** that wasn't possible: makes a variable from outside a parameter, or writes its value into the block |

Task: [[guides/write/save-a-subsystem|Reuse a subsystem]].

## Tune a PID

Finds the gains of a [[reference/blocks/continuous/pid|PID]] by how fast and how calm its loop should be. **Tune** on the plate over the PID, **tune** on its card and **Tune a PID** in {kbd}`Ctrl K` open it. The window lies over the Flow, which you can still move and zoom. Drag it by its bar and size it by its edges. Nothing changes in the flow until **Apply**.

| Part | What it does |
| --- | --- |
| **Plant** | What the PID drives, read from the blocks in its loop |
| The two plots | What is measured and what the PID gives, with the gains it has (**now**) and with the new ones (**tuned**): first the target jumps, then a load comes |
| **PI**, **PID** | Without or with the derivative. A PID that had no integral part also offers **PD** |
| **Speed** | How soon the loop gets to its target |
| **Damping** | How little it goes past the target. More of it also copes better with a plant that isn't quite the one here |
| **Apply** | Writes the new gains into the PID. {kbd}`Ctrl Z` takes it back |
| **Measure**, **Measure again** | Finds the plant in a run, when the blocks don't tell it: the PID moves its output a little up and down |
| **Push** | How far the PID moves its output for that |
| **Stop** | Ends the measuring. The PID goes on with the gains it has |

Task: [[guides/run/tune-a-pid|Tune a PID]], with what **Apply** does when a gain is a variable or a formula, and what the window says when it can't tune.

## What a subsystem needs

A card over the Flow after you placed a subsystem whose toolkits you don't have, or have in another version. It lists them with the blocks that need them.

| Key | What it does |
| --- | --- |
| **Install**, **Install all** | Gets the toolkits. The station then starts again by itself, after the run if one goes |
| **Details** | Shows in the Console what the install said |
| **Find in Packages…** | Opens the Launcher, where you can look for it yourself |
| The cross | Hides the card until you open the flow again |

A guest of a shared hub sees the rows with no key, and each says *isn't installed. The host has to install it.*

## Run settings

How long the next run takes and how often the blocks run (1), how finely the plots are drawn (2), and which solver computes the run (3). {menu}`Run > Run settings…` opens the dialog, and so does the solver in the run controls. **Reset to the station's** (4) takes back what the flow has changed. With a board package installed, a first section **Target** says [[guides/run/run-on-a-board#choose-what-the-flow-runs-on|what the flow runs on]]. Every setting stands in [[reference/run-settings|Run settings]]. Task: [[guides/run/change-run-settings|Change the run settings]].

![The Run settings with the sections Time, Output and Solver.](../shots/simplicial-change-run-settings-dialog-light.webp)

*The solver decides which rows stand below it: RK45 takes tolerances, RK4 a number of sub-steps.*

## Upload to a board

A flow with a [[reference/blocks/board/switch|Switch]], a [[reference/blocks/board/choice|Choice]], a [[reference/blocks/board/slider|Slider]] or a [[reference/blocks/board/knob|Knob]] asks before an **Upload** what each of them keeps on the board. The dialog **Upload** has a line for each, under **Controls**. A line holds what the last run left the control at. Before the first run, and after you change the range or the start of a control, it holds that start. A replay doesn't change it. What you set here stays on the board until the next Upload. Press **Upload**, or {kbd}`Enter`.

A flow without such a block uploads at once. So does one whose only switches are `momentary`: they are off on the board. Task: [[guides/run/run-on-a-board#leave-the-flow-on-the-board|Leave the flow on the board]].

## Save results

The dialog writes the last run into a results file, `.pbr`. {kbd}`Ctrl Alt S` opens it. You give the file a name (1), and choose whether it gets the signals of every monitor (2) and the parameters (3). The last row says what every file carries (4). Task: [[guides/see-results/save-results|Save results to a file]].

![A dialog with the name of a file, switches for what it holds, and the key Save.](../shots/simplicial-save-results-light.webp)

*Simplicial suggests the folder `runs` and the name of the flow.*

## Toolkits

This window gets you more blocks, and removes them. {menu}`Run > Toolkits…` opens it.

![The Toolkits window with the toolkit optimization and the key Restart station.](../shots/simplicial-install-toolkits-window-light.webp)

*The page **Installed**, with one toolkit.*

| Part | What it does |
| --- | --- |
| **Installed**, **Add toolkits** (1) | The two pages: the toolkits you have, and those that Paperboat knows, with what they are for and their versions |
| An installed toolkit (2) | Has its version beside it, a key to remove it, and one to update it when there is a newer one. A toolkit that the station needs can't be removed |
| **Restart station** (3) | Starts the station again now. It does so by itself for a new toolkit, so you need this key to drop one that you removed. During a run it is grey |

In a shared hub only the host can do this. Task: [[guides/run/install-toolkits|Install a toolkit]].

## Choose a station

Here you pick the station that the window works on. **Choose a station…** on the [Start](#start) page opens the dialog, as does {menu}`Run > Choose a station…`. It comes by itself when no station answers.

| Part | What it does |
| --- | --- |
| The list | The stations that run on this computer, with their versions, the ones you used, and the packages you opened lately. Click one to go to it |
| The address | For any other: a port such as `51302`, `host:51302`, or `ws://host:51302`. **Open** goes there |
| **Look again** | Searches once more, after you started a station |
| **Open .pst…** | Opens a station from its file |

A station that runs already is used as it is, so choosing it again starts no second one. In a shared hub the list has the stations of the hub, and no address.

## Settings

{menu}`File > Settings…` or {kbd}`Ctrl ,` opens them. A change counts at once.

| Page | What is on it |
| --- | --- |
| **General** | Theme, text size and what else is the same in every app |
| **Simplicial** | The station, its toolkits, the defaults of a run, and the small map |
| **Hub** | In a hub: which one it is and where it lies |
| **Shortcuts** | All keys |

Every setting stands in [[reference/settings|Settings]].

## About Simplicial

{menu}`Help > About Simplicial` shows the version of Simplicial and of the engine that the station runs on. **Check for updates** opens the list of releases, and below it stand the libraries in Simplicial with their licences. **Copy version info** is what a report of a fault needs.

## Example banner

The line above the flow of an [[guides/write/open-an-example|example]]: *This example is read-only. Copy it to make changes.* Its key makes the copy.

### Copy an example

**Copy to** and the name of your folder makes the copy there. When the window came from no folder, the key says **Copy to a folder…** and asks for one. The copy opens in a new window.

### Install an example

Some examples in the search belong to packages that you don't have. When you choose one, the dialog says which package it is and what else it brings. **Install and open** gets it and opens the example.

## Open a flow or a station

{kbd}`Ctrl O` outside a hub asks where the file is: **Open a local file…** shows the dialog of your system, and **Connect to a hub…** the list of your hubs.

### Open from a hub

In a hub, {kbd}`Ctrl O` lists what the hub has.

| Part | What it does |
| --- | --- |
| **Find…** | Shows only the files whose name fits |
| **By station** | Each station with the flows that were made on it, and **No station** for the rest |
| **Folders** | The folders of the hub |
| The right side | A preview of the chosen flow, with its station |

### Save in a hub

{kbd}`Ctrl Shift S` in a hub: choose a folder, type a name, and press **Save**. The key says **Replace** when there is such a file. **Import a flow…** uses the same dialog.

### Place a subsystem file

{menu}`Edit > Place a subsystem file…` picks a `.pss` file and puts it on the canvas. The same dialog comes when the file of a linked subsystem has moved: **Locate** on its card opens it.

### Find the station

**Find the station…** in the question about [a flow and its station](#a-flow-and-its-station) opens this list, in a hub. Pick the `.pst` file of the flow's station. **All files** shows the other files too.

### Type a path

In a browser tab, a page can't open the dialog of your system. **Open folder…**, **Open file…** and everything else that asks for a place show a field instead. Type the whole path, from `/` or `~`.

## Make a package

The dialog makes one file of several, for others to install. Choose the files in [Show files](#show-files), then **Make a package from these…** in the menu of the right click. Task: [[guides/share/make-a-package|Make a package]].

![The dialog Make a package with the name lab-blocks, two subsystem files, what they become, the toolkit control, a licence and a place.](../shots/simplicial-make-a-package-dialog-light.webp)

*Two files become two subsystems (1). One of them needs the toolkit `control` (2). The package goes into the hub (3).*

## Switch app

{kbd}`Alt A` lists the other apps that run on this folder or hub, and the files opened last in it. [Switch app](pb:paperboat/reference/interface#switch-app) in the Paperboat guide describes it, and [[with-other-apps|Work with other apps]] says what they are good for.

A window that you turn into another app keeps Simplicial and its stations running for [the time that Paperboat gives the app you left](pb:paperboat/concepts/sessions#what-ends-when), and asks nothing, also while a run goes. A run of a saved flow that takes longer goes on until it is done, and then they end. A run of a flow that isn't saved ends as you leave, and on a station from a `.pst` file a run is stopped when the time is over.

## Save changes?

This question comes before a flow with changes is closed or replaced. **Save** writes it first, **Don't save** drops the changes, and **Cancel** goes back to the flow.

If you close Simplicial's window, or quit the Launcher, while the flow has changes that aren't saved, Simplicial asks *Save changes to controller.psf?*, with the same three answers. When the flow can't be written, the window stays open and the question says why. When Simplicial runs in a tab of a browser, the browser shows a warning of its own, which names no file. [[guides/organise/open-and-save#get-back-what-you-didn-t-save|Get back what you didn't save]] says what you still have afterwards.

## Close the window

As the last window of Simplicial closes, its scratchpad and every station that it started end too, within half a minute. While a run goes on, or a program is on its way to a board, you are asked first: the Paperboat window says *Simplicial is still working*, with **Keep open** and **Close anyway**, and a browser shows a warning of its own.

A reload, a connection that drops for a moment and a computer that sleeps end nothing. A station that you started in a terminal goes on. A guest of a shared hub who closes the window ends nothing either: what the share runs ends when the host stops sharing.

## A flow and its station

This question comes when you open a flow and its station is another one than the window's, can't be found, or isn't what the flow expects. It says what the matter is, and its keys are the ways on. [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]] goes through them.

![A dialog that says Can't find cart-pole 0.2.0, with a list of four places and two buttons.](../shots/simplicial-open-a-flow-on-its-station-not-found-light.webp)

*Simplicial says where it looked (1). Point to the station yourself (2), or look at the flow without it (3).*

## Changes that don't fit

The dialog lists what the flow has changed on its station and the station no longer has, for example a property with a new name. **Keep** leaves the change in the file, where it does nothing until a version has a place for it again. **Remove** takes it out. **Apply** does what you chose.

## Simplicial stopped

This message comes when the program behind the window has ended, or another one has taken its address. The window can't go on alone. **Reload** connects it again, and **Close window** closes it. Changes that you hadn't saved are offered when you open the folder again: [[guides/organise/open-and-save|Open and save flows]].

## See also

- **Topics:** [[getting-started|Getting started]], [[guides/write/add-and-wire-blocks|Add and wire blocks]]
- **Reference:** [[reference/commands|Commands]], [[reference/shortcuts|Keyboard shortcuts]], [[reference/settings|Settings]]
- **Paperboat:** [Interface of every app](pb:paperboat/reference/interface)
