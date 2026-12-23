# Make a package

Use this to give your subsystems to others as a package.

1. Press {kbd}`Ctrl Shift E` to show the files.
2. Choose the `.pss` files with {kbd}`Ctrl` click or {kbd}`Shift` click.
3. Right click one and choose **Make a package from these…**.
4. Check the files, what they become and what they need.
5. Name the package with a-z, 0-9 and `-`.
6. Choose where to make it.
7. Press **Make package**.

A notification says the package was made, and installed if **Install it for me now** was on.

> [!note] Picture: simplicial-make-a-package-dialog
> **Shows:** the dialog that makes a package of two subsystems.
> **State:** the hub **Furuta Lab** with `speed-controller.pss` and `lead-filter.pss` (the second uses a block of the toolkit control); both chosen in Show files; **Make a package from these…** pressed.
> **Labels:** 1 the files and what they become, 2 what they need, 3 where the package goes, 4 Make package
> **Crop:** the dialog.
> **Alt:** A dialog with two subsystem files, the toolkit they need and the name of the package.
> **Caption:** The dialog says what each file becomes in the package and what it needs.

## Variations

- **Add files…** adds other files of the folder that something takes, a `.jl` file for Julia for example.
- The dialog's name rules, version and licence defaults are the same in every app: [Make a package (Paperboat)](pb:paperboat/guides/packages/make).
- In a hub the package goes to `packages/<name>/` and travels with the hub.
- **Save as .pbpkg…** makes one file to send.
- In Show files, {kbd}`Shift ↑`, {kbd}`Shift ↓`, {kbd}`Space` and {kbd}`Ctrl A` choose from the keys, and {kbd}`Esc` clears. The menu on a file you have not chosen is for that file alone. {kbd}`Ctrl K` has the command too.
- **Make package** stays off until the name is valid; it starts with a letter or a digit.
- The notification has **Show in Packages**. The files are copied, never moved.
- A package's subsystems go to `$PAPERBOAT_HOME/subsystems/<package>/`. `simplicial library list` and `library uninstall` manage them.

## If it doesn't work

- **Make a package** is greyed: choose files first.
- *not installed*: the package is made, and the message says why installing failed.
- A name you already have installed is warned of: pick another.
- A refusal shows the command's own words, and nothing is written.

## See also

- [[guides/write/save-a-subsystem]]
- [Make a package (Paperboat)](pb:paperboat/guides/packages/make)
