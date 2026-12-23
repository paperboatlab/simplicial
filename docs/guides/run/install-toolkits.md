# Install a toolkit

Use this when a block you need is in an optional toolkit.

1. Choose {menu}`Run > Toolkits…`.
2. Find the toolkit in the registry.
3. Add it.
4. Watch the Console.
5. Press **Restart station**.

The toolkit's blocks show in the Block library.

## Build tools

A toolkit without a WebAssembly plugin is built on your computer, with CMake and a C++ compiler. A C++ station that runs from its module needs neither.

| System | Command |
| --- | --- |
| Fedora, RHEL | `sudo dnf install cmake gcc-c++` |
| Debian, Ubuntu | `sudo apt install cmake g++` |
| openSUSE | `sudo zypper install cmake gcc-c++` |
| Arch | `sudo pacman -S cmake gcc` |
| macOS | `xcode-select --install`, then `brew install cmake` |

In the scratchpad, a WebAssembly toolkit's blocks read only the folder you have open. A file setting is relative to that folder.

> [!note] Screenshot placeholder: simplicial-toolkits-window
> **Shows:** the Toolkits window.
>
> **State:** one toolkit installed, the registry listed.
>
> **Label:** 1 installed toolkits, 2 update and remove, 3 registry, 4 Restart station.
>
> **Crop:** the dialog. Light and dark.

## Variations

- From a terminal: `simplicial toolkit install control`.
- A toolkit with a WebAssembly plugin builds nothing: `paperboat package install optimization`.
- `simplicial toolkit install <name> --path <folder> --plugin <file>` installs from a folder with a plugin you give.
- Toolkits install per user, in `$PAPERBOAT_HOME/toolkits`.

## If it doesn't work

- *CMake or a compiler is missing*: run the command the message gives, then install again. The table below lists them.
- A package's toolkit failed this way waits: `paperboat package doctor --fix` installs it once the tools are there.
- *Only the host can install or remove toolkits*: ask the host of the shared hub.
- *This station needs it*: a toolkit the station uses cannot be removed.

## See also

- [[reference/blocks]]
- [[guides/write/save-a-subsystem]]
- [[technical/toolkit-plugins]]
