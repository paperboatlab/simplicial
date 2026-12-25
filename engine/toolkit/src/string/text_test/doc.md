Test whether a text contains another one.

## Description

The Text Test block looks for the text at `test` in the one at `text`. `mode` says where: anywhere, at the beginning, or at the end. Capital and small letters are different.

With `form` at `signal` it gives 1 when it finds the text and 0 when it doesn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` or by `no`.

An empty text is in every text, so the block gives 1 when nothing is connected to `test`.

## Examples

### Notice an alarm

`message` gives `ALARM: pump 2 is hot` and `word` gives `ALARM`. Both are [[format]] blocks. `mode` is `starts_with`.

![[text_test-alarm.psf]]

The display shows 1. For the word `hot` the modes give:

| `mode` | Output |
| --- | --- |
| `contains` | 1 |
| `starts_with` | 0 |
| `ends_with` | 1 |

## Inputs

- `text`: The text to look in.
- `test`: The text to look for.
- `in`: The path comes in here.

## Outputs

- `y`: 1 when the text is found, else 0.
- `yes`: The path leaves here when the text is found.
- `no`: The path leaves here when it isn't.

## Parameters

- `form`: `signal` gives 1 or 0, `step` branches the path of a step flow.
- `mode`: Where the text has to be.

## Tips

- To find a word in any spelling, lead the text through [[change_case]] first.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[change_case]], [[compare]], [[if]], [[replace]]
