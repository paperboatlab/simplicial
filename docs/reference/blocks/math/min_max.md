---
help: ["simplicial.block.min-max"]
---

# Min / Max

Get the smallest or the largest of several numbers.

![The Min / Max block](min_max-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `min_max`

## Description

The Min / Max block compares its inputs at every moment and passes the smallest or the largest on. `inputs` says how many it has, up to 26.

An input that isn't connected counts as 0. Remove the ports you don't need, or that 0 may be the smallest.

## Examples

### Find the coldest point of a tank

Three sensors measure the temperature of a tank: 21.5 °C at the top, 19 °C in the middle and 22.3 °C at the bottom.

![[reference/blocks/math/min_max-coldest.psf]]

The display shows 19, in °C.

## Ports

### Inputs

The parameter `inputs` sets how many there are. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a`, `b` | signal | One number each. Not connected, it is 0. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The smallest or the largest input. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `mode` | `min`, `max` | `min` | Whether the block gives the smallest or the largest input. |
| `inputs` | whole number from `1` to `26` | `2` | How many inputs the block has. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/clamp|Clamp]], [[reference/blocks/base/compare|Compare]], [[reference/blocks/list/aggregate|Aggregate]], [[reference/blocks/math/sum|Sum]]
