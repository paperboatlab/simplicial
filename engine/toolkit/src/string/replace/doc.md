Replace a word or a sign in a text.

## Description

The Replace block looks for `find` in its text and puts `replace` in its place. With an empty `replace` it takes the found text out. With an empty `find` it changes nothing.

It replaces every place where it finds the text, or the first one with `all` off. Capital and small letters are different.

## Examples

### Read a number with a comma

Some devices write `12,5` for 12.5, which [[to_number]] can't read. The block turns the comma into a point. A [[format]] block gives the text.

![[replace-comma.psf]]

The display shows 12.5, now as a number.

## Inputs

- `text`: The text.
- `find`: The text to look for, in place of the setting.
- `replace`: The text to put there, in place of the setting.

## Outputs

- `y`: The changed text.

## Parameters

- `find`: The text to look for.
- `replace`: The text that takes its place.
- `all`: Whether it replaces every place or the first one.

## See also

- **Blocks:** [[text_test]], [[trim]], [[split]], [[to_number]]
