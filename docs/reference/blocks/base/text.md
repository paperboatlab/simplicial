# Text

Give a piece of text you set.

![The Text block](text-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `text`

## Description

The Text block puts a piece of text on a wire. Use it for a label, the name of a mode, or a word that another block joins, cuts or compares.

Text belongs in ports that take any value, such as those of [[reference/blocks/string/concat|Concat]] and [[reference/blocks/string/format|Format]]. A port for numbers reads it as 0. To get the number out of a text such as `12.5`, put a [[reference/blocks/base/to_number|To Number]] between them.

> [!warning] Known fault
> A block whose input takes only text, such as [[reference/blocks/string/change_case|Change Case]] or [[reference/blocks/string/length|Length]], refuses a wire from this block. Put a [[reference/blocks/base/to_text|To Text]] between them, or let a [[reference/blocks/string/format|Format]] block give the text.

## Examples

### Put a label in front of a number

Concat joins the label and the level into one text.

![[reference/blocks/base/text-label.psf]]

The Display shows *Level: 1.25*.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The text. |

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
