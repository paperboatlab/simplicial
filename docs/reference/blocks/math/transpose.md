---
help: ["simplicial.block.transpose"]
---

# Transpose

Swap the rows and the columns of a matrix.

![The Transpose block](transpose-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `transpose`

## Description

The Transpose block turns rows into columns: the element in row 1 and column 2 moves to row 2 and column 1. A matrix of one column becomes one row.

## Examples

### Turn two rows into two columns

![[reference/blocks/math/transpose-matrix.psf]]

The matrix `1 2 3; 4 5 6` has two rows. The result has three:

$$
\begin{pmatrix} 1 & 4 \\ 2 & 5 \\ 3 & 6 \end{pmatrix}
$$

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | The matrix. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The matrix with rows and columns swapped. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/matrix_constant|Matrix]], [[reference/blocks/math/multiply|Matrix multiply]], [[reference/blocks/math/inverse|Inverse]], [[reference/blocks/math/size|Size]]
