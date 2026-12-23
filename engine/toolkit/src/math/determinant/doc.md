Get the determinant of a square matrix.

## Description

The determinant says how much a matrix stretches an area or a volume. It is negative when the matrix also mirrors it, and 0 when the matrix flattens it.

A matrix with the determinant 0 has no inverse, so [[inverse]] and [[solve]] can't take it. Test it here first where a matrix changes during the run.

The matrix must have as many rows as columns. Another one stops the run with an error, and so does an empty one.

## Examples

### Measure the area between two sides

The sides of a leaning field are 3 m along x, and 1 m along x with 2 m along y. They are the columns of the matrix `3 1; 0 2`.

![[determinant-area.psf]]

The display shows 6: the field has an area of 6 m².

## Inputs

- `a`: A square matrix.

## Outputs

- `det`: Its determinant, a number.

## See also

- **Blocks:** [[matrix_constant]], [[inverse]], [[solve]], [[size]]
