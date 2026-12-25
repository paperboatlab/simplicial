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
simplicial running paperboat-scratchpad on ws://localhost:51301
[scratchpad] {"integrated":"clock","keys":false,"run":"run-1","status":"done","type":"run.finished"}
results: /home/mei/flows/runs/motor.pbr
```

The flow runs on its own station, with the [[guides/run/change-run-settings|run settings]] it was saved with. The folder `runs` is made if it isn't there. Without `--results` the run is only checked: you learn whether it ended well.

A subsystem that is linked to a [[guides/write/save-a-subsystem|`.pss` file]] is read from that file, as in the window.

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

## Give a variable another value

`--var` sets a variable for this run. The file stays as it is:

```sh
paperboat run motor-gains.psf --var kp=0.4 --results runs/strong.pbr
```

`ki` changes with it, because its formula is computed from `kp`. Write `--var` once for each variable you set. A variable of the flow's station can be set in the same way.

In place of a flow you can name a station and add `--run`. The command then runs the starting flow of the station once, and takes `--var` and `--results` too. This doubles the length of the pole in a copy of the example [[guides/write/open-an-example|02 Cart-Pole]]:

```sh
paperboat run 02-cart-pole-cpp --run --var pole_length=2 --results runs/long-pole.pbr
```

## Try many values in a script

With `--var`, a script can run the same flow again and again. This one tries three gains and prints the highest speed of each run:

```python
import csv, io, subprocess, zipfile

for kp in (0.1, 0.2, 0.4):
    results = f"runs/kp-{kp}.pbr"
    command = ["paperboat", "run", "motor-gains.psf",
               "--var", f"kp={kp}", "--results", results]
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

The stronger the controller, the further the motor shoots over 100 rad/s. The three runs together take a few seconds.

A value that isn't in a variable is changed in the file: a flow is text in the JSON format, so the script can read it, change it, and write it under another name.

## Check a run in a test

The command ends with the exit code 0 when the run went to its end, with 1 when it failed or when the flow or its station can't be found, and with 2 when an option, a variable or a parameter doesn't exist. A failed run prints the reason, and its results file holds the log and the samples up to that point:

```text
[scratchpad] {"level":"error","node":"controller","text":"controller: invalid variables: controller.ki: unknown variable \"ki\" (kp?)","type":"log"}
[scratchpad] {"keys":false,"run":"run-1","status":"failed","type":"run.finished"}
```

With `--verbose` you see every message of the run, also the samples.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| The command never ends | The length of the flow is **∞**, so it runs until you stop it with {kbd}`Ctrl C`. Set a length in the [[guides/run/change-run-settings\|run settings]]. |
| *run has no option --result (--results?)* | The option doesn't exist. The word in brackets is the one that comes closest. |
| *--var kd: no such variable (kp?)* | Neither the flow nor its station has a variable with this name. |
| `--var` changes nothing | You started a station without `--run`. It keeps its own values then, and the command doesn't say so. Add `--run`, or start the station and change the value under **Variables** in the window. |
| *flow file: motor (transfer_fn) has no parameter "nun" (num?)* | The block **motor** in the file has a param that its type doesn't know. In the window such a flow opens and runs without it. |
| *… isn't in this hub or folder* | The `.pss` file of a subsystem was moved away or deleted. Put it back beside the flow, or open the flow and locate it. |
| *station "…" not found* | The flow belongs to a station that isn't on this computer. [[guides/organise/open-a-flow-on-its-station\|Open a flow on its station]] says where Simplicial looks. |

## See also

- **Topics:** [[guides/see-results/save-results|Save results to a file]], [[guides/run/change-run-settings|Change the run settings]]
- **Reference:** [[reference/commands|Commands]], [[reference/formats|File formats]]
