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

> [!note] Screenshot placeholder: simplicial-make-package
> **Shows:** the Make a package dialog.
>
> **State:** two .pss files chosen, one needing a toolkit.
>
> **Label:** 1 files, 2 what they become, 3 needs, 4 Where, 5 Make package.
>
> **Crop:** the dialog. Light and dark.

## Variations

- **Add files…** adds other files of the folder that something takes, a `.jl` file for Julia for example.
- The licence starts at MIT for code, CC-BY-4.0 for other files, and CC-BY-4.0 AND MIT for both. You can change it.
- In a hub the package goes to `packages/<name>/` and travels with the hub.
- **Save as .pbpkg…** makes one file to send.
- In Show files, {kbd}`Shift ↑`, {kbd}`Shift ↓`, {kbd}`Space` and {kbd}`Ctrl A` choose from the keys, and {kbd}`Esc` clears. The menu on a file you have not chosen is for that file alone. {kbd}`Ctrl K` has the command too.
- The package starts at version 0.1.0. **Make package** stays off until the name is valid: up to 64 lower-case letters, digits and hyphens, starting with a letter or a digit.
- The notification has **Show in Packages**. The files are copied, never moved.
- Outside a hub, the last folder you chose is remembered. **Install it for me now** is on unless you turn it off.
- A package's subsystems go to `$PAPERBOAT_HOME/subsystems/<package>/`. `simplicial library list` and `library uninstall` manage them.

## If it doesn't work

- **Make a package** is greyed: choose files first.
- *not installed*: the package is made, and the message says why installing failed.
- A name you already have installed is warned of: pick another.
- A refusal shows the command's own words, and nothing is written.

## See also

- [[guides/write/save-a-subsystem]]
- [Make a package (Paperboat)](pb:paperboat/guides/packages/make)
