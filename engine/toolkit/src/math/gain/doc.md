Multiply a signal by a number.

## Description

The Gain block gives $y = k\,u$. It makes a signal larger or smaller, turns its sign when `k` is negative, and changes a unit into another. With a vector, `k` multiplies each element.

## Examples

### Turn a voltage into a temperature

A sensor gives 0.01 V for each °C, so its voltage times 100 is the temperature.

![[gain-sensor.psf]]

At 0.235 V the display shows 23.5, in °C.

## Inputs

- `u`: The signal.

## Outputs

- `y`: The signal times `k`.

## Parameters

- `k`: The number to multiply by. `-1` turns the sign, `0` stops the signal. To multiply by a matrix, take [[multiply]].

## Tips

- To turn `k` up and down while the flow runs, give it a [[guides/write/use-variables|tunable variable]].
- To multiply two signals, take [[arithmetic]] with `op` at `*`.

## See also

- **Blocks:** [[arithmetic]], [[sum]], [[map_range]], [[scale]]
