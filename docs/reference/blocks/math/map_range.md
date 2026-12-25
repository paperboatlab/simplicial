---
help: ["simplicial.block.map-range"]
---

# Map Range

Turn a number from one range into another.

![The Map Range block](map_range-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `map_range`

## Description

The Map Range block draws a straight line through two points: `in_min` gives `out_min`, and `in_max` gives `out_max`. Any other input lies on the same line.

An input beyond the range gives an output beyond the other range, unless `clamp` is on. The output range may run backwards, with `out_min` above `out_max`. With `in_min` equal to `in_max` the output is `out_min`.

Each of the four ends is a setting, or a signal when its port is connected.

## Examples

### Read a level sensor

A level sensor sends 4 mA for an empty tank and 20 mA for a full one, 5 m high.

![[reference/blocks/math/map_range-level.psf]]

At 12 mA the display shows 2.5, in metres. Other currents give:

| Current (mA) | `clamp` off | `clamp` on |
| --- | --- | --- |
| 3 | −0.31 | 0 |
| 4 | 0 | 0 |
| 12 | 2.5 | 2.5 |
| 20 | 5 | 5 |
| 22 | 5.63 | 5 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The number in the first range. |
| `in_min`, `in_max`, `out_min`, `out_max` | signal | The end, in place of the setting. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The number in the second range. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `in_min` | number | `0` | Start of the input's range. |
| `in_max` | number | `1` | End of the input's range. |
| `out_min` | number | `0` | Output at `in_min`. |
| `out_max` | number | `100` | Output at `in_max`. |
| `clamp` | on, off | off | Whether the output stays between `out_min` and `out_max`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/lerp|Lerp]], [[reference/blocks/math/gain|Gain]], [[reference/blocks/math/clamp|Clamp]], [[reference/blocks/math/wrap_angle|Wrap Angle]]
