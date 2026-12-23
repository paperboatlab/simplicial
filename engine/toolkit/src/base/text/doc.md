Give a piece of text you set.

## Description

The Text block puts a piece of text on a wire. Use it for a label, the name of a mode, or a word that another block joins, cuts or compares.

Text belongs in ports that take any value, such as those of [[concat]] and [[format]]. A port for numbers reads it as 0. To get the number out of a text such as `12.5`, put a [[to_number]] between them.

> [!warning] Known fault
> A block whose input takes only text, such as [[change_case]] or [[length]], refuses a wire from this block. Put a [[to_text]] between them, or let a [[format]] block give the text.

## Examples

### Put a label in front of a number

Concat joins the label and the level into one text.

![[text-label.psf]]

The Display shows *Level: 1.25*.

## Outputs

- `y`: The text.

## Parameters

- `value`: The text, spaces included.

## See also

- **Blocks:** [[concat]], [[format]], [[to_number]], [[text_test]]
