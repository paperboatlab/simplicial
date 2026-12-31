Multiply two matrices.

## Description

The Matrix multiply block gives the product $A\,B$. Each element of the result is a row of `a` times a column of `b`, element by element, added up.

`a` needs as many columns as `b` has rows, or the run stops with an error. The order counts: $A\,B$ and $B\,A$ are different matrices.

A list goes in as a column, and a product of 1 by 1 is a number wherever a number is asked. So a state feedback $u = -K x$ with a one-row $K$ is `K` on `a`, the list of states on `b`, and the product into a [[gain]] of `-1`.

## Examples

### Add up two orders

A shop sells two products, for 5 € and 4 €. One customer orders 2 of the first and 1 of the second, another orders 3 of the second. Each order is a row.

![[multiply-prices.psf]]

The display shows a matrix of two rows, 14 and 12. The first order costs 14 €, the second 12 €.

## Inputs

- `a`: The matrix on the left.
- `b`: The matrix on the right.

## Outputs

- `y`: The product, with the rows of `a` and the columns of `b`.

## Tips

- [[scale]] multiplies a matrix by one number. [[gain]] doesn't take a matrix.

## See also

- **Blocks:** [[constant]], [[scale]], [[transpose]], [[solve]]
