# Run a flow from the terminal

A saved flow runs without a window too. That is the way to try many values in a script, to run a flow on a computer without a screen, or to check in a test that a model still behaves.

This page uses the motor of [[getting-started|Getting started]] with its gains in two [[guides/write/use-variables|variables]]: `kp`, and `ki` with the formula `kp / 0.5`.

![[motor-gains.psf]]

*`motor-gains.psf`: a controller holds a motor at 100 rad/s.*

## Run it once

Save the flow, open a terminal in its folder and type:

```sh
paperboat run motor-gains.psf --results runs/motor.pbr
```

It prints three lines: where it ran, how the run ended, and where the results are.

```text
simplicial running paperboat-scratchpad on ws://localhost:51302
[scratchpad] {"integrated":"clock","run":"run-1","status":"done","type":"run.finished"}
results: /home/mei/flows/runs/motor.pbr
```

The flow runs on its own station, with the [[guides/run/change-run-settings|run settings]] it was saved with. The folder `runs` is made if it isn't there. Without `--results` the run is only checked: you learn whether it ended well.

## Look at the results

The results file holds every sample. Simplicial opens it with a [[guides/see-results/record-and-play-signals|From series]] block, and Julia code reads it in [Julix](pb:julix/index) or in a [Malachite](pb:malachite/index) note. It is a zip archive with plain tables in it, so any program can get at the numbers:

```sh
unzip -p runs/motor.pbr tables/main.csv
```

```text
t,speed.a,speed.b
0,0,0
0.01,0,0
0.02,0,0
```

There is one column for each input of the Scope, which has the name `speed` in this flow: `speed.a` is the wanted speed and `speed.b` the speed of the motor. A Scope that you added in the window is called `scope-1`.

## Try many values in a script

A flow file is text in the JSON format, so a script can put another value into it and run it again. This one tries three gains and prints the highest speed of each run:

```python
import csv, io, json, subprocess, zipfile

flow = json.load(open("motor-gains.psf"))
for kp in (0.1, 0.2, 0.4):
    flow["variables"][0]["value"] = kp
    with open("try.psf", "w") as file:
        json.dump(flow, file)
    results = f"runs/kp-{kp}.pbr"
    command = ["paperboat", "run", "try.psf", "--results", results]
    subprocess.run(command, check=True, capture_output=True)
    with zipfile.ZipFile(results) as z:
        rows = csv.DictReader(io.StringIO(z.read("tables/main.csv").decode()))
        print(kp, round(max(float(row["speed.b"]) for row in rows), 1))
```

```text
0.1 101.7
0.2 112.0
0.4 125.9
```

The stronger the controller, the further the motor shoots over 100 rad/s. The three runs together take two or three seconds.

## Check a run in a test

The command ends with the exit code 0 when the run went to its end, and with 1 when it failed. A failed run prints the reason, and its results file holds the log and the samples up to that point:

```text
[scratchpad] {"level":"error","node":"controller","text":"controller: invalid variables: controller.ki: unknown variable \"ki\" (kp?)","type":"log"}
[scratchpad] {"run":"run-1","status":"failed","type":"run.finished"}
```

With `--verbose` you see every message of the run, also the samples.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| The command never ends | The length of the flow is 0, so it runs until you stop it with {kbd}`Ctrl C`. Set a length in the [[guides/run/change-run-settings\|run settings]]. |
| *edge refers to an unknown node*, or *unknown variable* for a param of a subsystem | A subsystem that is linked to a file, or has params of its own, runs in the window only. **Unlink** it, or run the flow in the window. |
| *station "…" not found* | The flow belongs to a station that isn't on this computer. [[guides/organise/open-a-flow-on-its-station\|Open a flow on its station]] says where Simplicial looks. |

## See also

- **Topics:** [[guides/see-results/save-results|Save results to a file]], [[guides/run/change-run-settings|Change the run settings]]
- **Reference:** [[reference/commands|Commands]], [[reference/formats|File formats]]
