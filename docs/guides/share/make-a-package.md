# Make a package

Put your subsystems into a package, and they stand in the Block library, ready for every flow you make. Give the package to others, and they have the blocks too. A *package* is a folder with your files, a name, a version and a licence.

The example makes the package `lab-blocks` from two files. `speed-controller.pss` comes from [[guides/write/save-a-subsystem|Reuse a subsystem]]. `lead-filter.pss` is a filter with one block of the toolkit `control` inside.

## Make it from your files

1. Press {kbd}`Ctrl Shift E` to show the files of the hub or folder.
2. Hold {kbd}`Ctrl` and click `lead-filter.pss` and `speed-controller.pss`.
3. Right-click one of them and choose **Make a package from these…**.
4. Type the **Name** `lab-blocks`. It can have small letters, digits and hyphens.
5. Press **Make package**.

![The dialog Make a package with the name lab-blocks, two subsystem files, what they become, the toolkit control, a licence and a place.](../../shots/simplicial-make-a-package-dialog-light.webp)

*Two files become two subsystems (1). One of them needs the toolkit `control` (2). The package goes into the hub (3).*

Before you press the key, the dialog shows what comes out:

| Row | What it says |
| --- | --- |
| **It becomes** | The names of the subsystems: `lab-blocks/lead-filter` and `lab-blocks/speed-controller` |
| **Needs** | The toolkits that the subsystems use, and which file uses them. The package names them too, so whoever installs it gets them with it |
| **Licence** | What others may do with them. CC-BY-4.0 lets everybody use and change them if they name you |
| **Where** | The folder `packages` of the hub, or a folder you choose |

The files are copied. The originals stay where they are. **Add files…** lists the other files of the hub that belong in a package, such as scripts for Julia and Modelica models, so that one package can hold the subsystem and the script that computes its gains.

## Use the blocks

**Install it for me now** is on, so the blocks are there when the package is made: *Subsystems of lab-blocks 0.1.0 installed*. Press **Add block**. Under **Subsystems**, the Block library has a shelf `lab-blocks` with the two blocks.

What you place from there is a copy. It stays as it is when the package changes. To have one subsystem that all your flows follow, link to its file instead: [[guides/write/save-a-subsystem|Reuse a subsystem]].

If a toolkit has been removed since, a card above the flow tells you when you place the block: *lab-blocks/lead-filter needs control*. Install it from there.

## Give the package to others

- **As a file.** The notification *lab-blocks 0.1.0 made* has the key **Save as .pbpkg…**. It writes one file, `lab-blocks-0.1.0.pbpkg`, which others [install from their Launcher](pb:paperboat/guides/packages/from-git-or-disk), or in a terminal with `paperboat package install --from lab-blocks-0.1.0.pbpkg`.
- **In the hub.** A package under `packages` travels with the hub. Paperboat offers it to everybody who opens the hub.

The toolkits that the package needs are installed with it. If one of them can't be had, for example without a connection, nothing is installed, and the message names it. A toolkit that is in no package, such as one you wrote yourself, can't come along. Simplicial tells you so when you make the package.

To change the package later, change its files in `packages/lab-blocks` and raise its version. [Make a package](pb:paperboat/guides/packages/make) in the Paperboat guide shows this, and the commands for the terminal.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| **Make a package from these…** is grey | No file is chosen. Click the files in **Show files** with {kbd}`Ctrl` or {kbd}`Shift` held. |
| *lab-blocks can't be made* · *… already has lab-blocks* | The hub has a package of this name. Choose another name, or change the files of the one that is there. |
| *A package named lab-blocks is installed* | You have one of that name from somewhere else. Choose another name. |
| Files are grey with *needs host permission*, or *The host hasn't let you run code in this hub* | You are a guest who may not run code. Make the package from subsystem files only, or ask the host to allow it. |
| *Only the host can install it.* | You are a guest in a shared hub. The package is made in the hub, and the host installs it. |
| Somebody has installed the package, and a block *needs control* | The package was made with an older Paperboat, which didn't write down what it needs. [Update Paperboat](pb:paperboat/guides/install/update) and make the package again. |
| *lab-blocks lacks a toolkit it needs* | The package is made. One of its subsystems uses a toolkit that is in no package, and the message names it. Give the others this toolkit too: they [[guides/run/install-toolkits#install-one-from-a-folder-or-a-repository\|install it from its folder]]. |

## See also

- **Topics:** [[guides/write/save-a-subsystem|Reuse a subsystem]], [[guides/run/install-toolkits|Install a toolkit]], [[guides/share/pack-a-station|Pack a station]]
- **Paperboat:** [Make a package](pb:paperboat/guides/packages/make), [Packages](pb:paperboat/concepts/packages)
