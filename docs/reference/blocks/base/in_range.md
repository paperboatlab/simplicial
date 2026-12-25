---
help: ["simplicial.block.in-range"]
---

# In Range

Test whether a number lies between two limits.

![The In Range block](in_range-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `in_range`

## Description

The In Range block tests whether `u` lies between `min` and `max`. The limits are settings, or signals when their ports are connected.

With `form` at `signal` it gives 1 while `u` is in the range and 0 while it isn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` or by `no`.

A value on a limit counts as inside. Switch `inclusive_min` or `inclusive_max` off to leave that limit out.

## Examples

### Show when a room is comfortable

The temperature swings by 4 °C around 20 °C, once in 10 s. The room is comfortable from 18 °C to 22 °C.

![[reference/blocks/base/in_range-comfort.psf]]

The output is 1 whenever the temperature passes through the range:

![[reference/blocks/base/in_range-comfort.csv]]

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `u` | `signal`, `step` | signal | The number to test. |
| `min` | `signal`, `step` | signal | The lower limit, in place of the setting. |
| `max` | `signal`, `step` | signal | The upper limit, in place of the setting. |
| `in` | `step` | step | The path comes in here. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | signal | 1 while `u` is in the range, else 0. |
| `yes` | `step` | step | The path leaves here when `u` is in the range. |
| `no` | `step` | step | The path leaves here when it isn't. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `signal`, `step` | `signal` | `signal` gives 1 or 0, `step` branches the path of a step flow. |
| `min` | number | `0` | The lower limit. Above `max`, nothing is in the range. |
| `max` | number | `1` | The upper limit. |
| `inclusive_min` | on, off | on | Whether a value equal to `min` counts as inside. |
| `inclusive_max` | on, off | on | Whether a value equal to `max` counts as inside. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/base/compare|Compare]], [[reference/blocks/math/threshold|Threshold]], [[reference/blocks/math/clamp|Clamp]], [[reference/blocks/board/lamp|Lamp]]
