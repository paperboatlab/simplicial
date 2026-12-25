Keep a signal between a minimum and a maximum.

## Description

The Saturation block passes its input on while it lies between `min` and `max`. Below `min` it gives `min`, above `max` it gives `max`. An amplifier or a valve does the same: it has a largest value, whatever you ask for.

The solver ends a step where the input reaches a limit, so the corner is computed exactly.

## Examples

### Limit the voltage of an amplifier

A controller asks for a voltage that swings by 20 V. The amplifier gives 12 V at most, in both directions.

![[saturation-voltage.psf]]

The voltage follows the wish up to 12 V and stays there until the wish is smaller again:

![[saturation-voltage.csv]]

## Inputs

- `u`: The signal.

## Outputs

- `y`: `u`, or the limit it has passed.

## Parameters

- `min`: Lowest output.
- `max`: Highest output. Below `min`, the output is always `max`.

## Tips

- A [[pid]] has limits of its own, `u_min` and `u_max`. Use those for its output, so that its integral part knows about them.

## See also

- **Blocks:** [[clamp]], [[deadband]], [[pid]], [[threshold]]
