---
help: ["simplicial.block.erf"]
---

# Error Function

Get the error function of a number.

![The Error Function block](erf-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `erf`

## Description

The error function describes how something spreads: heat into a wall, a dye into water, measurements around their mean.

$$
\operatorname{erf}(u) = \frac{2}{\sqrt{\pi}} \int_0^u e^{-t^2}\,dt
$$

It is 0 at 0 and comes close to 1 from an input of 2 on, and to −1 on the other side.

## Examples

### Find how warm a wall is inside

A thick wall is heated on one side. After the time $t$, the share of the heating that has arrived at the depth $x$ is $1 - \operatorname{erf}\big(x / (2\sqrt{\alpha t})\big)$. In stone $\alpha$ is about 10⁻⁶ m²/s. The flow asks for a depth of 0.05 m after an hour.

![[reference/blocks/math/erf-wall.psf]]

The display shows 0.556. If the surface is 10 °C warmer than before, the stone 5 cm inside is 5.6 °C warmer.

### See some values

| `u` | −1 | 0 | 0.5 | 1 | 2 |
| --- | --- | --- | --- | --- | --- |
| Output | −0.843 | 0 | 0.521 | 0.843 | 0.995 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | Any number. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The error function of `u`, between −1 and 1. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/distribution|Distribution]], [[reference/blocks/math/gamma|Gamma]], [[reference/blocks/signal/function|f(t)]]
