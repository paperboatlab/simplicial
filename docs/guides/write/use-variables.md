# Use variables

Use this when several settings need one value, or to change a value while a run goes on.

1. Press {kbd}`Ctrl Alt B` to open the Variables card.
2. Add a variable.
3. Give it a name, a type and a value.
4. On a block, type the variable's name in a setting.
5. To change it during a run, switch **tunable** on.

The setting shows the variable's name in an outline. Point at a variable to see the blocks that use it.

> [!note] Picture: simplicial-use-variables-card
> **Shows:** the Variables card with two variables, and the PID that uses them.
> **State:** `motor-tuned.psf` (beside [[tutorials/closed-loop-control]]); the number `kp` opened in the card, with **tunable** on; the formula `ki` = `kp / 0.5` below it; the PID unfolded on the canvas, so that its settings show the names.
> **Labels:** 1 a variable's name, 2 value or formula, 3 tunable, 4 a setting that uses the variable
> **Crop:** the Variables card and the PID.
> **Alt:** The Variables card with kp and ki, and a PID whose settings show their names.
> **Caption:** Two settings of the PID take their values from variables. `ki` is a formula, so it follows `kp`.

## Variations

- Choose **ƒ formula** to compute a value from other variables, for example `kp / 5`. A formula cannot be tunable.
- An enum variable takes a list of **options**, for example `slow, fast`.
- The **Variable** block puts a variable's value on a wire.
- A value the flow changed from its station has a dot. **Reset to the station's** puts it back.
- While Julix runs on this computer, its variables show under **From Julix**, read-only. A name the flow has itself wins. They are never saved in the flow.
- In the list of names, {kbd}`↑` and {kbd}`↓` pick one. {kbd}`Esc` pressed twice undoes the edit. Leaving the setting sets it.
- A number setting lists number and boolean variables. A matrix setting takes its rows or a matrix variable.
- A subsystem is marked as using a variable when a block inside it does. Click outside an open variable to fold it.

## If it doesn't work

- *Wait for the run to end*: variables cannot be added during a run.
- A tunable variable makes a fast run go at real time. See [[guides/run/run-and-replay]].

## See also

- [[concepts/flows-and-stations]]
- [[reference/interface]]
- [[with-other-apps]]
