Play a recorded signal back.

## Description

The From series block reads a series from a results file (`.pbr`) and gives it on its wire, at the same times as it was recorded. The file can come from a [[to_series]] block, from a saved run, from Julix, or from a table imported into one.

Choose the file and the signal in the block's card. The rest is filled in for you: the names of the columns and the unit.

With `form` at `port` the block has one output, and a series with several columns comes out as a vector or a matrix. With `form` at `columns` it has one output for each column.

Between two values the block draws a straight line or holds the last one, as the series was recorded, unless `interpolation` says otherwise. `before` and `after` say what it gives outside the recorded time, and `offset` moves the recording on the run's clock.

## Examples

### Get the angle from a recorded speed

`motor.pbr` holds the `speed` of a motor, recorded for 4 s. An Integrator makes the angle from it.

![[from_series-speed.psf]]

The motor turned 72.0 rad in these 4 s.

When the run lasts longer than the recording, `after` decides. The speed was 23.98 rad/s at its end:

| `after` | At 4.5 s | At 5 s | At 6 s |
| --- | --- | --- | --- |
| `hold` | 23.98 | 23.98 | 23.98 |
| `zero` | 0 | 0 | 0 |
| `extrapolate` | 24.00 | 24.02 | 24.07 |
| `repeat` | 0 | 15.2 | 22.8 |

## Outputs

- `y`: The signal, as a number, a vector or a matrix.

## Parameters

- `form`: `port` gives one output, `columns` one for each column.
- `file`: The results file, from the flow's folder.
- `signal`: Name of the series in the file. The run fails when it isn't there.
- `columns`: Names of its columns, such as `x v`. A `;` ends a row of a matrix. Empty for a number.
- `unit`: Its unit.
- `interpolation`: `series` reads between two values as it was recorded.
- `before`: What it gives before the first value.
- `after`: What it gives after the last one.
- `offset`: Time on the run's clock where the recording starts.
- `sample_time` (`0` or more): Time between two changes of the output. `0` follows the signal.
- `sample_offset`: Time of the first change, with a `sample_time`.
- `breakpoints`: Makes the solver stop at every recorded value, so it misses none.

## See also

- **Topics:** [[guides/see-results/record-and-play-signals|Record and play back signals]]
- **Blocks:** [[to_series]], [[function]], [[step]]
