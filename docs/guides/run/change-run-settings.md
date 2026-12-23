# Change run settings

Use this to set how long a run lasts and how accurately it is computed.

1. Choose {menu}`Run > Run settings…`.
2. Set **Length** and **Clock step**.
3. Choose the **Solver**.
4. Set the solver's options, such as the tolerances of RK45.
5. Press **Close**.
6. Run again.

The flow keeps in its file only what differs from its station.

> [!note] Screenshot placeholder: simplicial-change-run-settings-dialog
> **Shows:** the Run settings dialog.
>
> **State:** solver RK45 chosen.
>
> **Label:** 1 Time, 2 Output, 3 Solver, 4 Reset to the station's.
>
> **Crop:** the dialog. Light and dark.

## Variations

- **Reset to the station's** drops all changes.
- **Refine** draws more points inside each solver step. **Output step** draws at its multiples only. Neither changes what is computed.
- {menu}`View > Sample times` outlines each block in the colour of its sample time.

## If it doesn't work

- A trace looks jagged: raise **Refine** or tighten the tolerances.
- *More than 10 million clock steps or output points* is refused: shorten the run or enlarge the step.
- A solver option has no effect: the flow has nothing continuous, or only objects that step themselves. The Console says so.

## See also

- [[reference/run-settings]]
- [[concepts/sample-times-and-solvers]]
