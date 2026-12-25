---
help: ["simplicial.block.signal-switch"]
---

# Signal switch

Pass one of two signals on, chosen by a third.

![The Signal switch block](signal_switch-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `signal_switch`

## Description

The Signal switch block has a signal in the middle, `u2`, that decides. While it meets the `criterion`, the block passes `u1` on, else `u3`.

The solver ends a step where the block switches, so the change comes at the right moment. Both signals are computed all the time, the unused one too.

## Examples

### Go on without a broken sensor

A temperature sensor breaks after 2 s and gives 25 °C from then on. A flow that controls a heater takes an estimate of 19 °C instead.

![[reference/blocks/math/signal_switch-sensor.psf]]

`working` is 1 until 2 s and 0 from then on. The temperature used is the sensor's, then the estimate:

![[reference/blocks/math/signal_switch-sensor.csv]]

### Compare the criteria

With a `threshold` of 0.5, the block passes on:

| `criterion` | `u2` = 0 | `u2` = 0.5 | `u2` = 1 |
| --- | --- | --- | --- |
| `u2 >= threshold` | `u3` | `u1` | `u1` |
| `u2 > threshold` | `u3` | `u3` | `u1` |
| `u2 != 0` | `u3` | `u1` | `u1` |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u1` | signal | The signal while `u2` meets the criterion. |
| `u2` | signal | The signal that decides. |
| `u3` | signal | The signal while it doesn't. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | `u1` or `u3`. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `threshold` | number | `0` | The number `u2` is compared with. |
| `criterion` | `u2 >= threshold`, `u2 > threshold`, `u2 != 0` | `u2 >= threshold` | The test. `u2 != 0` doesn't use `threshold`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## Tips

- When `u2` is a noisy signal, the output jumps back and forth. Put a [[reference/blocks/discrete/relay|Relay]] before `u2`: it switches on and off at two different values.

## See also

- **Blocks:** [[reference/blocks/math/threshold|Threshold]], [[reference/blocks/discrete/relay|Relay]], [[reference/blocks/base/compare|Compare]], [[reference/blocks/base/if|If]]
