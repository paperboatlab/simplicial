Keep a number between two limits that can change.

## Description

The Clamp block passes `u` on while it lies between the limits. Below `min` it gives `min`, above `max` it gives `max`.

Each limit is a setting, or a signal when its port is connected. Limits in the wrong order are swapped.

Where both limits are fixed, take [[saturation]]: the solver then ends a step where the signal reaches a limit, which it doesn't do for this block.

## Examples

### Keep a robot below an allowed speed

A robot speeds up by 1 m/s each second. It may go 2 m/s, and 4 m/s from the third second on: the [[function]] `t < 3 ? 2 : 4` gives that limit.

![[clamp-speed.psf]]

The speed stays at 2 m/s from 2 s on. At 3 s the limit rises, and the speed follows the wish again until it reaches 4 m/s.

![[clamp-speed.csv]]

## Inputs

- `u`: The number.
- `min`: The lower limit, in place of the setting.
- `max`: The upper limit, in place of the setting.

## Outputs

- `y`: `u`, or the limit it has passed.

## Parameters

- `min`: The lower limit, when its port isn't connected.
- `max`: The upper limit, when its port isn't connected.

## See also

- **Blocks:** [[saturation]], [[min_max]], [[in_range]], [[map_range]]
