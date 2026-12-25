Add, subtract, multiply, divide or raise two numbers.

## Description

The Arithmetic block computes one operation, chosen in `op`, with `a` on its left and `b` on its right.

A division by 0 gives `Inf`, "infinite", or `-Inf` when `a` is negative. Dividing 0 by 0 gives `NaN`, "not a number", and so does the remainder of any division by 0. A power without a real value, such as a negative number to the power 0.5, gives `NaN` too, and 0 to a negative power gives `Inf`.

The run goes on, and such a value goes into all the blocks behind. A [[display]] shows a dash for it. Where `b` can be 0, keep it above 0 with a [[clamp]], or give another value with an [[if]].

## Examples

### Compute the power of a motor

A motor takes 1.5 A at 12 V. Its electrical power is the product of the two.

![[arithmetic-power.psf]]

The display shows 18, in watts.

### Compare the operations

This is what each operation gives for three pairs of `a` and `b`:

| `op` | Result | 7 and 2 | −7 and 2 | 7 and 0 |
| --- | --- | --- | --- | --- |
| `+` | The sum | 9 | −5 | 7 |
| `-` | The difference | 5 | −9 | 7 |
| `*` | The product | 14 | −14 | 0 |
| `/` | The quotient | 3.5 | −3.5 | `Inf` |
| `%` | The remainder, with the sign of `a` | 1 | −1 | `NaN` |
| `^` | `a` to the power `b` | 49 | 49 | 1 |

## Inputs

- `a`: The number on the left.
- `b`: The number on the right.

## Outputs

- `y`: The result.

## Parameters

- `op`: The operation, read as `a` `op` `b`.

## Tips

- [[sum]] adds or takes away more than two numbers, and an [[function]] takes a whole formula.

## See also

- **Blocks:** [[sum]], [[gain]], [[function]], [[min_max]], [[clamp]]
