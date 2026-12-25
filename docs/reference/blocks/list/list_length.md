---
help: ["simplicial.block.list-length"]
---

# List Length

Count the items of a list.

![The List Length block](list_length-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `list_length`

## Description

The List Length block gives the number of items in its list: numbers, or points with `form` at `points`. An empty list has 0.

## Examples

### Count the values in a line of text

[[reference/blocks/string/split|Split]] takes the numbers out of the text `3.2;4.1;5.9`. A [[reference/blocks/string/format|Format]] block gives that text.

![[reference/blocks/list/list_length-values.psf]]

The display shows 3.

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `list` | `numbers` | numbers | The list. |
| `list` | `points` | points | The list. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `n` | `numbers`, `points` | signal | How many items it has. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `numbers`, `points` | `numbers` | Whether the list holds numbers or points. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/list/item|Item]], [[reference/blocks/list/aggregate|Aggregate]], [[reference/blocks/string/split|Split]], [[reference/blocks/math/size|Size]]
