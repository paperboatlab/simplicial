Read any value as yes or no.

## Description

The To Boolean block gives 1 or 0. It is made for values that come from outside the flow, such as an option or a typed word.

A number gives 1 unless it is 0. A text gives 0 when it is empty or reads `0`, `false`, `no` or `off`, in capitals or not, and 1 otherwise. A list or a matrix gives 1 when something is in it.

A condition in the logic blocks holds only above 0. This block also gives 1 for a negative number.

## Examples

### Read a setting

![[to_boolean-mode.psf]]

The word `off` gives 0. Other inputs give:

| Input | Output |
| --- | --- |
| 0.5 | 1 |
| −1 | 1 |
| 0 | 0 |
| `yes` | 1 |
| `pump` | 1 |
| `No` | 0 |
| An empty text | 0 |

## Inputs

- `in`: The value, of any kind.

## Outputs

- `y`: 1 for yes, 0 for no.

## See also

- **Blocks:** [[constant]], [[to_number]], [[text_test]], [[threshold]]
