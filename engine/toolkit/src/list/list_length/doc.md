Count the items of a list.

## Description

The List Length block gives the number of items in its list: numbers, or points with `form` at `points`. An empty list has 0.

## Examples

### Count the values in a line of text

[[split]] takes the numbers out of the text `3.2;4.1;5.9`. A [[format]] block gives that text.

![[list_length-values.psf]]

The display shows 3.

## Inputs

- `list`: The list.

## Outputs

- `n`: How many items it has.

## Parameters

- `form`: Whether the list holds numbers or points.

## See also

- **Blocks:** [[item]], [[aggregate]], [[split]], [[size]]
