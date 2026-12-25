Take points apart into lists of coordinates.

## Description

The Coordinates block does the opposite of [[points]]: it has one output for each name in `names`, and each gives the list of one coordinate.

The points need as many coordinates as there are names. A wire with others is refused.

## Examples

### Find the highest point of a curve

The points of the curve $y = 4 - x^2$ go into the block. [[aggregate]] takes the largest number of the list `y`.

![[coordinates-highest.psf]]

The display shows 4, the height at x = 0.

## Inputs

- `points`: The points.

## Outputs

- `x`, `y`: The numbers of one coordinate, in the order of the points.

## Parameters

- `names`: A name for each coordinate, with spaces or commas between them. `points` is taken.
- `units`: A unit for each name, in the same order, such as `m m`. `-` is none.

## See also

- **Blocks:** [[points]], [[item]], [[aggregate]], [[demux]]
