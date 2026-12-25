---
help: ["simplicial.block.distribution"]
---

# Distribution

Get the density, the probability or the quantile of a random value.

![The Distribution block](distribution-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `distribution`

## Description

The Distribution block answers a question about a random value whose distribution you know. `function` chooses the question:

- `pdf` gives the density at `u`: how close together values lie there.
- `cdf` gives the share of all values that are `u` or less, from 0 to 1.
- `quantile` goes the other way. For a share `u` it gives the value that this share doesn't exceed.

`family` chooses the distribution, and `a` and `b` describe it:

| `family` | `a` | `b` |
| --- | --- | --- |
| `normal` | The mean | The standard deviation. 0 or less counts as 1. |
| `uniform` | One limit | The other limit. Equal limits count as 1 wide. |
| `exponential` | The rate, 1 divided by the mean. 0 or less counts as 1. | Not used |

A share outside 0 to 1 counts as the nearest of the two. A `normal` distribution has no ends, so its `quantile` is `-Inf` at 0 and `Inf` at 1. An `exponential` one begins at 0: below it `pdf` and `cdf` are 0, and the `quantile` at 1 is `Inf`.

## Examples

### Find how many rods fit

A machine cuts rods of 20 mm with a standard deviation of 0.1 mm. A rod fits when it is 20.2 mm or shorter.

![[reference/blocks/math/distribution-tolerance.psf]]

The display shows 0.977: 97.7 % of the rods fit.

### Compare the three functions

For the same rods, the functions give:

| `function` | At `u` | Output |
| --- | --- | --- |
| `pdf` | 19.9 | 2.42 |
| `pdf` | 20 | 3.99 |
| `cdf` | 19.9 | 0.159 |
| `cdf` | 20 | 0.5 |
| `quantile` | 0.05 | 19.84 |
| `quantile` | 0.95 | 20.16 |

9 rods in 10 are between 19.84 mm and 20.16 mm long.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The value, or the share for `quantile`. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The density, the share or the value. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `family` | `normal`, `uniform`, `exponential` | `normal` | The distribution. |
| `function` | `pdf`, `cdf`, `quantile` | `cdf` | What the block gives for `u`. |
| `a` | number | `0` | The mean, a limit or the rate, by `family`. |
| `b` | number | `1` | The standard deviation or the other limit, by `family`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/random_number|Random Number]], [[reference/blocks/math/erf|Error Function]], [[reference/blocks/list/aggregate|Aggregate]]
