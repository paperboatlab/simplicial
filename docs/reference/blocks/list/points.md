---
help: ["simplicial.block.points"]
---

# Points

Join lists of coordinates into points.

![The Points block](points-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `points`

## Description

The Points block has one input for each name in `names`, and takes a list of numbers at each. The first point gets the first number of every list, the second point the second, and so on.

All lists need the same length, or the run stops with an error. A coordinate that isn't connected is 0.

`units` gives each coordinate a unit. A wire to a block that expects other units is then refused.

## Examples

### Make the points of a parabola

A [[reference/blocks/list/range|Range]] gives x from −2 to 2, and an [[reference/blocks/signal/function|f(t)]] with `x^2` gives y.

![[reference/blocks/list/points-parabola.psf]]

The display shows the first four, *(-2, 4), (-1, 1), (0, 0), (1, 1), …*, and beside its name *5 points*.

## Ports

### Inputs

One input for each name in `names`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `x`, `y` | numbers | The numbers of one coordinate. |

### Outputs

| Port | Type | Size | Description |
| --- | --- | --- | --- |
| `points` | points | 2: `x`, `y` | The points, in the order of the lists. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `names` | text | `x y` | A name for each coordinate, with spaces or commas between them. `points` is taken. |
| `units` | text | empty | A unit for each name, in the same order, such as `m m`. `-` is none. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/list/coordinates|Coordinates]], [[reference/blocks/list/range|Range]], [[reference/blocks/list/aggregate|Aggregate]], [[reference/blocks/base/mux|Mux]]
