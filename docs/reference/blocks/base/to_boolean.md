---
help: ["simplicial.block.to-boolean"]
---

# To Boolean

Read any value as yes or no.

![The To Boolean block](to_boolean-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `to_boolean`

## Description

The To Boolean block gives 1 or 0. It is made for values that come from outside the flow, such as an option or a typed word.

A number gives 1 unless it is 0. A text gives 0 when it is empty or reads `0`, `false`, `no` or `off`, in capitals or not, and 1 otherwise. A list or a matrix gives 1 when something is in it.

A condition in the logic blocks holds only above 0. This block also gives 1 for a negative number.

## Examples

### Read a setting

![[reference/blocks/base/to_boolean-mode.psf]]

The word `off` gives 0. Other inputs give:

| Input | Output |
| --- | --- |
| 0.5 | 1 |
| −1 | 1 |
| 0 | 0 |
| `yes` | 1 |
| `pump` | 1 |
| `No` | 0 |
| An empty text | 0 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | any | The value, of any kind. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | 1 for yes, 0 for no. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/base/constant|Constant]], [[reference/blocks/base/to_number|To Number]], [[reference/blocks/string/text_test|Text Test]], [[reference/blocks/math/threshold|Threshold]]
