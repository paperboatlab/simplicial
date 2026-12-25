---
help: ["simplicial.block.inverse"]
---

# Inverse

Get the inverse of a square matrix.

![The Inverse block](inverse-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `inverse`

## Description

The inverse of a matrix undoes it: $A\,A^{-1}$ is the identity matrix.

The matrix must have as many rows as columns. A matrix with the determinant 0 has no inverse and is called singular. Either one stops the run with an error, such as *inverse: the matrix is singular*.

## Examples

### Check that an inverse undoes its matrix

The flow takes the inverse of `2 1; 1 1`, and multiplies the matrix by it.

![[reference/blocks/math/inverse-matrix.psf]]

`shown` has the inverse, and `undone` the product, which is the identity matrix:

$$
A^{-1} = \begin{pmatrix} 1 & -1 \\ -1 & 2 \end{pmatrix}, \qquad A\,A^{-1} = \begin{pmatrix} 1 & 0 \\ 0 & 1 \end{pmatrix}
$$

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | A square matrix. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | Its inverse. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## Tips

- To solve $A\,x = b$, use [[reference/blocks/math/solve|Solve]]. It is more exact than multiplying by the inverse.

## See also

- **Blocks:** [[reference/blocks/math/solve|Solve]], [[reference/blocks/math/determinant|Determinant]], [[reference/blocks/math/multiply|Matrix multiply]], [[reference/blocks/math/identity|Identity]]
