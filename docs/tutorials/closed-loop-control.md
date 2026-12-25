# Tune a motor controller

The start page ends with a controller that is fast, shoots over its target and asks for more voltage than its battery has. Here you set a limit, compare three gains, let a load pull at the motor, and end with a controller that is fast and calm. It takes about 20 minutes.

> [!note] Picture: simplicial-closed-loop-control-board
> **Shows:** the finished flow of this page after a run, with both Scopes under it.
> **State:** `motor-tuned.psf` (beside this page) open in the view Commander; run once with Ctrl R; the flow fitted into its panel; nothing selected; both Scopes in full view, with their whole ten seconds.
> **Labels:** 1 the smoothed target, 2 the load, 3 the speed, 4 the voltage
> **Place:** here. Also in `tutorials/index.md`, table *Tutorials*, column 1, and in `index.md`, table *Featured examples*, column 1.
> **Crop:** the Flow and Board panels, 16:10.
> **Alt:** A control loop of nine blocks, and two plots: a motor's speed that reaches 100 without overshoot, and its voltage.
> **Caption:** The controller at the end of this page. The target is smoothed (1), a load comes at 5 s (2), and the speed (3) hardly moves, because the voltage (4) answers.

You go on with the flow from [[getting-started|Getting started with Simplicial]], with `kp` at 0.4 and `ki` at 0.8. Open it, press {kbd}`Ctrl Shift S` and save it as `motor-tuned.psf`, so that the first one stays as it is.

## See the voltage

The Scope shows the speed. Add a second one for the voltage, which is what the controller gives out:

1. Double-click an empty spot below the Scope, type `scope` and press {kbd}`Enter`.
2. Drag from the output of the PID to the upper input of the new Scope.
3. Choose **Commander** at the top right and press {kbd}`Ctrl R`.

The Board now has two plots. At the jump the controller asks for 40 V. Once the motor turns at 100 rad/s, it needs 5 V. The battery of this motor gives 24 V, so the real motor would never do what this run shows.

## Set a limit

A PID can keep its output between two values, `u_min` and `u_max`. The motor turns both ways, so the limits are −24 V and 24 V. You need that number twice, and you will change the gains often. Both are reasons for a [[guides/write/use-variables|variable]], a value with a name:

1. In the **Variables** card at the right, press **Variable**. Click the field **name** and type `kp` in place of `x`. Then click **value** and type `0.4`.
2. Add a second one called `ki`. Switch it from **value** to **ƒ formula** and type `kp / 0.5`.
3. Add a third one called `u_max`, with the value `24` and the unit `V`.
4. Double-click the PID and fill in its settings:

| Setting | Type | It becomes |
| --- | --- | --- |
| `kp` | `kp` | 0.4 |
| `ki` | `ki` | 0.8, and follows `kp` |
| `u_min` | `-u_max` | −24 |
| `u_max` | `u_max` | 24 |

The formula leaves you with one gain to turn. The motor answers a change with two time constants, 0.5 s and 0.1 s. With `ki` at `kp / 0.5`, the integral part of the controller makes up for the slow one.

Run the flow again.

![[motor-voltage.csv]]

*The voltage the controller gives, in V, before and after.*

The voltage stops at 24 V, and the motor passes 90 rad/s after 0.21 s instead of 0.16 s. It also overshoots less, to 110 instead of 126 rad/s: while the voltage is at its limit, the PID stops adding to its integral part, so less has built up that must go down again.

## Compare three gains

Open `kp` in the Variables card, set it to `0.1` and run. Do the same with `0.2`, and then with `0.4` again.

![[motor-gains.csv]]

*The speed in rad/s with three gains. The jump comes at 1 s.*

With 0.1 the motor takes 0.47 s to 90 rad/s and overshoots by 2 rad/s. With 0.2 it takes 0.26 s and overshoots by 12. With 0.4 it is only a little faster, 0.21 s, because the voltage is at its limit for more than half of that time.

If this were all, 0.1 would be a good choice. A motor has work to do, though.

## Let a load pull

A load slows the motor down, as if a part of the voltage were missing. That is easy to add to the flow: from 5 s on, take 4 V away on the wire to the motor.

1. Make room first. Hold {kbd}`Ctrl` and drag a box round the motor and both Scopes. Then drag the motor to the right by about its own width; the Scopes come along.
2. Press **Add block** and search for `sum`. Drag its card onto the wire, close to the motor. A line of text says what you get: *Insert Sum: pid-1.u → a, y → transfer_fn-1.u*. Let go, and close the library with {kbd}`Esc`.
3. Double-click the new Sum and set `signs` to `+-`.
4. Add a **Step** below it, with `at` `5` and `value` `4`, and wire it to the lower input of the new Sum.

Run it with each of the three gains again.

![[motor-load.csv]]

*The speed in rad/s when the load comes at 5 s.*

With 0.1 the motor loses 23 rad/s and needs two seconds to recover. With 0.4 it loses less than 10, and is back after 1.2 s. The second Scope shows how: the voltage goes from 5 to 9 V and makes up for the 4 V that are missing.

So the load wants a high gain, and the jump wants a low one.

## Smooth the jump

You can have both. The overshoot comes from the target, which goes from 0 to 100 in no time. No motor can follow that, so the controller sees a large difference and pushes hard. Let the target rise within half a second instead:

1. Press **Add block** and search for `transfer`. Drag the card of the **Transfer function** onto the wire into the first Sum. The text says *Insert Transfer function: step-1.y → u, y → sum-1.a*.
2. Double-click the new block, and set `num` to `1` and `den` to `0.2 1`.
3. Drag the first Step to the left, until the new block has room.

This block passes on what comes in, but takes its time: 0.2 s for the first two thirds of a change. The load doesn't go through it. The PID meets the load with its full gain, as before.

![[motor-tuned.psf]]

*The finished flow. The blocks have names here that say what they do.*

Set `kp` to 0.4 and run once more.

![[motor-smooth.csv]]

*The speed in rad/s with `kp` at 0.4, for a target that jumps and for the smoothed one.*

The motor passes 90 rad/s after 0.41 s, sooner than with the gain of 0.1, and doesn't overshoot at all. The voltage stays below 15 V. When the load comes, the speed drops by less than 10 rad/s, exactly as it did without the new block.

Press {kbd}`Ctrl S` to save the flow.

## See also

- **Topics:** [[guides/write/use-variables|Use variables]] (also while the flow runs), [[guides/run/run-from-the-command-line|Run a flow from the terminal]] (for many gains in a row), [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]]
- **Blocks:** [[reference/blocks/continuous/pid|PID]], [[reference/blocks/continuous/transfer_fn|Transfer function]], [[reference/blocks/math/sum|Sum]]
- **Tutorials:** [[tutorials/python-tank-station|Make a tank station in Python]]
