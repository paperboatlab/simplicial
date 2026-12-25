Take one item out of a list.

## Description

The Item block gives the item at the place `index`. The first item is at 0, the second at 1. A negative `index` counts from the end: −1 is the last item.

When something is connected to `i`, it takes the place of `index` and can change during the run. A place outside the list stops the run with an error, and so does one that isn't a whole number.

With `form` at `points` the list is one of points, and the item is a vector with the coordinates of a point.

## Examples

### Go through a list of temperatures

An oven has to hold 10, 15, 20 and 25 °C, each for a second. An [[function]] with `floor(t)` counts the seconds.

![[item-setpoints.psf]]

![[item-setpoints.csv]]

The run ends before the fourth second, because the list has no item at 4.

## Inputs

- `list`: The list.
- `i`: The place of the item, instead of the setting.

## Outputs

- `y`: The item.

## Parameters

- `form`: Whether the list holds numbers or points.
- `index`: The place of the item. `0` is the first, `-1` the last.

## See also

- **Blocks:** [[aggregate]], [[list_length]], [[series]], [[demux]]
