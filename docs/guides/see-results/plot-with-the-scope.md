# Plot signals with the Scope

A Scope draws signals over the time of a run and helps you study them. You can look at a detail closely, measure times and values with two cursors, plot one signal against another, and see the frequencies in a signal. The first half of this page uses the motor of [[getting-started|Getting started]], the second half a pendulum.

![A Scope with the target and the speed of a motor, two vertical cursors, and a line of measured values.](../../shots/simplicial-plot-with-the-scope-cursors-light.webp)

*From the step to 90 rad/s the motor takes 0.47 s.*

## Put signals on a Scope

Add a [[reference/blocks/board/scope|Scope]] block to the flow and wire signals into it. It has two inputs, and its parameter `inputs` gives it up to 26. A wire with a vector draws one curve for each element, under the names it got in its [[reference/blocks/base/mux|Mux]].

Run the flow and go to the Board ({kbd}`Alt 3`), where the Scope has its screen. Above the screen stands a button for each curve (1), with its name and its last value. A click hides that curve, and a second click shows it again. Signals in different units are drawn one above the other, each with a scale of its own. A small Scope has one line for the buttons: it shows the names that fit and counts the rest, as in *and 2 more*. Point at the line, or go to it with {kbd}`Tab`, to see them all. Where a signal has no value, such as the square root of a negative number, its line stops and starts again after it.

You can also add a signal from the Board. Press **Add signal** (4) and pick the output of a block: Simplicial wires it to the Scope, and the next run draws it.

The tools stand in a bar below the screen (5): **Freeze**, the kind of plot, the time shown, **Move**, **Zoom**, **Fit**, **Measure** and **More**. Rest the pointer on one to read what it does.

> [!tip]
> A narrow Scope moves the kind of plot and the time shown into **More**. To make it larger, see [[guides/see-results/use-the-board|Arrange the Board]].

## Look at a detail

The motor goes a little too fast before it settles, which is hard to read in a plot of ten seconds. Click the Scope, press {kbd}`Z` and drag a box around the top of the curve. The plot now shows the box alone, and you can read that the speed is highest at 1.81 s, with 101.7 rad/s.

| To | Do this |
| --- | --- |
| Look at a box | Press **Zoom**, or {kbd}`Z`, and drag. **Move**, or {kbd}`Z` again, goes back to moving the plot |
| Zoom in time, or in value | Turn the mouse wheel with {kbd}`Ctrl`, or with {kbd}`Ctrl Shift` |
| Move the plot | Drag it, with **Move** chosen |
| See everything again | Press **Fit**, or {kbd}`A`, or double-click the plot |

## Measure with two cursors

Press **Measure**, or {kbd}`C`. Two lines appear (2), marked 1 and 2, which you drag with the mouse. To find out how long the motor takes to reach 90 rad/s, put the first at the step, at 1 s. Then drag the second along the curve until the value on the motor's button passes 90: with two cursors, the buttons show the values at the second one.

Under the plot (3) stand the two times, the time between them, 0.470 s, and how much each signal changed in it. **Copy cursor values**, under **More**, puts these numbers on the clipboard.

## Follow a signal while it runs

A run in real time draws its curves as they arise. The bar says how the Scope follows them:

- **Whole run** shows the run from its start. This is the default.
- **Last 10 s**, **Last 5 s** and **Last 2 s**, in the same menu, show the end of the run. In a replay, this stretch moves along with the replay's line.
- **Freeze** ({kbd}`F`) holds the picture still while the run goes on.

A trigger keeps a repeating signal in place, as on a real oscilloscope. Press {kbd}`T`, or choose **Rising edge** or **Falling edge** for **Trigger** under **More**. A key in the bar then opens the rest: the signal, the level it has to pass, and how much of the screen comes before that moment. Each time the signal passes the level, the picture starts anew from there. With **Once** it does so one time and stops.

## Plot one signal against another

![[guides/see-results/pendulum.psf]]

This pendulum is one metre long and starts at rest, at an angle of 0.5 rad. The block [[reference/blocks/signal/function|f(t)]] computes its acceleration from its angle and its speed, and two [[reference/blocks/continuous/integrator|Integrators]] turn the acceleration into the speed and the angle. A Mux gives the two signals their names and units.

Choose **X–Y** in the bar. The first signal becomes the horizontal axis, and the other is drawn against it: here the speed against the angle.

![A curve that runs in a spiral from the outside to the middle.](../../shots/simplicial-plot-with-the-scope-xy-light.webp)

*Each turn of the spiral is one swing. The air takes energy from the pendulum, so the turns get smaller until it hangs still.*

## See the frequencies in a signal

Choose **Frequency** to see how strong each frequency is in a signal, in decibels. The buttons then show the strongest frequency instead of the last value. For the pendulum it is 0.49 Hz, which is one swing in about two seconds. The Scope takes the time shown for this: the whole run, or its last seconds.

## Save or copy the plot

**More** has these entries under **Export**:

| Entry | What you get |
| --- | --- |
| **Save results…** | A results file with all signals of the run, see [[guides/see-results/save-results\|Save results to a file]] |
| **CSV, visible range** and **CSV, all** | A table for a spreadsheet, with one column for each curve |
| **MAT…** | The same numbers for MATLAB |
| **Picture, PNG** and **Picture, SVG** | The plot as a picture |
| **Copy picture** | The picture on the clipboard, also with {kbd}`Ctrl Shift C` |

## Tips

- The flow file keeps the kind of plot, the time shown, the trigger and the hidden curves of a Scope. It doesn't keep the zoom and the cursors.
- **Line and points**, for **Curve** under **More**, draws a ring at each sample, so you see where the blocks computed. **More** also turns the grid on and off, and makes the scale logarithmic.
- Click the Scope before you use its keys. All of them are listed under [[reference/shortcuts|Keyboard shortcuts]].

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| The Scope says *waits for a run* | Press {kbd}`Ctrl R`. |
| A curve is missing | The box on its button is empty: click the button. A signal that is a text can't be drawn, so show it on a [[reference/blocks/board/display\|Display]]. |
| The curve has corners | The samples are far apart. Choose a smaller clock step, or a higher **Refine** with RK45, in the [[guides/run/change-run-settings\|run settings]]. |

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/see-results/save-results|Save results to a file]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[reference/blocks/board/scope|Scope]], [[reference/blocks/board/graph|Graph]], [[reference/blocks/signal/fft|FFT]]
