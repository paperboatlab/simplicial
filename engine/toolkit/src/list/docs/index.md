# List blocks

Lists of numbers and lists of points: make them, and take items, totals and coordinates out of them.

A wire can carry a whole list. A list of numbers holds any amount of them, such as the angles of a path. A list of points holds the coordinates of each point, such as the points of a curve. The wire of a list is heavier than others, and its ports are double rings.

[[range]] and [[series]] make lists. Most math blocks and [[function]] then work on each number, so a Range and `x^2` make a table of squares.

[[points]] joins lists of coordinates into points, and [[coordinates]] takes them apart. [[item]], [[aggregate]] and [[list_length]] take either kind of list, chosen with `form`.

A vector, such as the one from a [[mux]], goes where a list of numbers goes. A single number doesn't.

## Blocks

### Make a list

- `range`, `series`, `points`

### Take from a list

- `item`, `aggregate`, `list_length`, `coordinates`

## Related information

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[toolkit:math|Math blocks]], [[mux]], [[split]], [[display]]
