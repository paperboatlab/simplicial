# From series

Plays a signal saved in a results file (.pbr).

![The From series block](from_series-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `from_series`

## Description

Plays the signal `signal` of the results file `file` (a `.pbr`, relative to the flow's folder):
a series saved from Julix, a run saved from any app, a CSV imported into one. `columns` names its
elements (`x v a`; a matrix's rows split by `;`; empty for a number) and `unit` is the series'.
In the `port` form `y` is the sample as it is; in the `columns` form there is a port per element.
`interpolation` follows the series, or is `linear` or `hold`. `before` the first sample and
`after` the last it holds the end value, gives `zero` or extrapolates from the two end samples;
`after` may also `repeat`. `offset` (s) is where the series' `t = 0` falls on the run clock.
It is continuous; with `sample_time` > 0 it changes at `sample_offset + k · sample_time` only.
With `breakpoints` a solver steps onto each sample. A file without the signal, or with another
number of elements, fails the run, naming the block.

## Ports

### Outputs

One output for each name in `columns`. With its default:

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `port`, `columns` | signal |  |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `form` | `port`, `columns` | `port` |  |  |
| `file` | a file | empty |  |  |
| `signal` | text | empty |  |  |
| `columns` | text | empty |  |  |
| `unit` | text | empty |  |  |
| `interpolation` | `series`, `linear`, `hold` | `series` |  |  |
| `before` | `hold`, `zero`, `extrapolate` | `hold` |  |  |
| `after` | `hold`, `zero`, `extrapolate`, `repeat` | `hold` |  |  |
| `offset` | number | `0` | s |  |
| `sample_time` | number | `0` | s |  |
| `sample_offset` | number | `0` | s |  |
| `breakpoints` | on, off | on |  |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
