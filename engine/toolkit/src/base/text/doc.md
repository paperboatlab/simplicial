Give a piece of text you set.

## Description

The Text block puts a piece of text on a wire. Use it for a label, the name of a mode, or a word that another block joins, cuts or compares.

Text goes into the ports of the [[reference/blocks/string/index|text blocks]] and into every port that takes any value, such as those of [[display]] and [[say]]. A port for numbers refuses it, and the run stops. To get the number out of a text such as `12.5`, put a [[to_number]] between them.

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
