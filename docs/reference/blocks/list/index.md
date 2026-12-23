# List blocks

Lists of numbers and lists of points: make them, and take items, totals and coordinates out of them.

A wire can carry a whole list. A list of numbers holds any amount of them, such as the angles of a path. A list of points holds the coordinates of each point, such as the points of a curve. The wire of a list is heavier than others, and its ports are double rings.

[[reference/blocks/list/range|Range]] and [[reference/blocks/list/series|Series]] make lists. Most math blocks and [[reference/blocks/signal/function|f(t)]] then work on each number, so a Range and `x^2` make a table of squares.

[[reference/blocks/list/points|Points]] joins lists of coordinates into points, and [[reference/blocks/list/coordinates|Coordinates]] takes them apart. [[reference/blocks/list/item|Item]], [[reference/blocks/list/aggregate|Aggregate]] and [[reference/blocks/list/list_length|List Length]] take either kind of list, chosen with `form`.

A vector, such as the one from a [[reference/blocks/base/mux|Mux]], goes where a list of numbers goes. A single number doesn't.

## Blocks

### Make a list

|  | Block | What it does |
| :---: | --- | --- |
| ![Range](range-light.svg) | [[reference/blocks/list/range\|Range]] | Make a list of evenly spaced numbers between two ends. |
| ![Series](series-light.svg) | [[reference/blocks/list/series\|Series]] | Make a list of numbers with a fixed step. |
| ![Points](points-light.svg) | [[reference/blocks/list/points\|Points]] | Join lists of coordinates into points. |

### Take from a list

|  | Block | What it does |
| :---: | --- | --- |
| ![Item](item-light.svg) | [[reference/blocks/list/item\|Item]] | Take one item out of a list. |
| ![Aggregate](aggregate-light.svg) | [[reference/blocks/list/aggregate\|Aggregate]] | Get the sum, the mean, the smallest or the largest number of a list. |
| ![List Length](list_length-light.svg) | [[reference/blocks/list/list_length\|List Length]] | Count the items of a list. |
| ![Coordinates](coordinates-light.svg) | [[reference/blocks/list/coordinates\|Coordinates]] | Take points apart into lists of coordinates. |

## Related information

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[reference/blocks/math/index|Math blocks]], [[reference/blocks/base/mux|Mux]], [[reference/blocks/string/split|Split]], [[reference/blocks/board/display|Display]]

## Contents

### Make a list

```toctree
[[reference/blocks/list/range]]
[[reference/blocks/list/series]]
[[reference/blocks/list/points]]
```

### Take from a list

```toctree
[[reference/blocks/list/item]]
[[reference/blocks/list/aggregate]]
[[reference/blocks/list/list_length]]
[[reference/blocks/list/coordinates]]
```
