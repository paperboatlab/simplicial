Make a list of evenly spaced numbers between two ends.

## Description

The Range block gives a list of `count` numbers. The first is `start`, the last is `stop`, and the others lie between them at equal distances.

Take this block when you know the last number, and [[series]] when you know the distance.

## Examples

### Make a table of squares

A Range from 0 to 4 with 5 numbers goes into an [[function]] with `x^2`, which works on each number.

![[range-squares.psf]]

The display shows 0, 1, 4, 9 and 16.

## Outputs

- `y`: The list.

## Parameters

- `start`: The first number.
- `stop`: The last number. Below `start`, the list goes down.
- `count` (whole number from `0` to `1000000`): How many numbers. `1` gives `start`, `0` an empty list.

## See also

- **Blocks:** [[series]], [[points]], [[item]], [[function]]
