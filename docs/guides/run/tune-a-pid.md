# Tune a PID

**Tune** finds the gains of a [[reference/blocks/continuous/pid|PID]] from two questions: how fast should the loop be, and how calm? A window over the Flow shows at once what the loop would do with new gains, beside what it does with the present ones. Nothing changes in the flow until you press **Apply**.

> [!note] Picture: simplicial-tune-a-pid-window
> **Shows:** the Tune window over the motor's flow, with the present answer and a faster one side by side.
> **State:** a copy of the example `ctl-01-motor-speed`, `motor-speed.psf` open; the PID picked, **Tune**; **PID** chosen; **Speed** and **Damping** moved right until **tuned** reads 0.2 s, 11 %, 0.85 s, 0.068, 73°.
> **Labels:** 1 the line *Plant*, 2 the two plots, 3 the sliders, 4 the table, 5 **Apply**.
> **Crop:** the Tune window.
> **Alt:** The Tune window of the block pi: the plant, two plots with the present and the new answer, two sliders, a table and the key Apply.
> **Caption:** The plant (1), how the loop answers now and tuned (2), how fast and how calm (3), the numbers (4), and **Apply** (5).

## Open the window

Click the PID on the Flow, and press **Tune** in the bar above it. The card of the block has a key **tune** as well, and {kbd}`Ctrl K` finds **Tune a PID**, for the PID you picked or for the only one in the flow.

The window lies over the Flow. You can still move, zoom and edit the canvas under it, and {kbd}`Esc` closes it.

## Tune a loop that Simplicial reads

Simplicial can work out what the PID drives, the *plant*, from the blocks in its loop, as long as they are linear. The speed of a DC motor is such a plant. Take the example **Control 01 Motor Speed**:

1. [[guides/run/install-toolkits|Install the toolkit]] `control`, which the flow uses for one block.
2. An example is read-only, so make a copy, and open its flow. In a terminal, in a folder of yours:

```sh
paperboat example copy simplicial/ctl-01-motor-speed --to .
paperboat open ctl-01-motor-speed/motor-speed.psf
```

3. Click the PID and press **Tune**.

The window has the title **Tune** with the name of the block, `pi`, and reads *Plant 2 / (s² + 12s + 20.02), read from the flow*. Below it are two plots. The upper one, `shaft`, is the speed of the motor, the lower one, `pi`, is what the PID gives, in volts. In both, first the target jumps, and later a *load* comes: a push against the PID, added to what it gives. The example's gains are already good ones, so the columns **now** and **tuned** say the same, and **Apply** is grey.

| Row | What it says |
| --- | --- |
| **90 % after** | How long after the jump the speed is at 90 % of it |
| **Overshoot** | How far it goes past the target, in percent of the jump |
| **Settled after** | When it stays within 2 % of the target |
| **Drop under load** | How far the load takes it off |
| **Phase margin** | How far the loop is from swinging for ever, in degrees |

Choose **PID** to add a derivative. Move **Speed** to the right until **90 % after** reads about 0.2 s, then **Damping** to the right. The table and the foot of the window follow while you drag:

| | now | tuned |
| --- | --- | --- |
| **90 % after** | 0.3 s | 0.2 s |
| **Overshoot** | 8.9 % | 11 % |
| **Settled after** | 0.76 s | 0.85 s |
| **Drop under load** | 0.1 | 0.068 |
| **Phase margin** | 60° | 73° |
| Gains | `kp` 32.4, `ki` 66.7 | `kp` 53.1, `ki` 186, `kd` 3.79 |

The motor reaches the new speed sooner and loses a third less to the load, for a little more overshoot. Press **Apply**. The gains go into the PID, and {kbd}`Ctrl Z` takes them all back in one step. A run of the flow with the new gains gives what the window said: the speed is at 90 % after 0.2 s and goes 11 % past.

## What the two sliders are

**Speed** is the frequency where the loop's gain crosses 1, in rad/s. **Damping** is the phase margin at that frequency, in degrees. On a stable loop both start where the present gains put them, so nothing jumps when you open the window. A loop that isn't stable starts at a speed that Simplicial picks, with 60°.

**PI** has no derivative, **PID** has one. A PID that has all three gains in a stable loop keeps the ratio of its integral to its derivative time. Otherwise the integral time is four times the derivative time. Where a **PI** can't have the margin you ask at the speed you ask, its `ki` goes to 0, and **Phase margin** shows what it gets: go slower, or take a **PID**.

The loop that is tuned is the one that closes round this PID. A loop inside it stays closed, and one outside it is open at this PID's set point. The PID's limits, filter and anti-windup count. A Saturation or a Clamp in the loop is taken as never reached, and a dead time is counted exactly.

## Measure a plant that can't be read

A tank that drains by the square root of its level isn't linear, and real hardware has no equation in the flow at all. The PID then measures what it drives. The example **Control 03 Tank Level** has such a tank. Copy it, open the flow with the PI, click the PID and press **Tune**:

```sh
paperboat example copy simplicial/ctl-03-tank-level --to .
paperboat open ctl-03-tank-level/2-pi.psf
```

The window says:

*ODE RHS "tank" has no linear model, so the plant can't be read through it. The PID can measure what it drives: while the flow runs, it lets the measured value swing a little around where it stands.*

