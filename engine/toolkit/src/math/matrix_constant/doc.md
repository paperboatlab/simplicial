Give a matrix that you type.

## Description

The Matrix block gives the same matrix all the time. Type its rows with `;` between them, and the numbers of a row with spaces: `1 2; 3 4` has the rows 1 2 and 3 4. Commas, new lines and brackets work too.

Every row needs the same number of columns. A single column, such as `2; 1`, is how a list of numbers goes into a matrix block. A text that is no matrix stops the run before it starts, with the row or the word that is wrong.

## Examples

### Rotate a point

The matrix `0 -1; 1 0` turns a point by 90° around the origin. The point 2, 1 is a matrix of one column.

![[matrix_constant-rotate.psf]]

The display shows a matrix of two rows, −1 and 2: the point has moved to −1, 2.

## Outputs

- `y`: The matrix.

## Parameters

- `values`: The rows of the matrix.

## Tips

- `values` can also take a [[guides/write/use-variables|matrix variable]], so that several blocks share one matrix.

## See also

- **Blocks:** [[multiply]], [[identity]], [[solve]], [[state_space]]
