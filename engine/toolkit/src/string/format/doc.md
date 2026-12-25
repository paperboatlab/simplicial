Fill values into a sentence.

## Description

The Format block gives the text in `template`. Each name in braces becomes an input, and its value takes the place of the name: with `Tank {name}: {level} m` the block has the inputs `name` and `level`.

Numbers are written with up to 12 digits, vectors and lists in square brackets. A name that isn't connected leaves its place empty. For a brace in the text, type it twice: `{{` or `}}`.

A template without a name gives a fixed text.

## Examples

### Write a line for a report

The name of a tank and its level go into one line. `template` is `Tank {name}: {level} m`.

![[format-report.psf]]

The display shows *Tank north: 2.5 m*.

## Inputs

- `name`: The value for the name in the template, of any kind.

## Outputs

- `y`: The text.

## Parameters

- `template`: The text, with the names of the inputs in braces.

## Tips

- To write fewer digits, round the number first. An [[function]] with `round(x * 100) / 100` keeps two.

## See also

- **Blocks:** [[concat]], [[constant]], [[to_text]], [[say]]
