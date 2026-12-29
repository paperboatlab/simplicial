Set a number by hand during a run.

## Description

The Slider block puts a slider on the Board. `y` is the number it stands at, between `from` and `to`.

Write a `step` to have it go in steps counted from `from`. Where the range is no whole number of steps, it ends on the last one. With `step` empty it takes any number.

You can move it during a run only. The run goes in real time, and takes a new number at its next step. Every run starts at `initial`. After the run it keeps the last number, until you give it another range or start: then it shows `initial` again. In a replay it shows the number at the time you are looking at.

While the flow runs on a board it works the same. Before an Upload you confirm the number it keeps there, filled in with the last run's, or with `initial` before any run.

A range or a start written as a formula shows once a run has worked it out.

## Examples

### Fill a tank

Water comes in as fast as you set `valve`, from 0 to 0.5 l/s. The run lasts 10 s. At 0.2 l/s, where the valve starts, the tank holds 2 l at the end.

![[slider-tank.psf]]

## Outputs

- `y`: The number the slider stands at.

## Parameters

- `from`: The lowest number.
- `to`: The highest number, above `from`.
- `step`: The size of the steps, empty for any number.
- `initial`: The number at the beginning of a run. One outside the range is brought into it.
- `unit`: The unit of `y`, such as `rad/s`. It goes with the wire, so a [[gauge]] shows it.

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[knob]], [[switch]], [[choice]], [[gauge]], [[level]]
