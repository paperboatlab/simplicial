---
help: ["simplicial.block.change-case"]
---

# Change Case

Write a text in capital or small letters.

![The Change Case block](change_case-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `change_case`

## Description

The Change Case block gives its text in capitals with `upper` and in small letters with `lower`. With `title` each word gets a capital at its start and small letters after it: `MOTOR on` becomes `Motor On`. Digits and signs stay as they are.

Letters outside English change too: `über Öl` becomes `ÜBER ÖL`. In capitals, ß becomes SS. An apostrophe doesn't start a new word, so `title` makes `Pump's` of `pump's`.

## Examples

### Find a word in any spelling

A message says `Pump 2 is ON`, and [[reference/blocks/string/text_test|Text Test]] looks for `pump`. In small letters the message contains it. Two [[reference/blocks/string/format|Format]] blocks give the texts.

![[reference/blocks/string/change_case-find.psf]]

The display shows 1. Without the Change Case block it shows 0.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `text` | text | The text. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text | The text with its new letters. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `mode` | `upper`, `lower`, `title` | `lower` | `upper` is CAPITALS, `lower` small letters, `title` A Capital At Each Word. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/string/text_test|Text Test]], [[reference/blocks/string/replace|Replace]], [[reference/blocks/string/trim|Trim]], [[reference/blocks/string/format|Format]]
