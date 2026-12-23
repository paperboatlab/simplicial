Make an identity matrix.

## Description

The Identity block gives a square matrix with ones on its diagonal and zeros elsewhere. A matrix multiplied by it stays as it is.

## Examples

### Make a diagonal matrix

[[scale]] multiplies the identity matrix by 5.

![[identity-diagonal.psf]]

The display shows a matrix with 5 on its diagonal:

$$
\begin{pmatrix} 5 & 0 & 0 \\ 0 & 5 & 0 \\ 0 & 0 & 5 \end{pmatrix}
$$

## Outputs

- `y`: The matrix.

## Parameters

- `n` (whole number from `1` to `256`): Its number of rows and of columns.

## See also

- **Blocks:** [[matrix_constant]], [[scale]], [[multiply]], [[inverse]]
