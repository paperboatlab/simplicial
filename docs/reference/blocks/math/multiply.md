---
help: ["simplicial.block.multiply"]
---

# Matrix multiply

Multiply two matrices.

![The Matrix multiply block](multiply-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `multiply`

## Description

The Matrix multiply block gives the product $A\,B$. Each element of the result is a row of `a` times a column of `b`, element by element, added up.

`a` needs as many columns as `b` has rows, or the run stops with an error. The order counts: $A\,B$ and $B\,A$ are different matrices.

A list goes in as a column, and a product of 1 by 1 is a number wherever a number is asked. So a state feedback $u = -K x$ with a one-row $K$ is `K` on `a`, the list of states on `b`, and the product into a [[reference/blocks/math/gain|Gain]] of `-1`.

## Examples

### Add up two orders

A shop sells two products, for 5 € and 4 €. One customer orders 2 of the first and 1 of the second, another orders 3 of the second. Each order is a row.

![[reference/blocks/math/multiply-prices.psf]]

The display shows a matrix of two rows, 14 and 12. The first order costs 14 €, the second 12 €.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | The matrix on the left. |
| `b` | signal | The matrix on the right. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The product, with the rows of `a` and the columns of `b`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## Tips

- [[reference/blocks/math/scale|Scale matrix]] multiplies a matrix by one number. [[reference/blocks/math/gain|Gain]] doesn't take a matrix.

## See also

- **Blocks:** [[reference/blocks/base/constant|Constant]], [[reference/blocks/math/scale|Scale matrix]], [[reference/blocks/math/transpose|Transpose]], [[reference/blocks/math/solve|Solve]]
