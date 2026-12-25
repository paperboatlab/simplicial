---
help: ["simplicial.block.aggregate"]
---

# Aggregate

Get the sum, the mean, the smallest or the largest number of a list.

![The Aggregate block](aggregate-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `aggregate`

## Description

The Aggregate block turns a list into one number, by the operation in `op`.

With `form` at `points` it works on each coordinate and gives a vector. The `mean` is then the middle of the points, and `min` and `max` are two corners of the box around them.

The sum of an empty list is 0. The other operations have no answer for one, and stop the run with an error.

## Examples

### Add the numbers from 1 to 100

![[reference/blocks/list/aggregate-sum.psf]]

The display shows 5050. For the shorter list 1, 2, 3, 4 the operations give:

| `op` | Output |
| --- | --- |
| `sum` | 10 |
| `mean` | 2.5 |
| `min` | 1 |
| `max` | 4 |

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `list` | `numbers` | numbers | The list. |
| `list` | `points` | points | The list. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `numbers` | signal | The result. One number for each coordinate with `points`. |
| `y` | `points` | vector | The result. One number for each coordinate with `points`. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `numbers`, `points` | `numbers` | Whether the list holds numbers or points. |
| `op` | `sum`, `mean`, `min`, `max` | `sum` | What the block computes. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/sum|Sum]], [[reference/blocks/math/min_max|Min / Max]], [[reference/blocks/list/item|Item]], [[reference/blocks/list/list_length|List Length]]
