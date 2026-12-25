---
help: ["simplicial.block.arithmetic"]
---

# Arithmetic

Add, subtract, multiply, divide or raise two numbers.

![The Arithmetic block](arithmetic-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `arithmetic`

## Description

The Arithmetic block computes one operation, chosen in `op`, with `a` on its left and `b` on its right.

A division by 0 gives 0, and so does its remainder. The run goes on when a divisor passes 0, so test the divisor with [[reference/blocks/base/compare|Compare]] where a 0 would hide a mistake.

A power without a real value, such as a negative number to the power 0.5, gives `NaN`, "not a number". 0 to a negative power gives `Inf`.

## Examples

### Compute the power of a motor

A motor takes 1.5 A at 12 V. Its electrical power is the product of the two.

![[reference/blocks/math/arithmetic-power.psf]]

The display shows 18, in watts.

### Compare the operations

This is what each operation gives for three pairs of `a` and `b`:

| `op` | Result | 7 and 2 | −7 and 2 | 7 and 0 |
| --- | --- | --- | --- | --- |
| `+` | The sum | 9 | −5 | 7 |
| `-` | The difference | 5 | −9 | 7 |
| `*` | The product | 14 | −14 | 0 |
| `/` | The quotient | 3.5 | −3.5 | 0 |
| `%` | The remainder, with the sign of `a` | 1 | −1 | 0 |
| `^` | `a` to the power `b` | 49 | 49 | 1 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal | The number on the left. |
| `b` | signal | The number on the right. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The result. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `op` | `+`, `-`, `*`, `/`, `%`, `^` | `+` | The operation, read as `a` `op` `b`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- [[reference/blocks/math/sum|Sum]] adds or takes away more than two numbers, and an [[reference/blocks/signal/function|f(t)]] takes a whole formula.

## See also

- **Blocks:** [[reference/blocks/math/sum|Sum]], [[reference/blocks/math/gain|Gain]], [[reference/blocks/signal/function|f(t)]], [[reference/blocks/math/min_max|Min / Max]]
