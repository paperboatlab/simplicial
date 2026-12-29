---
help: ["simplicial.block.switch"]
---

# Switch

Switch something on and off by hand during a run.

![The Switch block](switch-light.svg)

**Toolkit:** [[reference/blocks/board/index|board]] · **Type:** `switch`

## Description

The Switch block puts a switch on the Board. `y` is 1 while it is on, and 0 while it is off.

With `mode` at `toggle` a click flips it. With `momentary` the instrument has a button **hold** instead, and the switch is on while you hold it down.

A key of the keyboard does the same as the mouse when you write its name in `key`. The page of the [[reference/blocks/base/key|Key]] block lists the names.

You can work it during a run only. The run goes in real time. Before a run a `toggle` shows `initial`, and a `momentary` switch is off. After the run it keeps the last state, until you change `initial` or `mode`: then it shows its start again. In a replay it shows the state at the time you are looking at.

While the flow runs on a board it works the same. Before an Upload you confirm where a `toggle` stays there, filled in as the last run left it, or with `initial` before any run; a `momentary` switch is off.

An `initial` written as a formula shows once a run has worked it out.

## Examples

### Fill a tank by hand

Water comes in with 0.5 l/s while the valve is open. The run lasts 5 s. Switch `valve` on after about 1 s, and off after about 3 s.

![[reference/blocks/board/switch-valve.psf]]

The level rises from 0 to 1 l while the valve is open:

![[reference/blocks/board/switch-valve.csv]]

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | 1 while the switch is on, else 0. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `mode` | `toggle`, `momentary` | `toggle` | `toggle` flips with a click, `momentary` is on while you hold it. |
| `initial` | on, off | on | The state at the beginning of a run. A `momentary` switch always begins off. |
| `key` | text | empty | The name of a key that works the switch, empty for none. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[reference/blocks/board/choice|Choice]], [[reference/blocks/base/key|Key]], [[reference/blocks/base/constant|Constant]], [[reference/blocks/math/signal_switch|Signal switch]], [[reference/blocks/board/lamp|Lamp]]
