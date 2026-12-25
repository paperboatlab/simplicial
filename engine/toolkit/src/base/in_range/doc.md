Test whether a number lies between two limits.

## Description

The In Range block tests whether `u` lies between `min` and `max`. The limits are settings, or signals when their ports are connected.

With `form` at `signal` it gives 1 while `u` is in the range and 0 while it isn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` or by `no`.

A value on a limit counts as inside. Switch `inclusive_min` or `inclusive_max` off to leave that limit out.

## Examples

### Show when a room is comfortable

The temperature swings by 4 °C around 20 °C, once in 10 s. The room is comfortable from 18 °C to 22 °C.

![[in_range-comfort.psf]]

The output is 1 whenever the temperature passes through the range:

![[in_range-comfort.csv]]

## Inputs

- `u`: The number to test.
- `min`: The lower limit, in place of the setting.
- `max`: The upper limit, in place of the setting.
- `in`: The path comes in here.

## Outputs

- `y`: 1 while `u` is in the range, else 0.
- `yes`: The path leaves here when `u` is in the range.
- `no`: The path leaves here when it isn't.

## Parameters

- `form`: `signal` gives 1 or 0, `step` branches the path of a step flow.
- `min`: The lower limit. Above `max`, nothing is in the range.
- `max`: The upper limit.
- `inclusive_min`: Whether a value equal to `min` counts as inside.
- `inclusive_max`: Whether a value equal to `max` counts as inside.

## See also

- **Blocks:** [[compare]], [[threshold]], [[clamp]], [[lamp]]
