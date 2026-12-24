Compare signals over time, with axes, zoom and cursors.

## Description

The Scope block draws its inputs over the time of the run, each as a channel with its own name and colour. A vector gives one channel for each of its numbers.

On the Board you can zoom, measure with two cursors, plot one signal against another, look at the frequencies in a signal and set a trigger. These settings belong to the Board's layout, so the block has only one parameter.

## Examples

### See how far a motor lags behind

The target jumps to 100 rad/s at 1 s. The motor follows it with a time constant of 0.5 s.

![[scope-target.psf]]

| Time | `a`: target | `b`: motor |
|---|---|---|
| 0.5 s | 0 | 0 |
| 1.5 s | 100 | 63.2 |
| 2 s | 100 | 86.5 |
| 3 s | 100 | 98.2 |

Two cursors on the Scope show the same: from the jump to 63 rad/s the motor takes 0.5 s.

## Inputs

- `a`, `b`: The signals, one channel each.

## Parameters

- `inputs` (whole number, `1` to `26`): How many inputs there are, named `a`, `b`, `c` and so on.

## Tips

- To add a signal from the Board, choose **+ tap** under the Scope and pick an output. On a small Scope it is under **⋯**. Simplicial draws the wire, and adds an input when none is free.
- A Scope draws numbers. A text or a matrix has to go to a [[display]].

## See also

- **Topics:** [[guides/see-results/plot-with-the-scope|Plot signals with the Scope]], [[reference/shortcuts|Keyboard shortcuts]]
- **Blocks:** [[graph]], [[fft]], [[mux]], [[display]]
