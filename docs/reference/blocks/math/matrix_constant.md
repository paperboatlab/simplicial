---
help: ["simplicial.block.matrix-constant"]
---

# Matrix

Give a matrix that you type.

![The Matrix block](matrix_constant-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `matrix_constant`

## Description

The Matrix block gives the same matrix all the time. Type its rows with `;` between them, and the numbers of a row with spaces: `1 2; 3 4` has the rows 1 2 and 3 4. Commas, new lines and brackets work too.

Every row needs the same number of columns. A single column, such as `2; 1`, is how a list of numbers goes into a matrix block. A text that is no matrix stops the run before it starts, with the row or the word that is wrong.

## Examples

### Rotate a point

The matrix `0 -1; 1 0` turns a point by 90° around the origin. The point 2, 1 is a matrix of one column.

![[reference/blocks/math/matrix_constant-rotate.psf]]

The display shows a matrix of two rows, −1 and 2: the point has moved to −1, 2.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The matrix. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `values` | matrix | `1 0; 0 1` | The rows of the matrix. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## Tips

- `values` can also take a [[guides/write/use-variables|matrix variable]], so that several blocks share one matrix.

## See also

- **Blocks:** [[reference/blocks/math/multiply|Matrix multiply]], [[reference/blocks/math/identity|Identity]], [[reference/blocks/math/solve|Solve]], [[reference/blocks/continuous/state_space|State space]]
