---
help: ["simplicial.block.scale"]
---

# Scale matrix

Multiply a matrix by a number.

![The Scale matrix block](scale-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `scale`

## Description

The Scale matrix block multiplies every element of a matrix by `k`. For a number or a vector, take [[reference/blocks/math/gain|Gain]].

## Examples

### Turn a price list into cents

A price list in euros is a matrix. Times 100, it is in cents.

![[reference/blocks/math/scale-matrix.psf]]

The matrix `1.5 2; 0.8 3` becomes 150, 200 in the first row and 80, 300 in the second.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | The matrix. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The matrix with every element times `k`. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `k` | number | `2` | The number to multiply by. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/gain|Gain]], [[reference/blocks/math/multiply|Matrix multiply]], [[reference/blocks/math/matrix_constant|Matrix]], [[reference/blocks/math/identity|Identity]]
