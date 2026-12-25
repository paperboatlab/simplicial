Switch on for a part of each period.

## Description

The Pulse block gives `amplitude` for the first part of each period, and 0 for the rest. `width` says how long that part is, in percent. The first period starts at `delay`, and before it the output is 0.

The solver ends a step at each edge, so a short pulse isn't missed.

## Examples

### Open a valve for a part of the time

A valve lets 2 l/s through. It opens every 2 s for a quarter of the time, first after 1 s: `amplitude` is 2, `period` 2, `width` 25 and `delay` 1.

![[pulse-valve.psf]]

Each time it is open for half a second and lets 1 l through. The [[integrator]] counts the litres, 4 after four times:

![[pulse-valve.csv]]

## Inputs

- `t`: A time that replaces the run's.

## Outputs

- `y`: `amplitude` while the pulse is on, else 0.

## Parameters

- `amplitude`: Output during a pulse.
- `period` (more than `0`): Time from one pulse to the next.
- `width` (from `0` to `100`): How long a pulse lasts. `0` is never on, `100` always.
- `delay`: Time when the first pulse starts.

## Tips

- Pulses of different `width` control a heater or a motor that can only be on or off. The mean of the output is `amplitude` times the width.

## See also

- **Blocks:** [[square]], [[step]], [[interval]], [[relay]]
