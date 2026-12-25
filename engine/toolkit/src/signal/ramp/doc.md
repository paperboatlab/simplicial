Rise steadily from a time on.

## Description

The Ramp block gives 0 until the time `start`. From then on it rises by `slope` each second, for as long as the run goes on. A negative `slope` falls.

Machines often start this way, because a sudden jump would shake them.

## Examples

### Start a belt slowly

A belt starts after 1 s and gets faster by 0.5 m/s each second. A [[saturation]] stops the rise at 1 m/s.

![[ramp-belt.psf]]

The belt has its full speed after 3 s:

![[ramp-belt.csv]]

## Inputs

- `t`: A time that replaces the run's.

## Outputs

- `y`: The rising value.

## Parameters

- `start`: Time when the rise starts, in seconds.
- `slope`: Rise in each second.

## Tips

- For a soft start and end, lead the Ramp through [[ease]].

## See also

- **Blocks:** [[ease]], [[step]], [[saturation]], [[lerp]]
