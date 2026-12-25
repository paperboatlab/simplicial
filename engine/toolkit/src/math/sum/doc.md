Add signals, or take them away.

## Description

The Sum block has one input for each sign in `signs`. It adds an input with a `+` and takes one with a `-` away. `+-` gives the first input minus the second: the error in a control loop.

Vectors of the same size are added element by element, and a number is added to each element.

## Examples

### Find the error of a control loop

A tank should have 10 m of water and has 8.5 m. `signs` is `+-`.

![[sum-error.psf]]

The display shows 1.5: the level is 1.5 m too low.

## Inputs

- `a`, `b`: One signal for each sign. Not connected, it is 0.

## Outputs

- `y`: The sum.

## Parameters

- `signs`: A `+` or a `-` for each input, up to 26. Other characters don't count.

## Tips

- For a formula with other operations, take one [[function]] block.

## See also

- **Topics:** [[tutorials/closed-loop-control|Tune a motor controller]]
- **Blocks:** [[gain]], [[arithmetic]], [[pid]], [[aggregate]]
