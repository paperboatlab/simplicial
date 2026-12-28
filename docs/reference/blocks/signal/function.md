---
help: ["simplicial.block.function"]
---

# f(t)

Compute any formula you type.

![The f(t) block](function-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `function`

## Description

The f(t) block computes the formula in `f`. In it, `t` is the time in seconds. Every other name becomes an input of the block: `price * litres` has the inputs `price` and `litres`. When you change a name, the wire to the old input goes away.

On a board that runs for days, `t` gets coarse: after a day it moves in steps of 8 ms, after a month in steps of 0.25 s. A [[reference/blocks/signal/sine|Sine]], [[reference/blocks/signal/square|Square]], [[reference/blocks/signal/pulse|Pulse]] or [[reference/blocks/signal/step|Step]] stays as fine as at the start.

A formula can hold:

- numbers such as `0.5` or `1.5e3`, and the constants `pi` and `e`;
- `+`, `-`, `*`, `/`, `%` for the remainder, `^` for a power, and brackets;
- comparisons with `>`, `>=`, `<`, `<=`, `==` and `!=`, which give 1 or 0;
- `&&` for and, `||` for or, `!` for not;
- a choice: `c ? a : b` is `a` when `c` isn't 0, else `b`;
- functions of one number: `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `sinh`, `cosh`, `tanh`, `exp`, `log`, `log10`, `sqrt`, `abs`, `floor`, `ceil`, `round`, `sign`, `frac`;
- functions of more: `atan2(y, x)`, `min(a, b)`, `max(a, b)`, `mod(a, b)`, `pow(a, b)`, `clamp(u, low, high)`.

Angles are in radians, `log` is the natural logarithm, and `frac` is the part after the decimal point.

A mistake in the formula stops the run before it starts. The message names the place, such as *f: at 10: expected ")"*.

## Examples

### Compute the drag of a car

The air holds a car back with a force of $\tfrac{1}{2}\,\rho\,C_d A\,v^2$. The air's density $\rho$ is 1.2 kg/m³, and `size` stands for $C_d A$, here 0.6 m².

![[reference/blocks/signal/function-drag.psf]]

`f` is `0.5 * 1.2 * size * speed^2`. At 30 m/s the display shows 324, in newtons.

### Draw a shake that dies away

With `t` as its only name, `2 * exp(-t) * cos(6 * t)` needs no input.

![[reference/blocks/signal/function-wave.psf]]

![[reference/blocks/signal/function-wave.csv]]

## Ports

### Inputs

One input for each name that `f` uses. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal | The time, in seconds. Not connected, it is the run's. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The result. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `f` | text | `sin(t)` | The formula. An input that isn't connected counts as 0 in it. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- Write every multiplication: `2 * pi`, because `2 pi` is a mistake.
- A division by 0 gives `Inf`, and the root of a negative number `NaN`. Guard them with a choice, such as `x > 0 ? 1 / x : 0`.

## See also

- **Topics:** [[guides/write/use-variables|Use variables]]
- **Blocks:** [[reference/blocks/math/arithmetic|Arithmetic]], [[reference/blocks/math/sum|Sum]], [[reference/blocks/signal/sine|Sine]], [[reference/blocks/continuous/integrator|Integrator]]
