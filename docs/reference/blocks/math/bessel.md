---
help: ["simplicial.block.bessel"]
---

# Bessel

Get the Bessel function of a number.

![The Bessel block](bessel-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `bessel`

## Description

Bessel functions describe waves and heat in round things, such as the skin of a drum, a pipe or a cooling fin. The block gives one of four kinds, of the order $\nu$ set in `order`.

`J` and `Y` swing and get smaller, as the waves on a pond around a stone. They solve

$$
u^2 y'' + u\,y' + (u^2 - \nu^2)\,y = 0
$$

`I` and `K` don't swing: `I` grows and `K` dies away. They solve the same equation with $-(u^2 + \nu^2)$ in place of the bracket.

`Y` and `K` take an input of 0 or more, and are infinite at 0: `Y` gives `-Inf` there, and `K` gives `Inf`. `J` and `I` take an input below 0 only with a whole `order`. Any other input stops the run with an error.

## Examples

### Draw the shape of a drum's skin

At its lowest note, a drum's skin has the shape of `J` with `order` 0. The rim, where the skin can't move, is where the function first reaches 0, at 2.4048. The flow takes a point halfway to the rim.

![[reference/blocks/math/bessel-drum.psf]]

The display shows 0.67: this point moves 0.67 times as far as the middle. Other points give:

| Distance from the middle, rim at 1 | Height, middle at 1 |
| --- | --- |
| 0 | 1 |
| 0.25 | 0.912 |
| 0.5 | 0.670 |
| 0.75 | 0.338 |
| 1 | 0 |

### Compare the four kinds

With `order` at 0, the kinds give:

| `u` | `J` | `Y` | `I` | `K` |
| --- | --- | --- | --- | --- |
| 0 | 1 | `-Inf` | 1 | `Inf` |
| 0.5 | 0.938 | −0.445 | 1.064 | 0.924 |
| 1 | 0.765 | 0.088 | 1.266 | 0.421 |
| 2 | 0.224 | 0.510 | 2.280 | 0.114 |
| 5 | −0.178 | −0.309 | 27.24 | 0.004 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The number, 0 or more for `Y` and `K`. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The value of the function. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `order` | number | `0` | The order $\nu$, a fraction too. Below 0 it counts as 0. |
| `kind` | `J`, `Y`, `I`, `K` | `J` | `J` and `Y` swing, `I` grows, `K` dies away. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/math/gamma|Gamma]], [[reference/blocks/math/erf|Error Function]], [[reference/blocks/signal/function|f(t)]]
