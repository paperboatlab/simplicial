Solve a system of linear equations.

## Description

The Solve block finds the $x$ for which $A\,x = b$. Each row of `a` holds the factors of one equation, and the same row of `b` its right side.

There must be as many equations as unknowns, so `a` is square. Equations that depend on each other have no single solution: the run then stops with *solve: a is singular*. `b` may have several columns, and each of them gives a column of `x`.

## Examples

### Find two prices

Two coffees and a tea cost 5 €, and a coffee costs 1 € more than a tea:

$$
2c + t = 5, \qquad c - t = 1
$$

![[solve-prices.psf]]

The display shows a matrix of two rows, 2 and 1: a coffee costs 2 € and a tea 1 €.

## Inputs

- `a`: The factors, a square matrix.
- `b`: The right sides, with as many rows as `a`.

## Outputs

- `x`: The unknowns, one in each row.

## See also

- **Blocks:** [[inverse]], [[matrix_constant]], [[multiply]], [[determinant]]
