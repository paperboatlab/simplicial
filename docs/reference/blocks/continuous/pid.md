# PID

Drive an error to zero with proportional, integral and derivative action.

![The PID block](pid-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `pid`

## Description

The PID block turns an error $e$, the wanted value minus the measured one, into a control signal $u$:

$$
U(s) = \left(k_p + \frac{k_i}{s} + k_d\,\frac{n\,s}{s + n}\right) E(s)
$$

The proportional part, `kp`, pushes harder the larger the error is. The integral part, `ki`, grows as long as an error is left, and so removes the one that stays. The derivative part, `kd`, reacts to how fast the error changes, and damps the motion. Its filter coefficient `n` limits how much it amplifies noise.

With `u_min` below `u_max` the output is limited, as a real actuator is. At a limit the integral would go on growing, and the loop would overshoot until it has shrunk again. `anti_windup` prevents that. With `clamp` the integral stops while the error drives it further into the limit. With `back_calc` it shrinks at the rate `kt` while the output is beyond the limit. With `none` it goes on growing.

## Examples

### Turn a motor to an angle

A motor has to turn 10 rad, and its amplifier gives 12 V at most. `kp` is 6, `ki` 4, `kd` 1.5 and `n` 50, with `u_min` at −12 and `u_max` at 12.

![[reference/blocks/continuous/pid-position.psf]]

The target goes to 10 rad at 0.5 s. The angle passes it by 0.75 rad 1.5 s later and then settles on it.

![[reference/blocks/continuous/pid-position.csv]]

How far it goes depends on `anti_windup`:

| `anti_windup` | Highest angle |
| --- | --- |
| `none` | 13.1 rad |
| `clamp` | 10.8 rad |
| `back_calc`, with `kt` at 1 | 10.0 rad |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `e` | signal | The error: the wanted value minus the measured one. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The control signal. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `kp` | number | `1` |  | Proportional gain. |
| `ki` | number | `0` |  | Integral gain. `0` is no integral part. |
| `kd` | number | `0` |  | Derivative gain. `0` is no derivative part. |
| `n` | number, `0` or more | `0` | rad/s | Filter coefficient of the derivative. `0` doesn't filter it. |
| `u_min` | number | `0` |  | Lowest output, used when it is below `u_max`. |
| `u_max` | number | `0` |  | Highest output. Equal to `u_min`, the output isn't limited. |
| `anti_windup` | `none`, `clamp`, `back_calc` | `clamp` |  | What the integral does while the output is at a limit. |
| `kt` | number | `1` |  | Rate at which `back_calc` shrinks the integral. Higher is faster. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out. A vector is computed at the clock step. |
| Direct feedthrough | Yes |
| Continuous states | 2; none for a vector, or when `kd` is used with `n` at `0`: the block then runs at the clock step |

## Tips

- Start with `kp` alone and raise it until the loop is fast enough. Add `ki` when an error stays, and `kd` with an `n` when the loop overshoots.
- Give `kp`, `ki` and `kd` [[guides/write/use-variables|tunable variables]] to change them while the flow runs, and see their effect at once.
- The analyses of the [control toolkit](https://paperboatlab.org/toolkits/control/) need an `n` above 0 as soon as `kd` isn't 0.

## See also

- **Topics:** [[tutorials/closed-loop-control|Closed-loop control]], [[guides/see-results/plot-with-the-scope|Plot with the Scope]]
- **Blocks:** [[reference/blocks/continuous/transfer_fn|Transfer function]], [[reference/blocks/continuous/integrator|Integrator]], [[reference/blocks/continuous/derivative|Derivative]], [[reference/blocks/math/saturation|Saturation]], [[reference/blocks/math/sum|Sum]]
