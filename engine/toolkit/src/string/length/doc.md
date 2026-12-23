Count the letters of a text.

## Description

The Length block gives the number of letters in its text. Spaces, digits and signs count too. An empty text has 0.

> [!warning] Known fault
> A letter such as ü or é counts as two, and some other signs as three or four. Use the block only for texts with the letters A to Z, digits and plain signs.

## Examples

### Check a serial number

The serial numbers of a device have 7 letters. A [[format]] block gives `SN-2041`.

![[length-serial.psf]]

The display shows 7. A [[compare]] behind it can tell a number that is too short.

## Inputs

- `text`: The text.

## Outputs

- `y`: The number of letters.

## See also

- **Blocks:** [[substring]], [[text_test]], [[list_length]], [[compare]]
