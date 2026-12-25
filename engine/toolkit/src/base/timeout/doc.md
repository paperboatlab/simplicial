Tell when a time has passed.

## Description

The Timeout block gives 0 at first, and 1 once `delay` milliseconds have passed. It then stays at 1.

While `reset` is above 0 the time starts again. A signal that keeps resetting the block keeps it at 0, so it also tells when something has gone quiet, or has lasted too long.

## Examples

### Warn when a pump runs for too long

`reset` is held while the pump rests, so the time counts only while it runs. The alarm comes after 2 s.

![[timeout-pump.psf]]

The pump runs from 1 s to 2 s, which is short enough, and again from 3 s on. The alarm comes at 5 s:

![[timeout-pump.csv]]

## Inputs

- `reset`: Starts the time again while it is above 0.

## Outputs

- `y`: 1 once the time has passed, else 0.

## Parameters

- `delay` (`0` or more): The time that has to pass. With `0` the output is 1 from the start.

## See also

- **Blocks:** [[interval]], [[now]], [[wait]], [[lamp]]
