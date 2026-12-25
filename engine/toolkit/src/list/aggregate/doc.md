Get the sum, the mean, the smallest or the largest number of a list.

## Description

The Aggregate block turns a list into one number, by the operation in `op`.

With `form` at `points` it works on each coordinate and gives a vector. The `mean` is then the middle of the points, and `min` and `max` are two corners of the box around them.

The sum of an empty list is 0. The other operations have no answer for one, and stop the run with an error.

## Examples

### Add the numbers from 1 to 100

![[aggregate-sum.psf]]

The display shows 5050. For the shorter list 1, 2, 3, 4 the operations give:

| `op` | Output |
| --- | --- |
| `sum` | 10 |
| `mean` | 2.5 |
| `min` | 1 |
| `max` | 4 |

## Inputs

- `list`: The list.

## Outputs

- `y`: The result. One number for each coordinate with `points`.

## Parameters

- `form`: Whether the list holds numbers or points.
- `op`: What the block computes.

## See also

- **Blocks:** [[sum]], [[min_max]], [[item]], [[list_length]]
