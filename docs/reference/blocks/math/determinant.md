---
help: ["simplicial.block.determinant"]
---

# Determinant

Get the determinant of a square matrix.

![The Determinant block](determinant-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `determinant`

## Description

The determinant says how much a matrix stretches an area or a volume. It is negative when the matrix also mirrors it, and 0 when the matrix flattens it.

A matrix with the determinant 0 has no inverse, so [[reference/blocks/math/inverse|Inverse]] and [[reference/blocks/math/solve|Solve]] can't take it. Test it here first where a matrix changes during the run.

The matrix must have as many rows as columns. Another one stops the run with an error, and so does an empty one.

## Examples

### Measure the area between two sides

The sides of a leaning field are 3 m along x, and 1 m along x with 2 m along y. They are the columns of the matrix `3 1; 0 2`.

![[reference/blocks/math/determinant-area.psf]]

The display shows 6: the field has an area of 6 m².

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | A square matrix. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `det` | signal | Its determinant, a number. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/matrix_constant|Matrix]], [[reference/blocks/math/inverse|Inverse]], [[reference/blocks/math/solve|Solve]], [[reference/blocks/math/size|Size]]
