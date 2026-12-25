Write a text in capital or small letters.

## Description

The Change Case block gives its text in capitals with `upper` and in small letters with `lower`. With `title` each word gets a capital at its start and small letters after it: `MOTOR on` becomes `Motor On`. Digits and signs stay as they are.

Letters outside English change too: `über Öl` becomes `ÜBER ÖL`. In capitals, ß becomes SS. An apostrophe doesn't start a new word, so `title` makes `Pump's` of `pump's`.

## Examples

### Find a word in any spelling

A message says `Pump 2 is ON`, and [[text_test]] looks for `pump`. In small letters the message contains it. Two [[format]] blocks give the texts.

![[change_case-find.psf]]

The display shows 1. Without the Change Case block it shows 0.

## Inputs

- `text`: The text.

## Outputs

- `y`: The text with its new letters.

## Parameters

- `mode`: `upper` is CAPITALS, `lower` small letters, `title` A Capital At Each Word.

## See also

- **Blocks:** [[text_test]], [[replace]], [[trim]], [[format]]
