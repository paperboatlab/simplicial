# Pack a station

Use this to make one file of a station that others can open.

1. Check the station with `paperboat check <folder>`.
2. Pack it with `paperboat pack <folder>`.
3. Give the `.pst` file to others.

The `.pst` file opens with {menu}`File > Open file…` or **Open .pst…**.

## Variations

- Add a `.paperboatignore` file to leave files out.
- A C++ station's package holds a WebAssembly module. Packing builds it, with Podman or Docker.

## If it doesn't work

- The pack stops while building the module: start Podman or Docker.
- An FMU station does not run from a package.

## See also

- [[reference/station-files]]
- [[guides/stations/check-a-station]]
