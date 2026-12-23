Join lists of coordinates into points.

## Description

The Points block has one input for each name in `names`, and takes a list of numbers at each. The first point gets the first number of every list, the second point the second, and so on.

All lists need the same length, or the run stops with an error. A coordinate that isn't connected is 0.

`units` gives each coordinate a unit. A wire to a block that expects other units is then refused.

## Examples

### Make the points of a parabola

A [[range]] gives x from −2 to 2, and an [[function]] with `x^2` gives y.

![[points-parabola.psf]]

The display shows how many there are, and the first four: `5 points: (-2, 4), (-1, 1), (0, 0), (1, 1), …`

## Inputs

- `x`, `y`: The numbers of one coordinate.

## Outputs

- `points`: The points, in the order of the lists.

## Parameters

- `names`: A name for each coordinate, with spaces or commas between them. `points` is taken.
- `units`: A unit for each name, in the same order, such as `m m`. `-` is none.

## See also

- **Blocks:** [[coordinates]], [[range]], [[aggregate]], [[mux]]
