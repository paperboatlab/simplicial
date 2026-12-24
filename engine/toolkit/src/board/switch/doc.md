Switch something on and off by hand during a run.

## Description

> [!warning] Known fault
> The setting `key` has no effect, because the app sends no key to the flow. Work the switch with the mouse on the Board.

The Switch block puts a switch on the Board. `y` is 1 while it is on, and 0 while it is off.

With `mode` at `toggle` a click flips it. With `momentary` the instrument has a key **hold** instead, and the switch is on while you hold it down.

You can work it during a run only. The run goes in real time. Before and after a run the switch shows `initial`.

## Examples

### Fill a tank by hand

Water comes in with 0.5 l/s while the valve is open. The run lasts 5 s. Switch `valve` on after about 1 s, and off after about 3 s.

![[switch-valve.psf]]

The level rises from 0 to 1 l while the valve is open:

![[switch-valve.csv]]

## Outputs

- `y`: 1 while the switch is on, else 0.

## Parameters

- `mode`: `toggle` flips with a click, `momentary` is on while you hold it.
- `initial`: The state at the beginning of a run.
- `key`: A key of the keyboard that works the switch. It has no effect in the app.

## Tips

- Set `initial` to off for a `momentary` switch. With the default, `y` is 1 in the first clock step.

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[choice]], [[boolean]], [[signal_switch]], [[lamp]]
