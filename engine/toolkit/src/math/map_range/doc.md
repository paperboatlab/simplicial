Turn a number from one range into another.

## Description

The Map Range block draws a straight line through two points: `in_min` gives `out_min`, and `in_max` gives `out_max`. Any other input lies on the same line.

An input beyond the range gives an output beyond the other range, unless `clamp` is on. The output range may run backwards, with `out_min` above `out_max`. With `in_min` equal to `in_max` the output is `out_min`.

Each of the four ends is a setting, or a signal when its port is connected.

## Examples

### Read a level sensor

A level sensor sends 4 mA for an empty tank and 20 mA for a full one, 5 m high.

![[map_range-level.psf]]

At 12 mA the display shows 2.5, in metres. Other currents give:

| Current (mA) | `clamp` off | `clamp` on |
| --- | --- | --- |
| 3 | −0.31 | 0 |
| 4 | 0 | 0 |
| 12 | 2.5 | 2.5 |
| 20 | 5 | 5 |
| 22 | 5.63 | 5 |

## Inputs

- `u`: The number in the first range.
- `in_min`, `in_max`, `out_min`, `out_max`: The end, in place of the setting.

## Outputs

- `y`: The number in the second range.

## Parameters

- `in_min`: Start of the input's range.
- `in_max`: End of the input's range.
- `out_min`: Output at `in_min`.
- `out_max`: Output at `in_max`.
- `clamp`: Whether the output stays between `out_min` and `out_max`.

## See also

- **Blocks:** [[lerp]], [[gain]], [[clamp]], [[wrap_angle]]
