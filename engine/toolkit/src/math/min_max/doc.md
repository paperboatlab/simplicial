Get the smallest or the largest of several numbers.

## Description

The Min / Max block compares its inputs at every moment and passes the smallest or the largest on. `inputs` says how many it has, up to 26.

An input that isn't connected counts as 0. Remove the ports you don't need, or that 0 may be the smallest.

## Examples

### Find the coldest point of a tank

Three sensors measure the temperature of a tank: 21.5 °C at the top, 19 °C in the middle and 22.3 °C at the bottom.

![[min_max-coldest.psf]]

The display shows 19, in °C.

## Inputs

- `a`, `b`: One number each. Not connected, it is 0.

## Outputs

- `y`: The smallest or the largest input.

## Parameters

- `mode`: Whether the block gives the smallest or the largest input.
- `inputs` (whole number from `1` to `26`): How many inputs the block has.

## See also

- **Blocks:** [[clamp]], [[compare]], [[aggregate]], [[sum]]
