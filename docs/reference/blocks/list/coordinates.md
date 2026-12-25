---
help: ["simplicial.block.coordinates"]
---

# Coordinates

Take points apart into lists of coordinates.

![The Coordinates block](coordinates-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `coordinates`

## Description

The Coordinates block does the opposite of [[reference/blocks/list/points|Points]]: it has one output for each name in `names`, and each gives the list of one coordinate.

The points need as many coordinates as there are names. A wire with others is refused.

## Examples

### Find the highest point of a curve

The points of the curve $y = 4 - x^2$ go into the block. [[reference/blocks/list/aggregate|Aggregate]] takes the largest number of the list `y`.

![[reference/blocks/list/coordinates-highest.psf]]

The display shows 4, the height at x = 0.

## Ports

### Inputs

| Port | Type | Size | Description |
| --- | --- | --- | --- |
| `points` | points | 2: `x`, `y` | The points. |

### Outputs

One output for each name in `names`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `x`, `y` | numbers | The numbers of one coordinate, in the order of the points. |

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

- **Blocks:** [[reference/blocks/list/points|Points]], [[reference/blocks/list/item|Item]], [[reference/blocks/list/aggregate|Aggregate]], [[reference/blocks/base/demux|Demux]]
