# Work with other apps

A flow is a file in a folder, and the other Paperboat apps open the same folder. Julix computes the gains of a controller, Articula turns a model into the machine that it drives, and a note in Malachite shows the flow beside what you found out with it.

![[diagrams/with-other-apps-1.diagram.svg]]

*What Simplicial takes from the other apps, and what it gives them.*

## Go to another app

{kbd}`Alt A` lists the other apps. The one you choose opens on the same folder or [hub](pb:paperboat/concepts/hubs), and {kbd}`Alt ←` takes you back. [[guides/organise/manage-files|Show files]] lists the files of all apps: click a script or a note, and Simplicial shows it, with a key that opens it in its own app. [Switch to another app](pb:paperboat/guides/organise/switch-app) has more on this.

## Compute the gains in Julix

Julix runs scripts in the language Julia. This one takes the motor of [[getting-started|Get started]] and works out the two gains of its controller from the damping you want:

```julia
gain = 20          # speed of the motor in rad/s for each volt
slow = 0.5         # its two time constants in s
fast = 0.1
ζ = 0.7            # the damping

kp = slow / (4ζ^2 * fast * gain)
ki = kp / slow
```

```text
0.2551020408163266
```

While Julix is open on the same computer, Simplicial lists the variables of its session in the **Variables** card, under **From Julix**. Open `motor-speed.psf`, type `kp` and `ki` into the PID in place of its numbers, and run the flow:

> [!note] Picture: simplicial-with-other-apps-from-julix
> **Shows:** the variables of Julix in Simplicial, and the PID that uses two of them.
> **State:** the hub **Furuta Lab** open in Julix and in Simplicial; the script above run in Julix; `motor-speed.psf` (beside [[getting-started]]) on the canvas, its PID unfolded with `kp` and `ki` typed into the params of the same names; run once.
> **Crop:** the PID with the blocks beside it, and the Variables card.
> **Alt:** A PID with kp and ki in its params, and a list of five variables under From Julix.
> **Caption:** The PID takes its gains from the session in Julix.

The motor passes its target by 4.6 %, which is what the theory says for a damping of 0.7. For a motor that doesn't overshoot, set `ζ` to `1`, run the script again, and then the flow.

- Numbers, `true` and `false`, lines of text, and vectors and matrices up to 4096 values come over. A vector becomes a matrix with one column.
- `t`, `pi` and `e` stay in Julix, because a flow has its own. So do names with letters outside a to z, such as `ζ`.
- When the flow has a variable of the same name, the flow's own counts. With two Julix windows, the later run counts.
- Each run of the flow takes the values that Julix has when it starts.

The values aren't saved in the flow, and they go when you close Julix or restart Julia. To keep them, give the flow [[guides/write/use-variables|variables]] of its own with the same names.

## Read a run in Julix

Save the run with {kbd}`Ctrl Alt S` as `runs/motor-speed.pbr`. A script in the folder above `runs` reads the file:

```julia
using JulixBase

r = load_results("runs/motor-speed.pbr")
speed = r["speed.b"]
println("highest speed: ", round(maximum(speed.value); digits = 1), " rad/s")
```

```text
highest speed: 104.6 rad/s
```

`speed.b` is the second input of the Scope `speed`. [Save results](pb:julix/guides/share/save-results) in the Julix guide goes on from here, and shows how a script writes such a file. A flow plays its signals: [[guides/see-results/record-and-play-signals|Record and play back signals]].

To try a hundred gains, let the script run the flow as well: [Run a flow on a station](pb:julix/guides/run/run-a-flow).

## Drive a model from Articula

Articula is the app for models of machines, written in the language Modelica or drawn from parts such as motors, springs and tanks. It exports a model as a station, and its inputs and outputs become the ports of a block. [[guides/stations/make-a-station-from-modelica|Make a station from a Modelica model]] does this with a water tank.

While you still work on the model, choose **Start in Simplicial** in Articula. It opens the model here without a file.

## Show a flow in a note

In a note in Malachite, the line `![[motor-speed.psf]]` draws the flow with its blocks and wires. The drawing follows each change that you save, and its key **Open in Simplicial** brings you back here. Add the name of a [[guides/write/group-blocks|group]] to draw that part alone. `![[motor-subsystem.psf#Speed controller]]` looks like this:

![[guides/write/motor-subsystem.psf#Speed controller]]

For the curves, choose **CSV, all** in the menu {menu}`⋯` of a Scope, and write the name of that file into the note in the same way. [Show results in a note](pb:malachite/guides/see-results/show-results-in-a-note) has more ways, also for results files.

If the folder is a hub, Malachite also keeps the earlier versions of your flows: [Go back to an earlier version](pb:paperboat/guides/hubs/history).

## Which file goes where

| File | Comes from | Goes to |
| --- | --- | --- |
| `motor-speed.psf` | Simplicial | A note in Malachite, a script in Julix |
| `runs/motor-speed.pbr` | **Save results…** | A script in Julix, a cell of a note, another flow |
| `motor-speed.csv` | **CSV, all** at a Scope | A note in Malachite, a spreadsheet |
| `stations/tank.pst` | Articula, or a [[guides/share/pack-a-station\|station you packed]] | A flow, a script in Julix |
| `push.pbr` | `save_results` in a script | The block [[reference/blocks/base/from_series\|From series]] |

## What Paperboat does for Simplicial

Paperboat installs Simplicial and keeps it up to date. It also has the hubs, the packages and the toolkits, and it runs the Python or Julia of the stations that are written in them. {menu}`Run > Manage runtimes…` opens the page of the Launcher that shows these languages: [Manage runtimes](pb:paperboat/guides/launcher/runtimes).

When somebody installs a toolkit in the Launcher or in a terminal while your station runs, Simplicial tells you. If the station uses the toolkit, the message has the key **Restart station**, which loads it.

## See also

- **Topics:** [[guides/write/use-variables|Use variables]], [[guides/see-results/save-results|Save results to a file]], [Work across apps](pb:paperboat/workflows/index)
- **Reference:** [What goes from app to app](pb:paperboat/with-other-apps)
- **Other guides:** [Articula](pb:articula/index), [Julix](pb:julix/index), [Malachite](pb:malachite/index)
