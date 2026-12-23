Swap the rows and the columns of a matrix.

## Description

The Transpose block turns rows into columns: the element in row 1 and column 2 moves to row 2 and column 1. A matrix of one column becomes one row.

## Examples

### Turn two rows into two columns

![[transpose-matrix.psf]]

The matrix `1 2 3; 4 5 6` has two rows. The result has three:

$$
\begin{pmatrix} 1 & 4 \\ 2 & 5 \\ 3 & 6 \end{pmatrix}
$$

## Inputs

- `a`: The matrix.

## Outputs

- `y`: The matrix with rows and columns swapped.

## See also

- **Blocks:** [[matrix_constant]], [[multiply]], [[inverse]], [[size]]
