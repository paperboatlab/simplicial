# Substring

Take a piece out of a text.

![The Substring block](substring-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `substring`

## Description

The Substring block gives `length` letters of its text, from the place `start` on. The first letter is at 0. A negative `start` counts from the end: with −2 the piece has the last two letters.

With `length` below 0 the piece goes to the end of the text. A piece that would go beyond the end stops there.

> [!warning] Known fault
> A letter such as ü or é counts as two or more, and a cut in the middle of one stops the run with an error. Cut such texts with [[reference/blocks/string/split|Split]] instead.

## Examples

### Take a date apart

`date` is a [[reference/blocks/string/format|Format]] block that gives `2026-03-14`. `year` has `start` at 0 and `length` at 4, `day` has `start` at −2.

![[reference/blocks/string/substring-date.psf]]

`year_shown` shows 2026 and `day_shown` shows 14.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `text` | text | The text. |
| `start` | signal | The place of the first letter, instead of the setting. |
| `length` | signal | How many letters, instead of the setting. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text | The piece. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `start` | number | `0` | The place of the first letter. Below 0, it counts from the end. |
| `length` | number | `-1` | How many letters. Below 0, all the rest. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/string/split|Split]], [[reference/blocks/string/trim|Trim]], [[reference/blocks/string/length|Length]], [[reference/blocks/string/text_test|Text Test]]
