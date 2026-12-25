---
help: ["simplicial.block.text"]
---

# Text

Give a piece of text you set.

![The Text block](text-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `text`

## Description

The Text block puts a piece of text on a wire. Use it for a label, the name of a mode, or a word that another block joins, cuts or compares.

Text goes into the ports of the [[reference/blocks/string/index|text blocks]] and into every port that takes any value, such as those of [[reference/blocks/board/display|Display]] and [[reference/blocks/step/say|Say]]. A port for numbers refuses it, and the run stops. To get the number out of a text such as `12.5`, put a [[reference/blocks/base/to_number|To Number]] between them.

## Examples

### Put a label in front of a number

Concat joins the label and the level into one text.

![[reference/blocks/base/text-label.psf]]

The Display shows *Level: 1.25*.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | any | The text. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `value` | text | `hello` | The text, spaces included. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Blocks:** [[reference/blocks/string/concat|Concat]], [[reference/blocks/string/format|Format]], [[reference/blocks/base/to_number|To Number]], [[reference/blocks/string/text_test|Text Test]]
