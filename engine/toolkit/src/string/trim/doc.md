Take the spaces off the ends of a text.

## Description

The Trim block removes spaces, tabs and line ends before and after a text. Those inside it stay.

Use it on what someone has typed or a device has sent, before you compare it or turn it into a number.

## Examples

### Clean up what someone typed

`typed` gives the text `pump 2` with two spaces before it and one after. The second [[format]] block puts it in square brackets, so that its ends can be seen.

![[trim-typed.psf]]

The display shows *[pump 2]*. Without the Trim the spaces stand between the words and the brackets.

## Inputs

- `text`: The text.

## Outputs

- `y`: The text without the spaces.

## Parameters

- `mode`: Which end to clean. `start` and `end` clean one of them.

## See also

- **Blocks:** [[replace]], [[change_case]], [[substring]], [[to_number]]
