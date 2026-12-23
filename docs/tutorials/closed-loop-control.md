# Tune a control loop

You will give the loop of [[getting-started]] variables for its gains, watch it on the Board and tune it while it runs. You need only built-in blocks.

## 1. Build the loop

Open the flow you saved in [[getting-started]], or build it again: a **Step** into a **Sum** with `signs` `+-`, then **PID**, then **Transfer function** (`num` `1`, `den` `1 2 1`), fed back to the Sum.

## 2. Make variables

1. Press {kbd}`Ctrl Alt B`.
2. Add a number variable `kp` with value `4`, and switch **tunable** on.
3. Add a number variable `ki` with value `2`, and switch **tunable** on.
4. On the PID, type `kp` in the `kp` setting and `ki` in the `ki` setting.

Both settings now show the variable's name in an outline.

## 3. Put instruments on the Board

1. Add a **Graph** and wire the Transfer function's `y` into it.
2. Add a **Display** and wire the PID's `u` into it.
3. Add a **Lamp**, wire the Transfer function's `y` into it and set its `threshold` to `0.95`.
4. Press {kbd}`Alt 3`, choose {menu}`View > Arrange the Board` and place the three instruments.

## 4. Run and tune

1. Press {kbd}`Ctrl .` and set the speed to **1× (real time)**.
2. Set the length to 30 s under **More**.
3. Press {kbd}`Ctrl R`.
4. While it runs, change `kp` to `12` and then `ki` to `0.5` in the Variables card.

The Graph follows each change at once, because the variables are tunable. A higher `kp` answers faster and overshoots; a lower `ki` settles on the set value more slowly. The Lamp lights when the output passes 0.95.

> [!note] Screenshot placeholder: simplicial-closed-loop-control-board
> **Shows:** the Board with a Graph, a Display and a Lamp, and the Variables card.
>
> **State:** a paced run near its end, kp changed once.
>
> **Label:** 1 the Graph, 2 the Display, 3 the Lamp, 4 the tunable variables.
>
> **Crop:** whole window 1440x900. Light and dark.

## 5. Keep the result

1. Choose {menu}`Run > Save results…` and press **Save**.
2. Press {kbd}`Ctrl S` to save the flow.

## See also

- [[guides/write/use-variables]]
- [[guides/see-results/use-the-board]]
- [[reference/run-settings]]
