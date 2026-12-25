---
help: ["simplicial.block.identity"]
---

# Identity

Make an identity matrix.

![The Identity block](identity-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `identity`

## Description

The Identity block gives a square matrix with ones on its diagonal and zeros elsewhere. A matrix multiplied by it stays as it is.

## Examples

### Make a diagonal matrix

[[reference/blocks/math/scale|Scale matrix]] multiplies the identity matrix by 5.

![[reference/blocks/math/identity-diagonal.psf]]

The display shows a matrix with 5 on its diagonal:

$$
\begin{pmatrix} 5 & 0 & 0 \\ 0 & 5 & 0 \\ 0 & 0 & 5 \end{pmatrix}
$$

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The matrix. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `n` | whole number from `1` to `256` | `2` | Its number of rows and of columns. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Blocks:** [[reference/blocks/math/matrix_constant|Matrix]], [[reference/blocks/math/scale|Scale matrix]], [[reference/blocks/math/multiply|Matrix multiply]], [[reference/blocks/math/inverse|Inverse]]
