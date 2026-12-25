---
help: ["simplicial.block.clamp"]
---

# Clamp

Keep a number between two limits that can change.

![The Clamp block](clamp-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `clamp`

## Description

The Clamp block passes `u` on while it lies between the limits. Below `min` it gives `min`, above `max` it gives `max`.

Each limit is a setting, or a signal when its port is connected. Limits in the wrong order are swapped.

Where both limits are fixed, take [[reference/blocks/math/saturation|Saturation]]: the solver then ends a step where the signal reaches a limit, which it doesn't do for this block.

## Examples

### Keep a robot below an allowed speed

A robot speeds up by 1 m/s each second. It may go 2 m/s at first, and 4 m/s from 3 s on: the [[reference/blocks/signal/function|f(t)]] `t < 3 ? 2 : 4` gives that limit.

![[reference/blocks/math/clamp-speed.psf]]

The speed stays at 2 m/s from 2 s on. At 3 s the limit rises, and the speed follows the wish again until it reaches 4 m/s:

![[reference/blocks/math/clamp-speed.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The number. |
| `min` | signal | The lower limit, in place of the setting. |
| `max` | signal | The upper limit, in place of the setting. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | `u`, or the limit it has passed. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `min` | number | `0` | The lower limit, when its port isn't connected. |
| `max` | number | `1` | The upper limit, when its port isn't connected. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/saturation|Saturation]], [[reference/blocks/math/min_max|Min / Max]], [[reference/blocks/base/in_range|In Range]], [[reference/blocks/math/map_range|Map Range]]
