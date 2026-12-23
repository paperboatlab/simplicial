# Write a station in Python

Use this when your blocks are easiest to write in Python.

1. Run `paperboat new demo --python`.
2. Write a class in `station.py`.
3. Register it with a type name and a definition.
4. Use that type in `descriptor.toml`.
5. Add the packages you need: `paperboat package add python numpy`.
6. Run `paperboat run demo`.

The block is in the palette, and the Console shows what your code logs.

## A block

```python
import paperboat_runtime as pb

class Scale:
    def __init__(self, gain=2.0):          # the params, as keywords
        self.gain = gain

    def step(self, ctx, inputs):           # once per pass of the clock
        return {"y": self.gain * inputs.get("u", 0.0)}

pb.register("scale", Scale, definition={
    "label": "Scale", "inputs": ["u"], "outputs": ["y"], "params": {"gain": 2.0},
})
```

Stopping the station ends its runtime, so the next start loads edited code.

## Variations

- The file imports the station's other modules; its folder is on `sys.path`.
- The code runs in a `python@3.12` runtime, in a container (Podman, then Docker) with no network and a read-only root. With no container backend it runs as a process on your computer.
- On a Mac the code runs in containers. Podman and Colima are tested. Docker Desktop is not.

## If it doesn't work

- An error in your code fails the run with its message and the block's id. The traceback is in the station's output, and the station keeps going.
- `print` goes to the runtime's log: `paperboat runtime logs <instance>`.
- On a Mac, if no container starts, run `paperboat runtime machine init`.

## See also

- [[reference/python-julia-api]]
- [[reference/station-files]]
- [[guides/stations/check-a-station]]
