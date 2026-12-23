# Make a tank station in Python

You will make a station with one block of your own, a water tank, fill it and watch the level. You need Podman or Docker for the Python runtime, or Simplicial runs it as a process on your computer.

## 1. Make the station

```sh
paperboat new tank --python
```

## 2. Write the block

Replace the class and the registration in `tank/station.py` with these. The level rises with the inflow and drains in proportion to itself.

```python
import paperboat_runtime as pb

class Tank:
    def __init__(self, drain=0.5):
        self.drain = drain
        self.level = 0.0

    def step(self, ctx, inputs):
        inflow = inputs.get("inflow", 0.0)
        self.level += ctx["dt"] * (inflow - self.drain * self.level)
        return {"level": self.level}

pb.register("tank", Tank, definition={
    "label": "Tank", "inputs": ["inflow"], "outputs": ["level"], "params": {"drain": 0.5},
})
```

## 3. Change the starting flow

In `tank/descriptor.toml`, replace the `[graph]` table:

```toml
[graph]
nodes = [
  { id = "inflow", type = "constant", params = { value = 1 }, pos = [0, 0] },
  { id = "tank", type = "tank", pos = [250, 0] },
  { id = "plot", type = "graph", pos = [500, 0] },
]
edges = [
  { from = ["inflow", "y"], to = ["tank", "inflow"] },
  { from = ["tank", "level"], to = ["plot", "in"] },
]
```

## 4. Run it

1. Run `paperboat run tank`.
2. Press {kbd}`Ctrl R` in the window.

The level climbs from 0 towards 2, which is the inflow divided by the drain. The run lasts 5 s, so it gets most of the way, to about 1.84.

Every run starts with an empty tank, because every run makes a new `Tank`.

## 5. Try a change

1. Set the Tank's `drain` to `1` and run again. The level settles near 1.
2. Replace the Number with a **Step** and run again.

The old golden result in `expected.json` no longer matches, so update it before you use `paperboat check tank`.

> [!note] Picture: simplicial-python-tank-station-flow
> **Shows:** the finished tank station after a run: the tank in 3D with its water, and the flow that fills it.
> **State:** the station `tank` of this tutorial at its end, in Commander; run once; the replay paused when the tank is about half full.
> **Labels:** 1 the tank, 2 its block, 3 the level over time
> **Crop:** the whole window.
> **Alt:** A water tank in 3D, a flow with a Tank block and the plot of its level.
> **Caption:** The station you make on this page: a tank that fills, drawn by your own code.

## See also

- [[guides/stations/write-a-python-station]]
- [[reference/python-julia-api]]
