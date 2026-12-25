Count the letters of a text.

## Description

The Length block gives the number of letters in its text. Spaces, digits and signs count too, and so do letters outside English: `Grüße` has 5. An empty text has 0.

## Examples

### Check a serial number

The serial numbers of a device have 7 letters. A [[format]] block gives `SN-2041`.

![[length-serial.psf]]

The display shows 7. A [[compare]] behind it can tell a number that is too short.

## Inputs

- `text`: The text.

## Outputs

- `y`: The number of letters.

## Tips

- An accent can be stored as a character of its own, as in some files from a Mac. Then é counts as two letters.

## See also

- **Blocks:** [[substring]], [[text_test]], [[list_length]], [[compare]]
