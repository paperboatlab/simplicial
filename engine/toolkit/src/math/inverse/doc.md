Get the inverse of a square matrix.

## Description

The inverse of a matrix undoes it: $A\,A^{-1}$ is the identity matrix.

The matrix must have as many rows as columns. A matrix with the determinant 0 has no inverse and is called singular. Either one stops the run with an error, such as *inverse: the matrix is singular*.

## Examples

### Check that an inverse undoes its matrix

The flow takes the inverse of `2 1; 1 1`, and multiplies the matrix by it.

![[inverse-matrix.psf]]

`shown` has the inverse, and `undone` the product, which is the identity matrix:

$$
A^{-1} = \begin{pmatrix} 1 & -1 \\ -1 & 2 \end{pmatrix}, \qquad A\,A^{-1} = \begin{pmatrix} 1 & 0 \\ 0 & 1 \end{pmatrix}
$$

## Inputs

- `a`: A square matrix.

## Outputs

- `y`: Its inverse.

## Tips

- To solve $A\,x = b$, use [[solve]]. It is more exact than multiplying by the inverse.

## See also

- **Blocks:** [[solve]], [[determinant]], [[multiply]], [[identity]]
