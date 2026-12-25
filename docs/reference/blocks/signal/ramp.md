---
help: ["simplicial.block.ramp"]
---

# Ramp

Rise steadily from a time on.

![The Ramp block](ramp-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `ramp`

## Description

The Ramp block gives 0 until the time `start`. From then on it rises by `slope` each second, for as long as the run goes on. A negative `slope` falls.

Machines often start this way, because a sudden jump would shake them.

## Examples

### Start a belt slowly

A belt starts after 1 s and gets faster by 0.5 m/s each second. A [[reference/blocks/math/saturation|Saturation]] stops the rise at 1 m/s.

![[reference/blocks/signal/ramp-belt.psf]]

The belt has its full speed after 3 s:

![[reference/blocks/signal/ramp-belt.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal | A time that replaces the run's. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The rising value. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `start` | number | `0` | Time when the rise starts, in seconds. |
| `slope` | number | `1` | Rise in each second. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- For a soft start and end, lead the Ramp through [[reference/blocks/signal/ease|Ease]].

## See also

- **Blocks:** [[reference/blocks/signal/ease|Ease]], [[reference/blocks/signal/step|Step]], [[reference/blocks/math/saturation|Saturation]], [[reference/blocks/math/lerp|Lerp]]
