# Write stations

A station is what a flow simulates: a `descriptor.toml`, a `station.toml` and the code for what only your domain has. Write one in C++, Python or Julia, or make it from a Modelica model.

> [!note] Picture: simplicial-stations-tank
> **Shows:** a station written in Python and its flow: the tank drawn by its code, the Tank block on the canvas.
> **State:** the station `tank` of [[guides/stations/write-a-python-station]], in Commander, run once.
> **Labels:** 1 the object the station draws, 2 the block it adds
> **Crop:** the Station and Flow panels side by side.
> **Alt:** A water tank in 3D at the left, and at the right a flow with a block called Tank.
> **Caption:** A station brings its own objects and its own blocks. This one is a water tank in Python.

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

**Concepts**

- [[concepts/flows-and-stations|Flows and stations]]: what a station holds.

**Reference**

- [[reference/station-files|Station files]]: station.toml, descriptor.toml and .pst.
- [[reference/cpp-api|C++ API]]: the classes and calls.
- [[reference/python-julia-api|Python and Julia API]]: definitions and engine calls.

## See also

- [[concepts/flows-and-stations]]
- [[reference/station-files]]
- [[reference/cpp-api]]
