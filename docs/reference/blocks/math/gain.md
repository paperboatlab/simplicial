---
help: ["simplicial.block.gain"]
---

# Gain

Multiply a signal by a number.

![The Gain block](gain-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `gain`

## Description

The Gain block gives $y = k\,u$. It makes a signal larger or smaller, turns its sign when `k` is negative, and changes a unit into another. With a vector, `k` multiplies each element.

## Examples

### Turn a voltage into a temperature

A sensor gives 0.01 V for each °C, so its voltage times 100 is the temperature.

![[reference/blocks/math/gain-sensor.psf]]

At 0.235 V the display shows 23.5, in °C.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The signal. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The signal times `k`. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `k` | number | `1` | The number to multiply by. `-1` turns the sign, `0` stops the signal. To multiply by a matrix, take [[reference/blocks/math/multiply\|Matrix multiply]]. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- To turn `k` up and down while the flow runs, give it a [[guides/write/use-variables|tunable variable]].
- To multiply two signals, take [[reference/blocks/math/arithmetic|Arithmetic]] with `op` at `*`.

## See also

- **Blocks:** [[reference/blocks/math/arithmetic|Arithmetic]], [[reference/blocks/math/sum|Sum]], [[reference/blocks/math/map_range|Map Range]], [[reference/blocks/math/scale|Scale matrix]]
