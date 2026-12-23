Write a text in capital or small letters.

## Description

The Change Case block gives its text in capitals with `upper`, in small letters with `lower`, and with a capital at the start of each word with `title`. Digits and signs stay as they are.

> [!warning] Known fault
> Only the letters A to Z change: ü, é and others stay as they are. With `title`, a letter after an apostrophe becomes a capital too. Type the text the way you need it where this matters.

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
