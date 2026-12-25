# Create a station

One command makes a station that works: a folder with a little code, a block of its own and a flow that uses it. From there you change it, step by step, into the plant or the program you want. This page makes a station in Python, starts it and changes its block.

> [!note] Picture: simplicial-create-a-station-first-run
> **Shows:** a station fresh from `paperboat new`, after its first run.
> **State:** `paperboat new demo --python`, then `paperboat run demo`; the station chosen in Simplicial; run once; the view Commander.
> **Labels:** 1 the block of the station, 2 its result
> **Crop:** the Flow and the Board, without the Station and the Variables.
> **Alt:** A flow with a Sine, a Number and two blocks called Scale, and below it a wave and the number 6.
> **Caption:** The block **Scale** (1) belongs to the station. It doubles what comes in, so 3 becomes 6 (2).

## Make the folder

Go to the folder that should hold the station, in a terminal, and type:

```sh
paperboat new demo --python
```

A name starts with a small letter and has small letters, digits, `-` and `_`. The option says which language you write in:

| Option | Language | Good to know |
| --- | --- | --- |
| `--python` | [[guides/stations/write-a-python-station\|Python]] | The code runs in Paperboat's own Python, a [runtime](pb:paperboat/concepts/runtimes) that is downloaded at the first start |
| `--julia` | [[guides/stations/write-a-julia-station\|Julia]] | The same with Paperboat's Julia |
| `--cpp` | [[guides/stations/write-a-cpp-station\|C++]] | The fastest. Paperboat compiles it in a container, so you need Podman or Docker, but no compiler |

## Start it

```text
$ paperboat run demo
simplicial running station.py (python) on ws://localhost:51312
[demo] starting the python runtime…
[demo] python 3.12.16 on podman (pb-python-3-12-27edcf771b9c-1137bd-b)
[demo] simplicial station (demo) on ws://localhost:51312
```

The station runs now, and waits for a window. Leave the terminal open: when your code has a mistake, the reason appears there. {kbd}`Ctrl C` stops the station.

Open Simplicial and choose **demo** under **Choose a station**. In a window that is open already, the list is in {menu}`Run > Choose a station…`. The flow that the station starts with appears. Press {kbd}`Ctrl R`, and the wave comes out of Scale twice as high. The Display shows 6.

## What is in the folder

| File | What it says |
| --- | --- |
| `station.py` | What the blocks and objects of the station do |
| `descriptor.toml` | What the window shows: blocks, objects, variables and the flow to start with |
| `station.toml` | Name, version and language, and the length and the step of a run |
| `expected.json` | The result that the flow should have, for [[guides/stations/check-a-station\|a check]] |

A Julia station has `station.jl` in place of `station.py`. A C++ station has `main.cpp`, `domain/blocks.hpp` with the blocks, and `CMakeLists.txt`. [[reference/station-files|Station files]] explains every entry of the two `.toml` files.

## Change the block

Give Scale a second setting, an offset that it adds to the result. In `station.py`, change the class and what is registered:

```python
class Scale:
    def __init__(self, gain=2.0, offset=0.0):
        self.gain = gain
        self.offset = offset

    def step(self, ctx, inputs):
        return {"y": self.gain * inputs.get("u", 0.0) + self.offset}


pb.register("scale", Scale, definition={
    "label": "Scale",
    "description": "Multiplies its input by a gain and adds an offset.",
    "inputs": ["u"],
    "outputs": ["y"],
    "params": {"gain": 2.0, "offset": 0.0},
})
```

A station reads its code when it starts. Save the file and choose {menu}`Run > Restart station`. The window stays, and both Scale blocks have the setting **offset** now. Set it to `1` on the lower one and run again: the Display shows 7.

That is how you work on a station: change the code, restart the station, run the flow. After a change in one of the `.toml` files it is the same. Only C++ code asks for more: it has to be compiled first, and `paperboat run demo` does that when you type it again.

A mistake in the code stops the station, and the terminal names the line. Correct it, start the station with `paperboat run demo` again, and open your flow again.

## Keep your flows beside it

The flow that a station starts with is part of `descriptor.toml`, and everybody who opens the station begins with it. Your own flows are files. Save them in the station's folder with {kbd}`Ctrl S`, for example as `demo/loud.psf`. From then on, this opens the flow and its station together:

```sh
paperboat open demo/loud.psf
```

It uses the station that runs in your terminal. If none does, it starts one.

You can also do without the terminal. Press {kbd}`Ctrl Shift O` and choose the folder `demo`: the window goes to its station. After you changed the code, a notification asks for it with **Start station**, because Simplicial never runs new code by itself. If the code has a mistake, the window gives the reason, and **Show log** has the rest.

## Tips

- Every new station gets the port 51312, and a station that starts there stops the one before. To run two at the same time, give one of them another `port` in `station.toml`, from 51302 to 51311.
- The examples of Simplicial are stations like this one. [[guides/write/open-an-example|Copy an example]] that is close to what you want and change it.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *… is not empty: … never overwrites files* | There is a folder of that name already. Choose another name. |
| The first start takes some minutes | Paperboat downloads Python or Julia, or the container that compiles C++. This happens once. |
| The station isn't in the list | It has stopped, and its terminal says why. Start it and press **Look again**. |
| *Simplicial stopped … another server answers at its address now* | You ended the station in the terminal and started it again. Press **Reload** and open your flow again. |

## See also

- **Topics:** [[guides/stations/write-a-python-station|Write a station in Python]], [[guides/stations/check-a-station|Check a station]]
- **Tutorials:** [[tutorials/python-tank-station|Make a tank station in Python]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]]
- **Reference:** [[reference/station-files|Station files]]
