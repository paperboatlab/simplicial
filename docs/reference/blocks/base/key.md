---
help: ["simplicial.block.key"]
---

# Key

Give 1 while a key is held down.

![The Key block](key-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `key`

## Description

The Key block lets you work a flow from the keyboard. `pressed` is 1 while its key is down, and 0 while it is up. A flow with this block runs in real time.

Set `key` to the name of the key. Capitals, spaces, `-` and `_` make no difference.

| Key | Name |
| --- | --- |
| Letter, digit | `a`, `1` |
| Space, Enter, Backspace | `space`, `enter`, `backspace` |
| Arrows | `up`, `down`, `left`, `right` |
| Page Up, Page Down, Home, End | `page up`, `page down`, `home`, `end` |
| Shift, Alt | `shift`, `alt`, and `right shift`, `right alt` for the ones at the right |
| Function key | `f2` |
| Number pad | `num 1`, `numpad enter` |
| Sign | the sign, for example `,` or `-` |

A letter stands for the key at its place on a US keyboard. On a French keyboard `a` is the key marked Q.

The key works for a run that you started, in every window where you have the flow open. It counts as let go when you change to another window, and it doesn't reach the run while you type in a field or have a dialog or the search open. {kbd}`Esc`, {kbd}`/`, {kbd}`F1`, {kbd}`Ctrl` and {kbd}`Cmd` belong to the window itself. In a run from the command line the output stays at 0.

## Examples

### Turn a motor while you hold a key

The motor gets 12 V while {kbd}`Space` is down. It turns at 2 rad/s for each volt, with a time constant of 0.5 s. The run lasts 6 s. Hold the key from about 1 s to 3 s.

![[reference/blocks/base/key-motor.psf]]

The motor speeds up to nearly 24 rad/s, and slows down when you let go:

![[reference/blocks/base/key-motor.csv]]

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `pressed` | signal | 1 while the key is down, else 0. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `key` | a key | `Space` | The name of the key. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## Tips

- {kbd}`Space` and {kbd}`Enter` press a button that you have moved to with {kbd}`Tab`. Click an empty place in the window, and they work the flow again.

## See also

- **Topics:** [[guides/run/run-and-replay|Run and replay a flow]], [[guides/see-results/use-the-board|Arrange the Board]]
- **Blocks:** [[reference/blocks/base/key_hold|Key Hold]], [[reference/blocks/board/switch|Switch]], [[reference/blocks/step/when|When]]
