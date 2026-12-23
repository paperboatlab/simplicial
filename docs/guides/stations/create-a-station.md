# Create a station

Use this to start a station of your own.

1. Run `paperboat new demo --python`, or `--cpp` or `--julia`.
2. Run `paperboat run demo`.
3. Press {kbd}`Ctrl R` in the window.
4. Edit the block in `station.py`, `station.jl` or `domain/blocks.hpp`.
5. Stop the station and run it again.

The new station has a **Scale** block on a starting flow with a Graph and a Display.

## Variations

- `paperboat new` writes `station.toml`, `descriptor.toml`, the domain code, `expected.json` and `.gitignore`. A C++ station also gets `main.cpp` and `CMakeLists.txt`.
- `demo --run` on a built C++ station runs headless and prints each message as one JSON line; it exits 0 when the run is done and 1 when it failed. `--duration`, `--psf` and `--var name=value` change the run.

## If it doesn't work

- The first start of a Python or Julia station pulls the runtime's image, which takes a while.
- A C++ station that does not build: the wait screen's **Show log** has the compiler's words.

## See also

- [[guides/stations/check-a-station]]
- [[reference/station-files]]
