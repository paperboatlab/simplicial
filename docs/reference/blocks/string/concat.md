---
help: ["simplicial.block.concat"]
---

# Concat

Join values into one text.

![The Concat block](concat-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `concat`

## Description

The Concat block writes its inputs one after the other, with `separator` between them. Numbers are written with up to 12 digits, vectors and lists in square brackets.

An input that isn't connected is left out, and the separator beside it too. A connected input counts even when its text is empty.

## Examples

### Make a label

A label joins a name and a number: `separator` is `-`.

![[reference/blocks/string/concat-label.psf]]

The display shows *motor-7*.

## Ports

### Inputs

The parameter `inputs` sets how many there are. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a`, `b` | any | The values to join. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text | The text. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `separator` | text | empty | What stands between two values. Empty, they touch. |
| `inputs` | whole number from `1` to `26` | `2` | How many inputs the block has. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/string/format|Format]], [[reference/blocks/string/split|Split]], [[reference/blocks/base/to_text|To Text]], [[reference/blocks/base/constant|Constant]]