The foot reads *runs 400 s, then measures, then stops*: the run goes its own length first, so that the level stands still by then. Press **Measure**. The valve now steps between 0.5 and 0.7, and the level follows it up and down. This is a *relay test* after Åström and Hägglund.

> [!note] Picture: simplicial-tune-a-pid-measure
> **Shows:** the Tune window while the PID swings the level of the tank.
> **State:** a copy of the example `ctl-03-tank-level`, `2-pi.psf` with a run speed of 10×; the PID picked, **Tune**, **Measure**, until the foot reads *period 3 of 4*.
> **Labels:** 1 the level, 2 the valve, 3 **Around**, **Swing** and **Period**, 4 **Stop**.
> **Crop:** the Tune window.
> **Alt:** The Tune window while it measures: the level goes up and down around 1, the valve switches between two values.
> **Caption:** The level swings (1) as the valve steps up and down (2). The numbers fill in as the periods pass (3), and **Stop** (4) ends it.

The level goes from 0.9 to 1.1 m, once every 163 s of the flow, and after four periods the window reads *Plant 0.025 / (s + 0.004999), measured: it explains 99.9 % of the swing*. The measuring takes about 10 minutes of the flow's time, after the 400 s. A run that computes [[guides/run/run-and-replay|as fast as it can]] is through in seconds; at **1×**, or with hardware, you wait as long as the flow does.

Then come the sliders, as for any plant. The jump is now smaller, from the 1 m where the tank stood to 1.25 m, because the measured plant is only known near there. With the present gains the level is at 90 % after 33 s and goes 11 % past. Move **Damping** a little to the right: at 73° of phase margin it goes 9.4 % past and takes 34 s, with `kp` 2.04 and `ki` 0.045 in place of 2 and 0.05.

**Push**, gentle to hard, says how far the PID moves its output, from a quarter to four times the usual push of a tenth of its limits. **Stop**, and closing the window, end the swing, and the PID goes on with its own gains. **Measure** in a run of your own swings in that run; without one it starts one, which ends after the measuring. The flow file isn't touched. When you change something that the plant rests on, the window forgets what it measured. A note, a plot or a block that you move forgets nothing.

## What Apply writes

Where a gain is kept, **Apply** writes it there, and the window says so before:

| The gain is | **Apply** changes | The window says |
| --- | --- | --- |
| A number in the PID | The number | nothing |
| A [[guides/write/use-variables\|variable]] | The variable, and with it everything that uses it | *Apply changes the variable kp: everything that uses it changes too* |
| A parameter of the subsystem the PID is in | That parameter | *Apply changes kp of Motor: everything that uses it changes too* |
| A variable or a parameter that is a formula | It, with a number in place of the formula | *Apply replaces the formula of the variable kp: everything that uses it changes too* |
| A formula typed into the PID | The formula, with a number | *Apply replaces 2\*kp, which gives ki, with a number* |

Two gains that share one variable both become numbers in the PID.

With **External gains**, `kp`, `ki` and `kd` come over wires. The window shows the answer and *Its gains come over wires, from* the blocks that send them; there is no **Apply**. An example has none either. **Apply** is grey while there is nothing new, while the station hasn't answered, in a [[guides/write/save-a-subsystem|linked subsystem]], and during a run, unless every gain is a tunable variable.

## When Tune can't answer

| The window says | What to do |
| --- | --- |
| *Zero-order hold "hold" is sampled, and the rest of the loop is continuous.* | One sampled block is enough, such as a [[reference/blocks/discrete/zoh\|Zero-order hold]] or a Unit delay, or another block that works in samples. Press **Measure**: the PID measures the hold along with the rest |
| *… has no linear model, so the plant can't be read through it*, or *… is not linear* | Press **Measure** |
| *What is measured went more than 14.8 from where it stood (59.1), so the measuring stopped. Push less, or wait until the loop stands still.* | The loop didn't stand still, or the push was too hard. Make the loop calm first, with smaller gains, or move **Push** towards **gentle** |
| *What was measured doesn't follow what PID "pi" did: something else moves it more.* | Push harder, or wait until the loop stands still |
| *PID "pi" can't be measured now: its output is at its limit, so it has no room to swing* | Give it wider limits `u_min` and `u_max`, or a set point that it can hold |
| *… takes nothing away, so it doesn't say which of its inputs is measured and which is the set point* | Give the input of the Sum with the measured value the sign `-` |
| *The flow changed since the run started. Stop the run, then measure again.* | The run has the flow as it was. Stop it and press **Measure** |
| *The station is too old for Tune* | Build the station again, or open the flow on another one |

**Tune** is for Signal flows. In a [[guides/write/write-a-step-flow|step flow]] the window says which block *is a step of a Step flow, and a PID is tuned in a Signal flow*.

## See also

- **Topics:** [[guides/write/use-variables|Use variables]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Tutorials:** [[tutorials/closed-loop-control|Tune a motor controller]] (the same by hand)
- **Blocks:** [[reference/blocks/continuous/pid|PID]], [[reference/blocks/discrete/zoh|Zero-order hold]]
- **Reference:** [[reference/interface#tune-a-pid|Tune a PID in the window]], [[reference/messages|Messages]]
