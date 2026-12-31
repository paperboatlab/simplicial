Drive an error to zero with proportional, integral and derivative action.

## Description

The PID block turns an error $e$, the wanted value minus the measured one, into a control signal $u$:

$$
U(s) = \left(k_p + \frac{k_i}{s} + k_d\,\frac{n\,s}{s + n}\right) E(s)
$$

The proportional part, `kp`, pushes harder the larger the error is. The integral part, `ki`, grows as long as an error is left, and so removes the one that stays. The derivative part, `kd`, reacts to how fast the error changes, and damps the motion. Its filter coefficient `n` limits how much it amplifies noise.

With `u_min` below `u_max` the output is limited, as a real actuator is. At a limit the integral would go on growing, and the loop would overshoot until it has shrunk again. `anti_windup` prevents that. With `clamp` the integral stops while the error drives it further into the limit. With `back_calc` it shrinks at the rate `kt` while the output is beyond the limit. With `none` it goes on growing.

The gains are settings. With `external_gains` on they can also be signals: the block then has the inputs `kp`, `ki` and `kd`, and other blocks change the gains while the flow runs. A gain without a wire keeps its setting. When `ki` changes, the integral part keeps the value it has and grows faster or slower from there.

**Tune**, in the bar above the block and on its card, finds the gains by how fast and how calm the loop should be, and shows what the loop would do before anything changes: [[guides/run/tune-a-pid|Tune a PID]].

## Examples

### Turn a motor to an angle

A motor has to turn 10 rad, and its amplifier gives 12 V at most. `kp` is 6, `ki` 4, `kd` 1.5 and `n` 50, with `u_min` at −12 and `u_max` at 12.

![[pid-position.psf]]

The target goes to 10 rad at 0.5 s. How far the angle passes it depends on `anti_windup`:

![[pid-position.csv]]

With `none` it goes to 13.1 rad, and with `clamp` to 10.8 rad. With `back_calc`, and `kt` at 1, it hardly passes 10 rad.

### Lower a gain as a boat gets faster

A boat's rudder works harder the faster the boat goes, so a gain that is right at 2 m/s is too high at 10 m/s. Here `external_gains` is on, and an [[function]] gives the gain: 2 divided by the speed.

![[pid-course.psf]]

The boat turns to 30° at 2 m/s. At 8 s it speeds up to 10 m/s, and at 10 s it turns on to 60°:

![[pid-course.csv]]

With the gain by speed both turns are the same. With `kp` fixed at 1, which is right for 2 m/s, the boat swings to 66.2° in the second one.

## Inputs

- `e`: The error: the wanted value minus the measured one.
- `kp`, `ki`: The gain, in place of its setting.
- `kd`: The derivative gain, in place of its setting. It needs an `n` above 0.

## Outputs

- `u`: The control signal.

## Parameters

- `kp`: Proportional gain.
- `ki`: Integral gain. `0` is no integral part.
- `kd`: Derivative gain. `0` is no derivative part.
- `n` (`0` or more): Filter coefficient of the derivative. `0` doesn't filter it.
- `u_min`: Lowest output, used when it is below `u_max`.
- `u_max`: Highest output. Equal to `u_min`, the output isn't limited.
- `anti_windup`: What the integral does while the output is at a limit.
- `kt`: Rate at which `back_calc` shrinks the integral. Higher is faster.
- `external_gains`: Whether the block has inputs for `kp`, `ki` and `kd`.

## Block characteristics

- Signals: A list whose length only shows during the run is computed at the clock step.
- Continuous states: 2; none when `kd` is used with `n` at `0`: the block then runs at the clock step

## Tips

- Let [[guides/run/tune-a-pid|Tune]] find the gains. By hand, start with `kp` alone and raise it until the loop is fast enough. Add `ki` when an error stays, and `kd` with an `n` when the loop overshoots.
- Give `kp`, `ki` and `kd` [[guides/write/use-variables|tunable variables]] to change them while the flow runs, and see their effect at once.
- The analyses of the [control toolkit](https://paperboatlab.org/toolkits/control/) need an `n` above 0 as soon as `kd` isn't 0. They refuse a PID with `external_gains` on, because its gains aren't fixed.

## See also

- **Topics:** [[guides/run/tune-a-pid|Tune a PID]], [[tutorials/closed-loop-control|Tune a motor controller]]
- **Blocks:** [[transfer_fn]], [[integrator]], [[derivative]], [[saturation]], [[sum]]
