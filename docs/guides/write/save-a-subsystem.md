# Reuse a subsystem

Use this to use the same subsystem in several flows, with its own settings.

> [!note] Picture: simplicial-save-a-subsystem-parameters
> **Shows:** the dialog with the parameters of a subsystem.
> **State:** `motor-subsystem.psf`; the parameters of Speed controller open; `kp`, `ki` and `u_max` ticked at the left, with labels and units; the path `speed-controller.pss` at the bottom.
> **Labels:** 1 the settings inside, 2 the parameters it shows, 3 Save as .pss
> **Crop:** the dialog.
> **Alt:** A dialog with a list of settings at the left and a table of three parameters at the right.
> **Caption:** Tick a setting inside the subsystem to make it one of its parameters.

1. Save the flow: the `.pss` file is written beside it.
2. Make a subsystem or a story.
3. Open its parameters (mask).
4. Set each parameter's name, label, default, unit, limits and heading.
5. Press **Save as .pss**.
6. In another flow, choose {menu}`Edit > Place a subsystem file…` and pick the file.

The subsystem appears on the Flow, with its parameters on the block.

## Variations

- A flow can link to a `.pss` file or keep a copy. **Keep its inside here as a copy** unlinks it.
- To give the files to others, see [[guides/share/make-a-package]]. Packaged subsystems show on the **Subsystems** shelf of the Block library.
- A packaged subsystem placed from the Block library is a copy: it stays as it is when the package changes. It is named `package/file`, so it never takes a block's name.

## If it doesn't work

- *Can't save: it uses what comes from outside it*: a `.pss` file must work in any flow. For each listed use, press **Expose** or **Use its value**.
- A linked file is missing: **Find its .pss in this hub or folder**.
- A toolkit it needs is missing: the notice offers to install it.

## See also

- [[reference/formats]]
- [[guides/write/group-blocks]]
