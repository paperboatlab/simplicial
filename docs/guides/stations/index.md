# Write stations

Bring your own plant, machine or program into Simplicial.

A station adds what the built-in blocks don't have: *blocks* that compute what you write, and *objects* with a state of their own, such as a tank with a level, which the Station page can draw in 3D. It is a folder with two short text files and some code. `station.toml` says what the station is called and how it runs. `descriptor.toml` lists its blocks and objects, its variables, and the flow that a new file starts with. The code says what each block and object does.

You write the code in C++, Python or Julia, or let Articula write it from a Modelica model. The pages on the three languages make the same water tank, so you can compare them. A finished station packs into one file that others open like a document.

> [!note] Picture: simplicial-stations-tank
> **Shows:** a station written in Python and its flow: the tank drawn by its code, the Tank block on the canvas.
> **State:** the station `tank` of [[guides/stations/write-a-python-station]], in the view Commander, run once.
> **Labels:** 1 the object the station draws, 2 the block it adds
> **Crop:** the Station and Flow panels side by side.
> **Alt:** A water tank in 3D at the left, and at the right a flow with a block called Tank.
> **Caption:** A station written in Python: it draws a water tank (1) and adds a block for it to the flow (2).

## Topics

### Write a station

```toctree
[[guides/stations/create-a-station]]
[[guides/stations/write-a-cpp-station]]
[[guides/stations/write-a-python-station]]
[[guides/stations/write-a-julia-station]]
[[guides/stations/make-a-station-from-modelica]]
```

### Check it and pass it on

```toctree
[[guides/stations/check-a-station]]
[[guides/share/pack-a-station]]
```

## Commands

| Command | Description |
| --- | --- |
| `paperboat new <name> --python` | Make a station folder that runs. Also `--cpp` and `--julia` |
| `paperboat run <name>` | Build the station if needed, start it and open it |
| `paperboat check <name>` | Check its files and run its starting flow against known results |
| `paperboat pack <name>` | Make one `.pst` file of it |

## Examples

| Example | What it shows |
| --- | --- |
| [[tutorials/python-tank-station\|Make a tank station in Python]] | A block, an object and a scene, step by step |
| [[tutorials/index#examples\|01 Smart Thermostat]] | A room with equations and a heater, in Python |
| [[tutorials/index#examples\|02 Cart-Pole]] | An object with equations of motion, in C++ |

## Related information

- [[concepts/flows-and-stations|Flows and stations]]: what belongs in a station and what in a flow
- [[reference/station-files|Station files]]: every entry of `station.toml` and `descriptor.toml`
- [[reference/cpp-api|C++ API]], [[reference/python-julia-api|Python and Julia API]]: every class and call
