Multiply a matrix by a number.

## Description

The Scale matrix block multiplies every element of a matrix by `k`. For a number or a vector, take [[gain]].

## Examples

### Turn a price list into cents

A price list in euros is a matrix. Times 100, it is in cents.

![[scale-matrix.psf]]

The matrix `1.5 2; 0.8 3` becomes 150, 200 in the first row and 80, 300 in the second.

## Inputs

- `a`: The matrix.

## Outputs

- `y`: The matrix with every element times `k`.

## Parameters

- `k`: The number to multiply by.

## See also

- **Blocks:** [[gain]], [[multiply]], [[matrix_constant]], [[identity]]
