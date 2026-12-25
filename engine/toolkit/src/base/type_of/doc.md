Tell what kind of value arrives.

## Description

The Type Of block names the kind of its input. Use it to find out what a wire carries when a block further on doesn't get what it expects.

| Input | Text |
| --- | --- |
| A number, a boolean | `number` |
| A text | `text` |
| A vector or a list of numbers | `vector` |
| A matrix or a list of points | `table` |
| Something else, such as an image | its own name, or `handle` |
| Nothing connected | `empty` |

## Examples

### Look into a wire

![[type_of-points.psf]]

The [[constant]] holds a matrix, and the Display shows *table*.

## Inputs

- `in`: The value, of any kind.

## Outputs

- `y`: The name of its kind.

## See also

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[to_number]], [[to_text]], [[size]]
