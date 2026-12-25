# Write stations

Bring your own plant, machine or program into Simplicial.

A station adds what the built-in blocks don't have: *blocks* that compute what you write, and *objects* with a state of their own, such as a tank with a level, which the Station page can draw in 3D, with parts from CAD files if you like. It is a folder with two short text files and some code. `station.toml` says what the station is called and how it runs. `descriptor.toml` lists its blocks and objects, its variables, and the flow that a new file starts with. The code says what each block and object does.

You write the code in Python, Julia or C++, or let Articula write it from a Modelica model. The pages below take you from an empty folder to a file that others open like a document. Those on the languages build the same plant, a valve and a water tank, so you can compare them before you choose.

> [!note] Picture: simplicial-stations-tank
> **Shows:** a station written in Python and its flow: the tank drawn by its code, the blocks Valve and Tank on the canvas.
> **State:** the station `tank` of [[guides/stations/write-a-python-station]], made with the code of that page, in the view Commander, run once.
> **Place:** Also in `guides/stations/write-a-python-station.md`, section *Run it*, after its first paragraph.
> **Labels:** 1 the object the station draws, 2 the block it adds
> **Crop:** the Station and Flow panels side by side.
> **Alt:** A water tank in 3D at the left, and at the right a flow with the blocks Valve and Tank.
> **Caption:** A station written in Python: it draws a water tank (1) and adds a block for it to the flow (2).

## Topics

### Write a station

```toctree hidden
[[guides/stations/create-a-station]]
[[guides/stations/write-a-python-station]]
[[guides/stations/write-a-julia-station]]
[[guides/stations/write-a-cpp-station]]
[[guides/stations/make-a-station-from-modelica]]
[[guides/stations/draw-a-cad-part]]
```

- [[guides/stations/create-a-station|Create a station]]: make a station that runs with one command, and see what each of its files does
- [[guides/stations/write-a-python-station|Write a station in Python]]: a valve and a tank, with NumPy and SciPy at hand
- [[guides/stations/write-a-julia-station|Write a station in Julia]]: the same plant, for those who work in Julia
- [[guides/stations/write-a-cpp-station|Write a station in C++]]: the same plant, compiled, for long runs and short steps
- [[guides/stations/make-a-station-from-modelica|Make a station from a Modelica model]]: the same plant from its equations alone, without code
- [[guides/stations/draw-a-cad-part|Draw a CAD part]]: a part from an STL, OBJ, PLY or GLB file on the Station page, which moves with the run

### Check it and pass it on

```toctree hidden
[[guides/stations/check-a-station]]
[[guides/share/pack-a-station]]
```

- [[guides/stations/check-a-station|Check a station]]: find out whether it still works, and whether its results are still right
- [[guides/share/pack-a-station|Pack a station]]: make one file that others open like a document

## Commands

| Command | Description |
| --- | --- |
| `paperboat new <name> --python` | Make a station folder that runs. Also `--julia` and `--cpp` |
| `paperboat run <name>` | Start the station in the terminal, compiling it first if it is in C++. A window can then choose it |
| `paperboat open <flow.psf>` | Open a flow on its station, starting the station if it doesn't run |
| `paperboat check <name>` | Check its files and run its starting flow against known results |
| `paperboat pack <name>` | Make one `.pst` file of it |

## Examples

| Example | What it shows |
| --- | --- |
| [[tutorials/python-tank-station\|Make a tank station in Python]] | A tank with its equation and its picture in 3D, and a controller for the level |
| [[tutorials/index#examples\|01 Smart Thermostat]] | A room with equations and a heater, in Python |
| [[tutorials/index#examples\|02 Cart-Pole]] | An object with equations of motion, in C++ |

## Related information

- [[concepts/flows-and-stations|Flows and stations]]: what belongs in a station and what in a flow
- [[reference/station-files|Station files]]: every entry of `station.toml` and `descriptor.toml`
- [[reference/cpp-api|C++ API]], [[reference/python-julia-api|Python and Julia API]]: every class and call
