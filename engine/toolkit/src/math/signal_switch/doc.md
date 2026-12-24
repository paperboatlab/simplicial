Pass one of two signals on, chosen by a third.

## Description

The Signal switch block has a signal in the middle, `u2`, that decides. While it meets the `criterion`, the block passes `u1` on, else `u3`.

The solver ends a step where the block switches, so the change comes at the right moment. Both signals are computed all the time, the unused one too.

## Examples

### Go on without a broken sensor

A temperature sensor breaks after 2 s and gives 25 °C from then on. A flow that controls a heater takes an estimate of 19 °C instead.

![[signal_switch-sensor.psf]]

`working` is 1 until 2 s and 0 from then on. The temperature used is the sensor's, then the estimate:

![[signal_switch-sensor.csv]]

### Compare the criteria

With a `threshold` of 0.5, the block passes on:

| `criterion` | `u2` = 0 | `u2` = 0.5 | `u2` = 1 |
| --- | --- | --- | --- |
| `u2 >= threshold` | `u3` | `u1` | `u1` |
| `u2 > threshold` | `u3` | `u3` | `u1` |
| `u2 != 0` | `u3` | `u1` | `u1` |

## Inputs

- `u1`: The signal while `u2` meets the criterion.
- `u2`: The signal that decides.
- `u3`: The signal while it doesn't.

## Outputs

- `y`: `u1` or `u3`.

## Parameters

- `threshold`: The number `u2` is compared with.
- `criterion`: The test. `u2 != 0` doesn't use `threshold`.

## Tips

- When `u2` is a noisy signal, the output jumps back and forth. Put a [[relay]] before `u2`: it switches on and off at two different values.

## See also

- **Blocks:** [[threshold]], [[relay]], [[compare]], [[if]]
