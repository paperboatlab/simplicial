Compute any formula you type.

## Description

The f(t) block computes the formula in `f`. In it, `t` is the time in seconds. Every other name becomes an input of the block: `price * litres` has the inputs `price` and `litres`. When you change a name, the wire to the old input goes away.

On a board that runs for days, `t` gets coarse: after a day it moves in steps of 8 ms, after a month in steps of 0.25 s. A [[sine]], [[square]], [[pulse]] or [[step]] stays as fine as at the start.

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

![[function-drag.psf]]

`f` is `0.5 * 1.2 * size * speed^2`. At 30 m/s the display shows 324, in newtons.

### Draw a shake that dies away

With `t` as its only name, `2 * exp(-t) * cos(6 * t)` needs no input.

![[function-wave.psf]]

![[function-wave.csv]]

## Inputs

- `t`: The time, in seconds. Not connected, it is the run's.

## Outputs

- `y`: The result.

## Parameters

- `f`: The formula. An input that isn't connected counts as 0 in it.

## Tips

- Write every multiplication: `2 * pi`, because `2 pi` is a mistake.
- A division by 0 gives `Inf`, and the root of a negative number `NaN`. Guard them with a choice, such as `x > 0 ? 1 / x : 0`.

## See also

- **Topics:** [[guides/write/use-variables|Use variables]]
- **Blocks:** [[arithmetic]], [[sum]], [[sine]], [[integrator]]
