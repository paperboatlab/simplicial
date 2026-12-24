Record a signal in the results of the run.

## Description

The To series block keeps every value that arrives, with its time, as a series in the run's results. The series has the name in `name`, so you find it again when you save the results, plot them in another app or play them back with [[from_series]].

It takes a number, a vector or a matrix. A vector is one series with a column for each element.

With `file` the series is also saved on its own, as a results file (`.pbr`) next to the flow, each time the run ends. The file from the last run is replaced.

## Examples

### Record a motor's speed

The motor gets 12 V at 0.5 s. With `every` at 5, one value of five is kept.

![[to_series-speed.psf]]

After a run of 4 s, the results have a series `speed` with 81 values, 0.05 s apart. The last one is 23.98 rad/s.

## Inputs

- `u`: The signal: a number, a vector or a matrix.

## Parameters

- `name`: Name of the series. Empty, it is the name of the block.
- `unit`: Its unit. Empty, it is the unit of what is connected.
- `every` (whole number, `1` or more): Keeps every so many values: `10` keeps one of ten.
- `limit` (whole number, `0` or more): Keeps only the last so many. `0` keeps all.
- `sample_time` (`0` or more): Time between two values. `0` is every step of the run.
- `sample_offset`: Time of the first value, with a `sample_time`.
- `interpolation`: How to read between two values: `linear`, `hold`, or as fits the signal.
- `file`: A `.pbr` file to save the series in, from the flow's folder.

## Block characteristics

- Signals: One series, whatever the size of the input

## Tips

- With a `limit` the values reach the results when the run ends, is stopped or fails, because until then a newer one can take their place.

## See also

- **Topics:** [[guides/see-results/record-and-play-signals|Record and play back signals]], [[guides/see-results/save-results|Save results to a file]]
- **Blocks:** [[from_series]], [[graph]], [[scope]]
