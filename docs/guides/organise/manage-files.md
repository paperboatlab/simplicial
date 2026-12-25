---
help: ["simplicial.dialog.trash#get-back-what-you-deleted"]
---

# Manage files

**Show files** lists everything in the folder or hub you work in: flows, stations, subsystems and results, and the notes, scripts and models of the other apps. You open files here, delete the ones you no longer need, and get back what you deleted.

> [!note] Picture: simplicial-manage-files-tree
> **Shows:** Show files, open over the canvas.
> **State:** the hub **Furuta Lab** with the folders `flows`, `runs` and `stations`; `flows/balance.psf` open; {kbd}`Ctrl Shift E` pressed, so that `flows` is unfolded and `balance.psf` marked.
> **Labels:** 1 the name of the hub, 2 a folder, 3 the flow that is open, 4 the menu of the list
> **Place:** here. Also in reference/interface.md, section *Show files*, with the same caption.
> **Crop:** Show files with the bar above it and a little of the canvas beside it.
> **Alt:** A tree of files over the canvas, with four flows in the folder flows.
> **Caption:** **Show files** lists what is in the folder or hub. The open flow is marked (3).

## Open a file

Click the name of the folder or hub in the bar (1), or press {kbd}`Ctrl Shift E`. The folder with the flow you have open is unfolded, and the others are closed.

Click a file to open it. A flow or a station opens here. A file of another app shows a preview first, with a button that opens it in its app. To go straight to that app, change **When you click another app's file** on the page **General** of the [[reference/settings|settings]].

| Key | Does |
| --- | --- |
| {kbd}`↑`, {kbd}`↓` | Goes up and down the list |
| {kbd}`←` or {kbd}`Backspace` | Goes up to the folder |
| {kbd}`Space` | Chooses the file |
| {kbd}`Enter` | Opens it |
| {kbd}`Del` | Moves it to the trash |
| {kbd}`Ctrl Z` | Takes back what you did last in the list |
| {kbd}`Esc` | Closes the list |

**Collapse all**, in the menu at the top (4), closes the folders again.

## Delete a file

Go to the file with the arrow keys and press {kbd}`Del`, or right-click it and choose **Move to trash**. A folder goes with everything in it.

Nothing asks whether you are sure, because you can take it back. A notification says what happened, for example *Moved fill.psf to the trash*. Press **Undo** on it, or {kbd}`Ctrl Z` while the keyboard is in the list. {kbd}`Ctrl Z` also takes back the deletions before the last one, and {kbd}`Ctrl Shift Z` does a step again.

If the flow you have open is among the files, Simplicial saves it first and then closes it. Undo opens it again. A run that is going goes on, until its end or until you choose {menu}`Run > Cancel`.

To delete several files at once, choose them with {kbd}`Ctrl` or {kbd}`Shift` and a click. The menu then says **Move 2 items to trash**.

## Get back what you deleted

Open the menu **⋮** at the top of the list (4) and choose **Trash (5)…**, where the number says how many things are in it. Each row has a file or a folder, with the place it was in, the time, and who moved it there: an app, or a guest by name.

- **Restore** puts it back where it was. If another file has taken its name, it comes back beside it, with *(restored)* in its name.
- The cross on a row is **Delete forever**. **Empty trash…** does the same for all rows. Both ask first, because this can't be taken back.

How long something stays in the trash depends on where you work:

| You work in | It stays | The trash is |
| --- | --- | --- |
| A hub | As long as **Keep in Trash** says in the [hub's settings](pb:paperboat/guides/hubs/settings): always, 1 year or 90 days | `.paperboat/trash`, one for every app and everybody in the hub |
| A folder | 30 days | `.simplicial/trash` in the folder |

An [[guides/write/open-an-example|example]] has no trash, because its files can't be changed.

## Delete a file that somebody else has open

In a [[guides/share/work-in-a-shared-hub|shared hub]] you may delete a flow that somebody else is working on. They lose nothing. The flow stays open in their window, with *Moved to the trash* above it and three buttons:

| Button | What it does |
| --- | --- |
| **Restore** | Brings the flow back. Everybody who has it open goes on with it |
| **Save as…** | Saves what is in the window as another file, or as a new one under the old name |
| **Download copy** | Gives this person a copy on their own computer |

Changes that they make meanwhile wait in their window, and go into the file when it is back.

A guest can delete files only if the host lets guests change files. The packages of the hub stay the host's: a guest can't delete them.

## Give several files away

Choose files with {kbd}`Ctrl` or {kbd}`Shift` and a click, then right-click one of them. **Make a package from these…** turns them into one file that others can install: see [[guides/share/make-a-package|Make a package]].

## Rename or move a file

Go to another app on the same folder with {kbd}`Alt A`, for example Malachite. Its **Files** panel renames and moves files. [Manage files](pb:paperboat/guides/organise/files) in the Paperboat guide shows it.

When you move a station, its flows still find it by name, and offer to remember the new place: [[guides/organise/open-a-flow-on-its-station|Open a flow on its station]].

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| The file isn't in the trash | It was deleted in a file manager or a terminal, or the time in the table above is over. In a hub, [an earlier version](pb:paperboat/guides/hubs/history) can still bring it back. |
| *This file is no longer there* above a flow | Another program has deleted or moved the file without the trash. **Save as…** keeps what is in the window. |
| **Move to trash** is grey | The files belong to an example. [[guides/write/open-an-example\|Copy the example]] to a folder first. |
| *Can't move fill.psf to the trash* | The notification says why, for example that the file is reached through a link, or belongs to a package of the host. |

## See also

- **Topics:** [[guides/organise/open-and-save|Open and save flows]], [[guides/organise/work-in-a-hub|Work in a hub]]
- **Paperboat:** [Manage files](pb:paperboat/guides/organise/files), [Get back what you deleted](pb:paperboat/guides/organise/trash), [Switch to another app](pb:paperboat/guides/organise/switch-app)
