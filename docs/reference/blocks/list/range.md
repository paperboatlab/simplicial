---
help: ["simplicial.block.range"]
---

# Range

Make a list of evenly spaced numbers between two ends.

![The Range block](range-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `range`

## Description

The Range block gives a list of `count` numbers. The first is `start`, the last is `stop`, and the others lie between them at equal distances.

Take this block when you know the last number, and [[reference/blocks/list/series|Series]] when you know the distance.

## Examples

### Make a table of squares

A Range from 0 to 4 with 5 numbers goes into an [[reference/blocks/signal/function|f(t)]] with `x^2`, which works on each number.

![[reference/blocks/list/range-squares.psf]]

The display shows 0, 1, 4, 9 and 16.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | numbers | The list. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `start` | number | `0` | The first number. |
| `stop` | number | `1` | The last number. Below `start`, the list goes down. |
| `count` | whole number from `0` to `1000000` | `11` | How many numbers. `1` gives `start`, `0` an empty list. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Blocks:** [[reference/blocks/list/series|Series]], [[reference/blocks/list/points|Points]], [[reference/blocks/list/item|Item]], [[reference/blocks/signal/function|f(t)]]
