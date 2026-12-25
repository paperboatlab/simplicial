---
help: ["simplicial.block.size"]
---

# Size

Get the number of rows and columns of a matrix.

![The Size block](size-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `size`

## Description

The Size block counts the rows and the columns of the matrix at its input. With nothing connected it gives 0 for both.

## Examples

### Count rows and columns

![[reference/blocks/math/size-matrix.psf]]

The matrix `1 2 3; 4 5 6` has 2 rows and 3 columns.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | The matrix. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `rows` | signal | How many rows it has. |
| `cols` | signal | How many columns it has. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/matrix_constant|Matrix]], [[reference/blocks/math/transpose|Transpose]], [[reference/blocks/math/multiply|Matrix multiply]], [[reference/blocks/string/length|Length]]
