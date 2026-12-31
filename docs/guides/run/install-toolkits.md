# Install a toolkit

The 126 blocks that come with Simplicial cover signals, dynamic systems, maths, logic, step flows, the Board and the pins of a board. For more there are *toolkits*: sets of blocks on one subject that you install when you need them.

| Toolkit | Blocks for |
| --- | --- |
| `control` | Filters, state feedback, observers, Kalman filters and model predictive control |
| `optimization` | Linear, quadratic and nonlinear optimisation problems |
| `opencv` | Images and video |
| `meshop` | Triangle meshes: load them, check them for printing, save them |

This page installs `optimization` for its block Solve QP.

## Install a toolkit from the search

The search also finds blocks that you don't have yet:

1. Press {kbd}`Ctrl K` and type what you need, here `qp`. The block stands under *Not installed*, with the package it is in.
2. Press {kbd}`Enter`. Simplicial says what the package adds.
3. Press **Install and add**. The package is installed, the station starts again, and the block lands in the middle of your flow.

A name such as `kalman` finds a block of `control` in the same way. On a station of your own, and while a run is going, the search installs the package and adds no block.

## Install the package

A toolkit comes in a Paperboat package. You can also install the package in the Launcher, on the page **Packages**, or in a terminal:

```sh
paperboat package install optimization
```

[Install a Paperboat package](pb:paperboat/guides/packages/install) shows both ways in detail. A window of Simplicial that is open tells you when the toolkit is there: *Toolkit optimization … installed*.

A station loads its blocks when it starts, and the station of your window starts again by itself for a new toolkit: at once while nothing runs, or else when the last run ends. The notification says which. The scratchpad takes every toolkit, and another station the ones it asks for. Then double-click the canvas and type `qp`: **Solve QP** is there, under the heading of its toolkit.

{menu}`Run > Toolkits…` lists the toolkits you have, with their versions:

![The Toolkits window with the toolkit optimization and the key Restart station.](../../shots/simplicial-install-toolkits-window-light.webp)

*An installed toolkit (2) has its version beside it, and a key that updates it when a newer one is out.*

## Toolkits that are built on your computer

The package of `optimization` contains a finished plugin. Those of `control`, `opencv` and `meshop` contain source code, which is compiled when you install them. This takes a few minutes and needs CMake and a C++ compiler:

| System | Command |
| --- | --- |
| Fedora | `sudo dnf install cmake gcc-c++` |
| Ubuntu, Debian | `sudo apt install cmake g++` |
| openSUSE | `sudo zypper install cmake gcc-c++` |
| Arch | `sudo pacman -S cmake gcc` |
| macOS | `xcode-select --install`, then `brew install cmake` |

To see first whether something is missing, add `--dry-run`:

```text
$ paperboat package install control --dry-run
control 0.4.0: the plan (a dry run: nothing is installed)
  toolkit           control           install       → Simplicial toolkits, built on this computer …
needs package optimization *
problem: toolkit control is built on this computer, and CMake isn't here: sudo dnf install cmake
```

## Add, update and remove in Simplicial

The Toolkits window can do the same without the Launcher, on its two pages (1). On **Add toolkits**, choose a version and press **Add**; the Console shows how far it is. This way always compiles the toolkit, also when its package has a finished plugin. On **Installed**, a toolkit with a newer release has a key that updates it, and ✕ removes it. A station that loses a toolkit keeps the blocks it has loaded until it starts again; **Restart station** (3) does that at once. A toolkit that you install in a terminal meanwhile is there as soon as you come back to the window.

Remove a toolkit that came with a package by removing the package, for example with `paperboat package remove optimization`. If you have removed the toolkit alone, `paperboat package doctor --fix` puts it back.

## Install one from a folder or a repository

A toolkit that you write yourself needs no package. Go to its folder, and install what is there with a dot for *this folder*:

```text
$ cd ~/labblocks
$ paperboat toolkit install .
[info] installing toolkit "labblocks" version local (local) from .…
[info] building toolkit "labblocks" as a plugin…
[info] installed toolkit labblocks; restart station to load changes
```

Simplicial looks for `toolkit.toml` at the top of the folder and in `engine/toolkit/labblocks`, where a toolkit that is made to be shared has it. After a change to the code, run the same command again. From another folder, give the path with a slash in it, such as `./labblocks`: a word without one is the name of a toolkit in Paperboat's list.

A toolkit in a Git repository installs by its address:

```sh
paperboat toolkit install https://github.com/mei/labblocks.git
```

Both ways compile the toolkit on your computer. Its code then runs there as your own does, so install only what you trust.

[Write a toolkit](pb:paperboat/develop/toolkits) makes `labblocks`, with a single block, and [[technical/toolkit-plugins#install-a-toolkit-from-its-folder|Toolkit plugins]] has the details.

## Open a flow that needs a toolkit

Whoever opens your flow needs its toolkits too. With a hub open, a toolkit that you install from the search or from a flow is also added to the packages of the [hub](pb:paperboat/concepts/hubs). A block whose toolkit is missing keeps its place, its wires and its values on the canvas, and works again when the toolkit is there. When a whole station needs a missing toolkit, the window offers to install it before the station starts.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *CMake or a compiler is missing* | Run the command that stands in the message, then `paperboat package doctor --fix`. |
| *… was not installed: it needs Simplicial … or newer* | The toolkit is made for a newer Simplicial. Run `paperboat app update simplicial`, and install the toolkit again. |
| The blocks of a toolkit are missing after an update of Simplicial, and the log says *built for paperboat …; rebuild it* | An update builds the installed toolkits again. This one still has the build for the version before. Update the toolkit, for example with `paperboat package update control`, and let the station start again. |
| The new blocks aren't in the search, or are greyed there | The station hasn't started again yet. The row says when the blocks come. Where it says that they load at the next start, choose {menu}`Run > Restart station`. |
| *This station needs it: it can't be removed* | The code of the open station uses the toolkit. |
| A block of a toolkit can't find a file | It reads files only in the folder or hub that is open. Give the file's path relative to that folder. |
| *Only the host can install or remove toolkits* | You are a guest in a shared hub. Ask the person who shares it. |
| *No toolkit list* | Paperboat couldn't read its package index. `paperboat toolkit list` says why. |
| *… has no toolkit.toml with a name: it can't be installed* | The folder or the repository has it in another place. Give the folder that has `toolkit.toml` in it, and see that the file has a line with the `name`. |
| *… has several toolkits in engine/toolkit (…)* | Say which one: `paperboat toolkit install <name> --path <folder>`. A repository has to be cloned first. |
| *"labblocks" is built from its own folder, so there is no newer one to fetch* | `toolkit update` is for the toolkits in Paperboat's list. Install yours from its folder again. |
| *… is called "control", which Paperboat knows* | A toolkit of your own can't have the name of one in Paperboat's list. Give it another name. |

## See also

- **Reference:** [[reference/blocks/index|Blocks]]
- **Topics:** [[guides/write/save-a-subsystem|Reuse a subsystem]], [[guides/share/make-a-package|Make a package]]
- **For developers:** [[technical/toolkit-plugins|Toolkit plugins]]
