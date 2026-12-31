# Check a station

A station that works in your window today should also work for somebody else tomorrow. `paperboat check` finds out: it starts the station, talks to it as a window would, runs its starting flow and compares the result with the one that you wrote down. Check a station before you pass it on, and after a change that shouldn't alter its results.

The example is the tank of [[guides/stations/write-a-python-station|Write a station in Python]]. In the other languages the check is the same.

## Write down the result

The result that the starting flow should have stands in the file `expected.json`. A new station has one that fits its first flow. For the tank, write the level that the Graph shows at the end:

```json
{
  "run": "station.py",
  "status": "done",
  "signals": { "level": [0.814, 0.001] }
}
```

`level` is the name of the Graph in the flow, 0.814 the last value it shows, and 0.001 how far a run may be from it.

| Entry | What it says |
| --- | --- |
| `run` | The program of the station. Leave it as it is |
| `status` | How the run ends. `"done"` is a run that reaches its end |
| `signals` | The last value of a [[reference/blocks/board/graph\|Graph]] or a [[reference/blocks/board/display\|Display]]. With one number alone, the run must match it to nine decimals |
| `logs` | A list of words. Each must appear in a line of the Console |
| `duration` | The length of this run in seconds, when it should be shorter than the starting flow's |

## Check it

```text
$ paperboat check tank
station "tank" (0.1.0, python):
  [ok] manifest: format 0, descriptor.toml, python (0.09s)
  [ok] catalog: 57 blocks, 1 station objects (4.95s)
  [ok] smoke: protocol smoke test passed on port 18765 (6.24s)
  [ok] golden: expected.json matched (4.57s)
[ok] station verification passed (all steps)
```

Each line is a stage. The first one that fails ends the check and says why.

| Stage | What it tries |
| --- | --- |
| manifest | `station.toml` is complete, and the files that it names are there |
| catalog | `descriptor.toml` uses only blocks and objects that exist |
| smoke | The station starts, runs its flow, refuses a wrong one, and stops when it is told to. The file of every [[guides/stations/draw-a-cad-part\|part that it draws]] can be read |
| golden | The starting flow runs again and ends as `expected.json` says |

A C++ station is compiled first, if its code has changed.

## When a number differs

Suppose somebody corrects the hole of the tank from 0.01 to 0.012 m². The code still runs, but the check fails:

```text
  [FAIL] golden: FAIL tank
      level = 0.566229, expected 0.814 ± 0.001
```

The check can't know which of the two is right. If the new level is what you wanted, write it into `expected.json`. If it surprises you, the change did more than you meant.

## Check less, or a package

`paperboat check tank --fast` reads the two `.toml` files and starts nothing. In a moment it finds a missing file, or a line that can't be read.

`paperboat check tank-0.1.0.pst` checks a station that is [[guides/share/pack-a-station|packed]], as the people who get it have it.

## Tips

- In a script, look at the exit code of the command. It is 0 when everything is right, and 1 when something failed.
- Let the starting flow end in a [[reference/blocks/board/display|Display]] of the number that matters most, such as the largest error. Then `expected.json` watches that number.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *station.toml or toolkit_requirements.toml names the toolkit opnecv, which Paperboat doesn't know* | A name under `toolkits` is misspelt, or there is no toolkit of that name. The page **Add toolkits** of the [[guides/run/install-toolkits\|Toolkits window]] lists those there are. |
| *no signal from result* | `expected.json` names a Graph or Display that the starting flow doesn't have. The file of a new station expects one called `result`. |
| *a run at full speed didn't end in 60 s: it was at 40% of its length. …* | The starting flow has too much to compute for a test. Under `[run]` in `station.toml`, give it a shorter `duration` or a larger `dt`. |
| *the station said nothing for 20 s* | The code of a block doesn't come back, for example from an endless loop or from a file that it waits for. |
| *the file of the mesh pendulum/arm, meshes/arm.stl: it isn't in the station's folder*, or *it is damaged or cut off* | The station draws a part from a file that isn't there or can't be read. [[guides/stations/draw-a-cad-part#keep-the-files-in-the-station\|Draw a CAD part]] says where it has to lie. Export a damaged one again. |
| *waiting for the python runtime: Paperboat is downloading its image* | The station needs a Python or Julia that isn't on this computer yet. The check goes on when it is there. |
| *the python runtime didn't start: …* | Paperboat couldn't start Python or Julia, so none of your code has run. [[troubleshooting#stations\|Troubleshooting]] says what to look at. |
| *no python3 was found* | The last two stages need Python 3 on your computer. Install it. |
| *station failed to start* | Start the station with `paperboat run tank`. The terminal says more. |

## See also

- **Topics:** [[guides/share/pack-a-station|Pack a station]], [[guides/run/run-from-the-command-line|Run a flow from the terminal]]
- **Reference:** [[reference/station-files|Station files]], [[reference/commands|Commands]]
