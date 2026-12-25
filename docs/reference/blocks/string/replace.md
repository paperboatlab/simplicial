---
help: ["simplicial.block.replace"]
---

# Replace

Replace a word or a sign in a text.

![The Replace block](replace-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `replace`

## Description

The Replace block looks for `find` in its text and puts `replace` in its place. With an empty `replace` it takes the found text out. With an empty `find` it changes nothing.

It replaces every place where it finds the text, or the first one with `all` off. Capital and small letters are different.

## Examples

### Read a number with a comma

Some devices write `12,5` for 12.5, which [[reference/blocks/base/to_number|To Number]] can't read. The block turns the comma into a point. A [[reference/blocks/string/format|Format]] block gives the text.

![[reference/blocks/string/replace-comma.psf]]

The display shows 12.5, now as a number.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `text` | text | The text. |
| `find` | text | The text to look for, in place of the setting. |
| `replace` | text | The text to put there, in place of the setting. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text | The changed text. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `find` | text | empty | The text to look for. |
| `replace` | text | empty | The text that takes its place. |
| `all` | on, off | on | Whether it replaces every place or the first one. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/string/text_test|Text Test]], [[reference/blocks/string/trim|Trim]], [[reference/blocks/string/split|Split]], [[reference/blocks/base/to_number|To Number]]
