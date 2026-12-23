Join values into one text.

## Description

The Concat block writes its inputs one after the other, with `separator` between them. Numbers are written with up to 12 digits, vectors and lists in square brackets.

An input that isn't connected is left out. Connect them from `a` on, or the text starts with the separator.

## Examples

### Make a label

A label joins a name and a number: `separator` is `-`.

![[concat-label.psf]]

The display shows *motor-7*.

## Inputs

- `a`, `b`: The values to join.

## Outputs

- `y`: The text.

## Parameters

- `separator`: What stands between two values. Empty, they touch.
- `inputs` (whole number from `1` to `26`): How many inputs the block has.

## See also

- **Blocks:** [[format]], [[split]], [[to_text]], [[text]]
