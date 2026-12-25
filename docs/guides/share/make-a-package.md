# Make a package

Put your subsystems into a package, and they stand in the Block library, ready for every flow you make. Give the package to others, and they have the blocks too. A *package* is a folder with your files, a name, a version and a licence.

The example makes the package `lab-blocks` from two files. `speed-controller.pss` comes from [[guides/write/save-a-subsystem|Reuse a subsystem]]. `lead-filter.pss` is a filter with one block of the toolkit `control` inside.

## Make it from your files

1. Press {kbd}`Ctrl Shift E` to show the files of the hub or folder.
2. Hold {kbd}`Ctrl` and click `lead-filter.pss` and `speed-controller.pss`.
3. Right-click one of them and choose **Make a package from these…**.
4. Type the **Name** `lab-blocks`. It can have small letters, digits and hyphens.
5. Press **Make package**.

> [!note] Picture: simplicial-make-a-package-dialog
> **Shows:** the dialog that makes a package of two subsystems.
> **State:** the hub **Furuta Lab** with `flows/speed-controller.pss` (beside the page *Reuse a subsystem*) and `flows/lead-filter.pss` (beside this page); both chosen in Show files; **Make a package from these…** chosen; the name `lab-blocks` typed; nothing else changed.
> **Labels:** 1 what the files become, 2 what they need, 3 where the package goes
> **Place:** here. Also in reference/interface.md, section *Make a package*, with the same caption.
> **Crop:** the dialog.
> **Alt:** The dialog Make a package with the name lab-blocks, two subsystem files, what they become, the toolkit control, a licence and a place.
> **Caption:** Two files become two subsystems (1). One of them needs the toolkit `control` (2). The package goes into the hub (3).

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

The toolkits that the package needs are installed with it. If one of them can't be had, for example without a connection, nothing is installed, and the message names it.

To change the package later, change its files in `packages/lab-blocks` and raise its version. [Make a package](pb:paperboat/guides/packages/make) in the Paperboat guide shows this, and the commands for the terminal.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| **Make a package from these…** is grey | No file is chosen. Click the files in **Show files** with {kbd}`Ctrl` or {kbd}`Shift` held. |
| *lab-blocks can't be made* · *… already has lab-blocks* | The hub has a package of this name. Choose another name, or change the files of the one that is there. |
| *A package named lab-blocks is installed* | You have one of that name from somewhere else. Choose another name. |
| *Only the host can install it.* | You are a guest in a shared hub. The package is made in the hub, and the host installs it. |
| Somebody has installed the package, and a block *needs control* | The package was made with an older Paperboat, which didn't write down what it needs. [Update Paperboat](pb:paperboat/guides/install/update) and make the package again. |
| The same, and you wrote the toolkit yourself | A package can bring only a toolkit that comes from a package. Give the others yours too: they [[guides/run/install-toolkits#install-one-from-a-folder-or-a-repository\|install it from its folder]]. |

## See also

- **Topics:** [[guides/write/save-a-subsystem|Reuse a subsystem]], [[guides/run/install-toolkits|Install a toolkit]], [[guides/share/pack-a-station|Pack a station]]
- **Paperboat:** [Make a package](pb:paperboat/guides/packages/make), [Packages](pb:paperboat/concepts/packages)
