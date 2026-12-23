# Install a toolkit

Use this when a block you need is in an optional toolkit.

1. Choose {menu}`Run > Toolkits…`.
2. Find the toolkit in the registry.
3. Add it.
4. Watch the Console.
5. Press **Restart station**.

The toolkit's blocks show in the Block library.

## When a toolkit changes

A toolkit installed, updated or removed while a station runs is announced, with **Restart station** and **Later**: the station runs the old blocks until it restarts. A removed toolkit that the station needs is reported as missing. A station that does not use the toolkit needs no restart.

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

> [!note] Picture: simplicial-install-toolkits-window
> **Shows:** the Toolkits window with one toolkit installed and the others of the index below it.
> **State:** a new flow without a station; the toolkit control installed (with optimization, which it needs); {menu}`Run > Toolkits…` open.
> **Labels:** 1 an installed toolkit, 2 a toolkit to install, 3 Restart station
> **Crop:** the dialog.
> **Alt:** A list of installed toolkits and below it the toolkits of the index with their versions.
> **Caption:** Installed toolkits come first, those you can add below them.

## Variations

- From a terminal: `simplicial toolkit install control`.
- A toolkit with a WebAssembly plugin builds nothing: `paperboat package install optimization`.
- `simplicial toolkit install <name> --path <folder> --plugin <file>` installs from a folder with a plugin you give.
- Toolkits install per user, in `$PAPERBOAT_HOME/toolkits`.
- An installed toolkit shows **Update** when a newer release is out. The registry offers each toolkit at a pinned release or `dev`.
- The Toolkits window and `simplicial toolkit install` build a native plugin; they fetch no WebAssembly plugin. `paperboat package install` does. `simplicial toolkit list --json` says which each one has, `wasm` or `native`.
- A native plugin serves the scratchpad, Python and Julia stations and C++ stations that run natively. A C++ station's module takes the toolkit from Paperboat's build image.
- `paperboat addon add toolkit <folder or git URL>` installs one too. A toolkit from a package keeps the package's version; one from your own folder shows *local*, and `simplicial update` leaves it as it is.
- In a WebAssembly toolkit, `qp` and `lp` run; `nlp` needs Ipopt, which is not there. A Python or Julia station gives such blocks its folder to read and `output/` to write.

## If it doesn't work

- *CMake or a compiler is missing*: run the command the message gives, then install again. The table below lists them.
- A package's toolkit failed this way waits: `paperboat package doctor --fix` installs it once the tools are there.
- *Only the host can install or remove toolkits*: ask the host of the shared hub.
- *This station needs it*: a toolkit the station uses cannot be removed.

## See also

- [[reference/blocks/index|Blocks]]
- [[guides/write/save-a-subsystem]]
- [[technical/toolkit-plugins]]
