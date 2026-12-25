---
help: ["simplicial.block.item"]
---

# Item

Take one item out of a list.

![The Item block](item-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `item`

## Description

The Item block gives the item at the place `index`. The first item is at 0, the second at 1. A negative `index` counts from the end: −1 is the last item.

When something is connected to `i`, it takes the place of `index` and can change during the run. A place outside the list stops the run with an error, and so does one that isn't a whole number.

With `form` at `points` the list is one of points, and the item is a vector with the coordinates of a point.

## Examples

### Go through a list of temperatures

An oven has to hold 10, 15, 20 and 25 °C, each for a second. An [[reference/blocks/signal/function|f(t)]] with `floor(t)` counts the seconds.

![[reference/blocks/list/item-setpoints.psf]]

![[reference/blocks/list/item-setpoints.csv]]

The run ends before the fourth second, because the list has no item at 4.

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `list` | `numbers` | numbers | The list. |
| `i` | `numbers`, `points` | signal | The place of the item, instead of the setting. |
| `list` | `points` | points | The list. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `numbers` | signal | The item. |
| `y` | `points` | vector | The item. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `numbers`, `points` | `numbers` | Whether the list holds numbers or points. |
| `index` | number | `0` | The place of the item. `0` is the first, `-1` the last. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/list/aggregate|Aggregate]], [[reference/blocks/list/list_length|List Length]], [[reference/blocks/list/series|Series]], [[reference/blocks/base/demux|Demux]]
