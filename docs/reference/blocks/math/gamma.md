---
help: ["simplicial.block.gamma"]
---

# Gamma

Get the gamma function of a number, its logarithm or its digamma.

![The Gamma block](gamma-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `gamma`

## Description

The gamma function carries the factorial on to numbers that aren't whole: $\Gamma(n) = (n - 1)!$ for a whole $n$, and a smooth curve in between. `mode` chooses what the block gives:

- `gamma` gives $\Gamma(u)$. It grows fast, and above 171.6 it is larger than any number a signal can carry.
- `log` gives $\ln|\Gamma(u)|$, which has a value for large inputs too.
- `digamma` gives the slope of that logarithm.

At 0 and at negative whole numbers none of them has a value. Such an input stops the run with an error, and so does a `gamma` that is too large.

## Examples

### Compute a factorial

5! is the product of the numbers from 1 to 5. It is the gamma function of 6.

![[reference/blocks/math/gamma-factorial.psf]]

The display shows 120.

### Compare the modes

| `u` | `gamma` | `log` | `digamma` |
| --- | --- | --- | --- |
| 0.5 | 1.772 | 0.572 | −1.964 |
| 1 | 1 | 0 | −0.577 |
| 2 | 1 | 0 | 0.423 |
| 5 | 24 | 3.178 | 1.506 |
| 10 | 362 880 | 12.80 | 2.252 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | Any number except 0 and the negative whole numbers. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The value of the chosen function. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `mode` | `gamma`, `log`, `digamma` | `gamma` | The gamma function, its logarithm or its digamma. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/bessel|Bessel]], [[reference/blocks/math/erf|Error Function]], [[reference/blocks/math/distribution|Distribution]], [[reference/blocks/signal/function|f(t)]]
