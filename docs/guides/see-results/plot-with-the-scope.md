# Plot signals with the Scope

A Scope draws signals over the time of a run and helps you study them. You can look at a detail closely, measure times and values with two cursors, plot one signal against another, and see the frequencies in a signal. The first half of this page uses the motor of [[getting-started|Getting started]], the second half a pendulum.

> [!note] Picture: simplicial-plot-with-the-scope-cursors
> **Shows:** a Scope with two traces and two cursors that measure the rise of the speed.
> **State:** `motor-speed.psf` (beside [[getting-started]]) run once; the Scope in size XL on the Board; the cursors on, the first at 1.0 s and the second at 1.47 s.
> **Labels:** 1 the names of the curves, 2 a cursor, 3 what the cursors measure, 4 the bar with the tools, 5 the ⋯ menu
> **Crop:** the Scope with its bar.
> **Alt:** A Scope with the target and the speed of a motor, two vertical cursors, and a line of measured values.
> **Caption:** From the step to 90 rad/s the motor takes 0.47 s.

## Put signals on a Scope

Add a [[reference/blocks/board/scope|Scope]] block to the flow and wire signals into it. It has two inputs, and its parameter `inputs` gives it up to 26. A wire with a vector draws one curve for each element, under the names it got in its [[reference/blocks/base/mux|Mux]].

Run the flow and go to the Board ({kbd}`Alt 3`), where the Scope has its screen. The names of the curves stand along the top, each with its last value. A click on a name hides that curve, and another click shows it again. Signals in different units are drawn one above the other, each with a scale of its own.

You can also add a signal from the Board. Choose **+ tap** in the bar under the screen and pick the output of a block: Simplicial wires it to the Scope, and the next run draws it.

> [!tip]
> On a narrow Scope, the words of the bar move into its menu {menu}`⋯`. To make it larger, see [[guides/see-results/use-the-board|Arrange the Board]].

## Look at a detail

The motor goes a little too fast before it settles, which is hard to read in a plot of ten seconds. Click the Scope, press {kbd}`Z` and drag a box around the top of the curve. The plot now shows the box alone, and you can read that the speed is highest at 1.81 s, with 101.7 rad/s.

| To | Do this |
| --- | --- |
| Look at a box | Press {kbd}`Z` and drag. {kbd}`Z` again goes back to moving the plot |
| Zoom in time, or in value | Turn the mouse wheel with {kbd}`Ctrl`, or with {kbd}`Ctrl Shift` |
| Move the plot | Drag it |
| See everything again | Press {kbd}`A`, or double-click the plot |

## Measure with two cursors

Press {kbd}`C`. Two lines appear, which you drag by their numbers. To find out how long the motor takes to reach 90 rad/s, put the first at the step, at 1 s. Then drag the second along the curve until the value beside the motor's name passes 90: with two cursors, the names show the values at the second one.

Under the plot stand the two times, the time between them, 0.470 s, and how much each signal changed in it. **Copy cursor values**, in the menu {menu}`⋯`, puts these numbers on the clipboard.

## Follow a signal while it runs

A run in real time draws its curves as they arise. You can choose how the Scope follows them:

- **squish** shows the whole run so far. This is the default.
- **track** shows the last ten seconds, or as many as you type after **window**. In a replay, this stretch moves along with the replay's line.
- **freeze** ({kbd}`F`) holds the picture still while the run goes on.
- **trigger** ({kbd}`T`) keeps a repeating signal in place, as on a real oscilloscope. You choose a signal, a level, and whether it has to rise or fall through that level. Each time it does, the picture starts anew from that moment. With **single** it does so once and stops.

**track**, **squish** and **window** are in the menu {menu}`⋯`.

## Plot one signal against another

![[guides/see-results/pendulum.psf]]

This pendulum is one metre long and starts at rest, at an angle of 0.5 rad. The block [[reference/blocks/signal/function|f(t)]] computes its acceleration from its angle and its speed, and two [[reference/blocks/continuous/integrator|Integrators]] turn the acceleration into the speed and the angle. A Mux gives the two signals their names and units.

Choose **xy** in the bar. The first signal becomes the horizontal axis, and the other is drawn against it: here the speed against the angle.

> [!note] Picture: simplicial-plot-with-the-scope-xy
> **Shows:** the Scope in the mode xy with the spiral of a swinging pendulum.
> **State:** `pendulum.psf` (beside this page) run once; the Scope in size XL on the Board; the mode **xy** chosen.
> **Crop:** the Scope with its bar.
> **Alt:** A curve that runs in a spiral from the outside to the middle.
> **Caption:** Each turn of the spiral is one swing. The air takes energy from the pendulum, so the turns get smaller until it hangs still.

## See the frequencies in a signal

Choose **fft** to see how strong each frequency is in a signal, in decibels. The names then show the strongest frequency instead of the last value. For the pendulum it is 0.49 Hz, which is one swing in about two seconds. The Scope takes the whole run for this, or with **track** the last part of it.

## Save or copy the plot

The menu {menu}`⋯` has these entries under **Export**:

| Entry | What you get |
| --- | --- |
| **Save results…** | A results file with all signals of the run, see [[guides/see-results/save-results\|Save results to a file]] |
| **CSV, visible range** and **CSV, all** | A table for a spreadsheet, with one column for each curve |
| **MAT…** | The same numbers for MATLAB |
| **Picture, PNG** and **Picture, SVG** | The plot as a picture |
| **Copy picture** | The picture on the clipboard, also with {kbd}`Ctrl Shift C` |

## Tips

- The flow file keeps the mode, the window, the trigger and the hidden curves of a Scope. It doesn't keep the zoom and the cursors.
- **line+points** in the menu {menu}`⋯` draws a ring at each sample, so you see where the blocks computed.
- Click the Scope before you use its keys. All of them are listed under [[reference/shortcuts|Keyboard shortcuts]].

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| The Scope says *waits for a run* | Press {kbd}`Ctrl R`. |
| A curve is missing | Its name is struck through: click it. A signal that is a text can't be drawn, so show it on a [[reference/blocks/board/display\|Display]]. |
| The curve has corners | The samples are far apart. Choose a smaller clock step, or a higher **Refine** with RK45, in the [[guides/run/change-run-settings\|run settings]]. |

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/see-results/save-results|Save results to a file]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[reference/blocks/board/scope|Scope]], [[reference/blocks/board/graph|Graph]], [[reference/blocks/signal/fft|FFT]]
