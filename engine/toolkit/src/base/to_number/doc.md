Read a number out of a text.

## Description

The To Number block turns its input into a number. A number stays as it is. A text is read when it holds a number and nothing else, apart from spaces around it. `true` and `false` are read as 1 and 0.

Anything else gives `fallback`: a word, a number with a unit behind it, an empty text, a list.

## Examples

### Calculate with a typed value

![[to_number-text.psf]]

The text `12.5` becomes a number, and the Display shows 25. With a `fallback` of −1, other inputs give:

| Input | Output |
| --- | --- |
| `12.5` | 12.5 |
| `1e3` | 1000 |
| `true` | 1 |
| `1,5` | −1 |
| `3 m` | −1 |
| `pump` | −1 |

## Inputs

- `in`: The value, of any kind.
- `fallback`: What to give when there is no number, in place of the setting.

## Outputs

- `y`: The number.

## Parameters

- `fallback`: What to give when the input holds no number.

## See also

- **Blocks:** [[to_text]], [[to_boolean]], [[split]], [[type_of]]
