# Use variables

A *variable* is a named value that belongs to the flow. Give one to every number you use in several places, or want to try out: change it once, and all blocks that use it follow. A variable can also be tuned while the flow runs.

![[tune-live.psf]]

*The motor loop from the start page, on a square wave. The motor turns one way for two seconds, then the other.*

## Make a variable and use it

The PID of this loop has two gains. On the start page both were typed into the block. Here they become variables:

1. In the **Variables** card at the right, press **Variable**. A new one appears, called *x*. ({kbd}`Ctrl Alt B` shows and hides the card.)
2. Click the field **name** (1), type `kp` in place of *x* and press {kbd}`Enter`. Then click **value** and type `0.1`.
3. Double-click the PID, click the value of **kp**, type `kp` and press {kbd}`Enter`.

The param now shows the name in an outline (4), and the block's caption on the canvas says *kp* too. While you type, a list offers the variables that match. {kbd}`↓` in an empty field lists them all.

![The Variables card with kp and ki, and a PID whose params show their names.](../../shots/simplicial-use-variables-card-light.webp)

*Two params of the PID take their values from variables. `ki` is a formula, so it follows `kp`.*

Point at a variable in the card to see where it is used: its blocks get a ring. When you rename it, the blocks, the formulas and the [[guides/write/edit-station-objects|station's objects]] that use it follow, and one {kbd}`Ctrl Z` on the Flow takes the name back with all of them. A variable that an object uses can't be removed until you change the property: *The flow still uses "piece". Change its bindings first.* In a flow that is [[guides/share/edit-a-flow-together|edited live]], such a variable also keeps its name: *The station uses "piece": rename it when this flow isn't edited live.*

To give a param a value of its own again, type a number over the name. A text, a switch or a choice shows the name as a key. Click it, and press **Unbind**: the param keeps the value that the variable has now, or gets its default when there is no value to keep, as with a name that no variable has. **Show** beside it leads to the variable in the card.

## Let one value follow another

This controller works best when its integral gain is the proportional gain divided by the motor's slow time constant, 0.5 s. A formula keeps the two together. Add a second variable `ki`, switch it from **value** to **ƒ formula** (2) and type `kp / 0.5`. The card shows the result, 0.2, and computes it again whenever `kp` changes.

A param takes a formula as well: `-u_max` as the lower limit of a PID saves you a variable for it.

| In a formula | You can use |
| --- | --- |
| Values | Numbers, the names of variables, `pi`, `e` |
| Operators | `+` `-` `*` `/` `%` `^`, brackets |
| Comparisons and logic | `<` `<=` `>` `>=` `==` `!=`, `&&` `\|\|` `!`, and `c ? a : b` for *a if c, else b* |
| Functions | `sin` `cos` `tan` `asin` `acos` `atan` `atan2` `sinh` `cosh` `tanh` `exp` `log` `log10` `sqrt` `pow` `abs` `sign` `min` `max` `clamp` `floor` `ceil` `round` `frac` `mod` |

Angles are in radians.

## Tune while it runs

Open `kp` in the card and switch **tunable** (3) on. Then press {kbd}`Ctrl R`. The flow runs in real time and without an end, so that you have time to turn the knob: the speed swings between 50 and −50 rad/s, and hardly overshoots.

Set `kp` to `0.4` while it runs. At the next jump the motor is faster and swings past its goal by a quarter of the jump. `ki` follows, because its formula uses `kp`. Try other values until you like what you see, and press {kbd}`Esc` to stop. The flow keeps the last value.

A flow with a tunable variable always runs in real time, unless you choose another speed. Switch **tunable** off when you have found your value, and the run takes a moment again. During a run only tunable variables can change.

## Types

| Type | Holds | Notes |
| --- | --- | --- |
| **number** | One number | Can have a **unit**, be a formula or be tunable |
| **boolean** | On or off | Can be a formula or be tunable. In a formula it counts as 1 or 0 |
| **enum** | One of the words you list in **options** | For a choice, such as `slow, fast` |
| **text** | Words | |
| **matrix** | Rows of numbers | Written `1 0; 0 1` |

On a card you type the name of a variable in place of a number or a matrix. To bring a variable of any type onto a wire, use the [[reference/blocks/base/variable|Variable]] block. It gives out the value that the variable has at that moment.

## Variables that come from elsewhere

A station can bring variables of its own, such as the length of a pole or the number of cylinders. They are in the card from the start. When you change one, a dot marks it, and only your flow has the changed value. **Reset to the station's** takes the change back.

While Julix, our Julia workspace, runs on the same computer, its variables appear under **From Julix**. You can use them in params, for example a gain that a script computed. They can't be changed here and aren't saved in the flow. When both have a variable of the same name, the flow's own counts. [[with-other-apps|Work with other apps]] shows an example.

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| **Variable** is grey | The flow runs: *Wait for the run to end*. |
| The run fails with *unknown variable "kp"* | A param or a formula uses a name that no variable has. Add a variable and give it that name, and what uses the name takes its value. Or type a value over the name, or press **Unbind**. |
| The run fails with *variables loop: a → b → a* | Two formulas use each other. Give one of them a value. |
| Julix is open, and **From Julix** doesn't appear | Julix is older than Simplicial needs for this. Run `paperboat app update julix`, and open Julix again. |

## See also

- **Topics:** [[guides/write/add-and-wire-blocks|Add and wire blocks]], [[tutorials/closed-loop-control|Tune a motor controller]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Concepts:** [[concepts/flows-and-stations|Flows and stations]]
- **Blocks:** [[reference/blocks/base/variable|Variable]], [[reference/blocks/continuous/pid|PID]]
- **Reference:** [[reference/interface|Interface]]
