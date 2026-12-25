Write a value as text.

## Description

The To Text block writes its input as text. A number gets up to 12 digits, without zeros at the end. A list is written in square brackets, and a matrix as a list of its rows.

To put words around a value, use [[format]]. To write fewer digits, round the number first: an [[function]] with `round(x * 100) / 100` keeps two.

## Examples

### See how a number is written

One divided by three goes into To Text, and Length counts the characters.

![[to_text-level.psf]]

The text is `0.333333333333`, so the Display shows 14. Other inputs give:

| Input | Text |
| --- | --- |
| 1 | `1` |
| 0.1 + 0.2 | `0.3` |
| Boolean, on | `1` |
| Range from 0 to 1 with 3 numbers | `[0, 0.5, 1]` |
| Matrix `1 2; 3 4` | `[[1, 2], [3, 4]]` |

## Inputs

- `in`: The value, of any kind. Not connected, the text is empty.

## Outputs

- `y`: The text.

## See also

- **Blocks:** [[format]], [[concat]], [[to_number]], [[length]]
