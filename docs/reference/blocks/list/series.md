---
help: ["simplicial.block.series"]
---

# Series

Make a list of numbers with a fixed step.

![The Series block](series-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `series`

## Description

The Series block gives a list of `count` numbers. The first is `start`, and each one after it is larger by `step`.

Take this block when you know the step, and [[reference/blocks/list/range|Range]] when you know the last number.

## Examples

### Place the posts of a fence

A fence has 5 posts, 2.5 m apart. The first stands at 0 m.

![[reference/blocks/list/series-posts.psf]]

The display shows 0, 2.5, 5, 7.5 and 10, in metres.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | numbers | The list. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `start` | number | `0` | The first number. |
| `step` | number | `1` | Added from one number to the next. A negative one makes the list go down. |
| `count` | whole number from `0` to `1000000` | `10` | How many numbers. `0` gives an empty list. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Blocks:** [[reference/blocks/list/range|Range]], [[reference/blocks/list/item|Item]], [[reference/blocks/list/aggregate|Aggregate]], [[reference/blocks/list/list_length|List Length]]
