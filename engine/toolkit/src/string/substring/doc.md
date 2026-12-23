Take a piece out of a text.

## Description

The Substring block gives `length` letters of its text, from the place `start` on. The first letter is at 0. A negative `start` counts from the end: with −2 the piece has the last two letters.

With `length` below 0 the piece goes to the end of the text. A piece that would go beyond the end stops there.

> [!warning] Known fault
> A letter such as ü or é counts as two or more, and a cut in the middle of one stops the run with an error. Cut such texts with [[split]] instead.

## Examples

### Take a date apart

`date` is a [[format]] block that gives `2026-03-14`. `year` has `start` at 0 and `length` at 4, `day` has `start` at −2.

![[substring-date.psf]]

`year_shown` shows 2026 and `day_shown` shows 14.

## Inputs

- `text`: The text.
- `start`: The place of the first letter, instead of the setting.
- `length`: How many letters, instead of the setting.

## Outputs

- `y`: The piece.

## Parameters

- `start`: The place of the first letter. Below 0, it counts from the end.
- `length`: How many letters. Below 0, all the rest.

## See also

- **Blocks:** [[split]], [[trim]], [[length]], [[text_test]]
