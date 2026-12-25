---
help: ["simplicial.block.trim"]
---

# Trim

Take the spaces off the ends of a text.

![The Trim block](trim-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `trim`

## Description

The Trim block removes spaces, tabs and line ends before and after a text. Those inside it stay.

Use it on what someone has typed or a device has sent, before you compare it or turn it into a number.

## Examples

### Clean up what someone typed

`typed` gives the text `pump 2` with two spaces before it and one after. The second [[reference/blocks/string/format|Format]] block puts it in square brackets, so that its ends can be seen.

![[reference/blocks/string/trim-typed.psf]]

The display shows *[pump 2]*. Without the Trim the spaces stand between the words and the brackets.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `text` | text | The text. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text | The text without the spaces. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `mode` | `both`, `start`, `end` | `both` | Which end to clean. `start` and `end` clean one of them. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/string/replace|Replace]], [[reference/blocks/string/change_case|Change Case]], [[reference/blocks/string/substring|Substring]], [[reference/blocks/base/to_number|To Number]]
