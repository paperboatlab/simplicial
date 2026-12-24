Switch on at one level and off at another.

## Description

The Relay block switches on when its input reaches `on_at`, and off when it falls to `off_at`. Between the two it stays as it is. This gap is called hysteresis. It keeps a noisy or slow signal from switching the output back and forth.

On, the output is `on_value`, off, it is `off_value`. The block starts off. The solver ends a step at both levels, so the output switches at the right moment.

## Examples

### Keep a box warm

A heater of 40 W keeps a box 20 °C warmer than the room. It switches on when the box is 2 °C too cold, and off when it is 2 °C too warm: `on_at` is 2, `off_at` −2 and `on_value` 40.

![[relay-heater.psf]]

The box is 22 °C warmer than the room after 48 s, and the heater switches off. From then on the box swings between 18 °C and 22 °C above the room:

![[relay-heater.csv]]

## Inputs

- `u`: The signal that switches.

## Outputs

- `y`: `on_value` or `off_value`.

## Parameters

- `on_at`: The block switches on when `u` reaches this level.
- `off_at`: The block switches off when `u` falls to this level. At most `on_at`.
- `on_value`: Output while the block is on.
- `off_value`: Output while the block is off.

## Tips

- A smaller gap keeps the signal closer to its target, and switches more often.

## See also

- **Blocks:** [[threshold]], [[compare]], [[deadband]], [[signal_switch]]
