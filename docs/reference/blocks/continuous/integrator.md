# Integrator

Add up a signal over time.

![The Integrator block](integrator-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `integrator`

## Description

The Integrator block gives the integral of its input, starting from `initial`:

$$
y(t) = y_0 + \int_0^t u(\tau)\,d\tau
$$

It turns a rate into an amount: a flow into a level, an acceleration into a speed, a speed into a position. A model written as a differential equation $\dot{y} = f(y, u)$ becomes a flow with one Integrator for each state: the right-hand side goes into `u`, and `y` goes back into the right-hand side.

With `limit` on, the output stays between `lower` and `upper`. At a limit the block stops integrating in that direction, and it leaves the limit as soon as the input points the other way.

When `reset` rises above 0, the output goes back to `initial`. Holding it high does nothing more: the block integrates on until the next rise.

> [!warning] Known fault
> `solver` has no effect on this block: the run's solver integrates it, whatever is chosen. Choose the solver in the [[reference/run-settings|run settings]] instead.

## Examples

### Build a motor from its equation

A small motor turns at 2 rad/s for each volt, and needs 0.5 s to get there. Its speed $\omega$ follows from the voltage $v$:

$$
\dot{\omega} = \frac{2\,v - \omega}{0.5}
$$

The Sum block takes the speed from $2\,v$, the Gain after it divides by 0.5 s, and the Integrator makes the speed from the result.

![[reference/blocks/continuous/integrator-motor.psf]]

At 0.5 s the voltage goes from 0 V to 12 V. The speed is 15.2 rad/s after another 0.5 s and settles at 24 rad/s.

![[reference/blocks/continuous/integrator-motor.csv]]

[[reference/blocks/continuous/transfer_fn|Transfer function]] writes the same motor in one block.

### Stop a valve at its ends

A drive opens a valve by a tenth of its travel each second, or closes it as fast. The opening is the integral of that, with `limit` on, `lower` at 0 and `upper` at 1.

![[reference/blocks/continuous/integrator-valve.psf]]

The valve is open after 10 s and stays there while the drive goes on pushing. The drive turns round at 15 s, and the valve starts to close at once.

![[reference/blocks/continuous/integrator-valve.csv]]

A [[reference/blocks/math/saturation|Saturation]] block behind an Integrator without limits would start to close the valve at 20 s: the integral has then grown to 1.5 and first has to come back to 1.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal | The rate, in units of the output for each second. Not connected, it is 0. |
| `reset` | signal | Puts the output back to `initial` when it rises above 0. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The integral. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `initial` | number | `0` | Output at the start and after a reset, moved inside the limits. |
| `solver` | `auto`, `rk4`, `rk45`, `rk2`, `euler`, `discrete`, `cvode`, `ida` | `auto` | Has no effect: see the known fault above. |
| `limit` | on, off | off | Keeps the output between `lower` and `upper`. |
| `lower` | number | `-1` | One of the two limits, used with `limit` on. |
| `upper` | number | `1` | The other limit. The larger of the two is the upper one. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out. The run's solver integrates a number. A vector's elements are integrated once each clock step with their input held, which is less exact in a feedback loop. |
| Direct feedthrough | No: a feedback loop may pass through the block |
| Continuous states | 1 |

## See also

- **Topics:** [[concepts/sample-times-and-solvers|Sample times and solvers]], [[tutorials/closed-loop-control|Tune a motor controller]]
- **Blocks:** [[reference/blocks/continuous/transfer_fn|Transfer function]], [[reference/blocks/continuous/state_space|State space]], [[reference/blocks/continuous/derivative|Derivative]], [[reference/blocks/discrete/discrete_integrator|Discrete integrator]]
