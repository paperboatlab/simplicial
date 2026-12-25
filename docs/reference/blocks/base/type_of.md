---
help: ["simplicial.block.type-of"]
---

# Type Of

Tell what kind of value arrives.

![The Type Of block](type_of-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `type_of`

## Description

The Type Of block names the kind of its input. Use it to find out what a wire carries when a block further on doesn't get what it expects.

| Input | Text |
| --- | --- |
| A number, a boolean | `number` |
| A text | `text` |
| A vector or a list of numbers | `vector` |
| A matrix or a list of points | `table` |
| Something else, such as an image | its own name, or `handle` |
| Nothing connected | `empty` |

## Examples

### Look into a wire

![[reference/blocks/base/type_of-points.psf]]

The [[reference/blocks/base/constant|Constant]] holds a matrix, and the Display shows *table*.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | any | The value, of any kind. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text | The name of its kind. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[concepts/blocks-ports-and-values|Blocks, ports and values]]
- **Blocks:** [[reference/blocks/base/to_number|To Number]], [[reference/blocks/base/to_text|To Text]], [[reference/blocks/math/size|Size]]
