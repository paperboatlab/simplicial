---
help: ["simplicial.block.text-test"]
---

# Text Test

Test whether a text contains another one.

![The Text Test block](text_test-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `text_test`

## Description

The Text Test block looks for the text at `test` in the one at `text`. `mode` says where: anywhere, at the beginning, or at the end. Capital and small letters are different.

With `form` at `signal` it gives 1 when it finds the text and 0 when it doesn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` or by `no`.

An empty text is in every text, so the block gives 1 when nothing is connected to `test`.

## Examples

### Notice an alarm

`message` gives `ALARM: pump 2 is hot` and `word` gives `ALARM`. Both are [[reference/blocks/string/format|Format]] blocks. `mode` is `starts_with`.

![[reference/blocks/string/text_test-alarm.psf]]

The display shows 1. For the word `hot` the modes give:

| `mode` | Output |
| --- | --- |
| `contains` | 1 |
| `starts_with` | 0 |
| `ends_with` | 1 |

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `text` | `signal`, `step` | text | The text to look in. |
| `test` | `signal`, `step` | text | The text to look for. |
| `in` | `step` | step | The path comes in here. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | signal | 1 when the text is found, else 0. |
| `yes` | `step` | step | The path leaves here when the text is found. |
| `no` | `step` | step | The path leaves here when it isn't. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `signal`, `step` | `signal` | `signal` gives 1 or 0, `step` branches the path of a step flow. |
| `mode` | `contains`, `starts_with`, `ends_with` | `contains` | Where the text has to be. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## Tips

- To find a word in any spelling, lead the text through [[reference/blocks/string/change_case|Change Case]] first.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/string/change_case|Change Case]], [[reference/blocks/base/compare|Compare]], [[reference/blocks/base/if|If]], [[reference/blocks/string/replace|Replace]]
