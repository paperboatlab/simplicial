---
help: ["simplicial.block.to-text"]
---

# To Text

Write a value as text.

![The To Text block](to_text-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `to_text`

## Description

The To Text block writes its input as text. A number gets up to 12 digits, without zeros at the end. A list is written in square brackets, and a matrix as a list of its rows.

To put words around a value, use [[reference/blocks/string/format|Format]]. To write fewer digits, round the number first: an [[reference/blocks/signal/function|f(t)]] with `round(x * 100) / 100` keeps two.

## Examples

### See how a number is written

One divided by three goes into To Text, and Length counts the characters.

![[reference/blocks/base/to_text-level.psf]]

The text is `0.333333333333`, so the Display shows 14. Other inputs give:

| Input | Text |
| --- | --- |
| 1 | `1` |
| 0.1 + 0.2 | `0.3` |
| Boolean, on | `1` |
| Range from 0 to 1 with 3 numbers | `[0, 0.5, 1]` |
| Matrix `1 2; 3 4` | `[[1, 2], [3, 4]]` |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | any | The value, of any kind. Not connected, the text is empty. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text | The text. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/string/format|Format]], [[reference/blocks/string/concat|Concat]], [[reference/blocks/base/to_number|To Number]], [[reference/blocks/string/length|Length]]
