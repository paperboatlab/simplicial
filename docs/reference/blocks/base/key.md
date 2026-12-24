# Key

Give 1 while a key is held down.

![The Key block](key-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `key`

## Description

> [!warning] Known fault
> The block stays at 0 in Simplicial: the window doesn't pass the keys on to the run. Use a [[reference/blocks/board/switch|Switch]] with `mode` at `momentary` instead, a button on the Board that you press and hold.

The Key block is meant to let you work a flow from the keyboard. It gives 1 while its key is down and 0 while it is up. A flow with this block runs in real time.

## Examples

The page of the [[reference/blocks/board/switch|Switch]] shows a flow that you work by hand while it runs.

## Ports

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `pressed` | signal | 1 while the key is down, else 0. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `key` | a key | `Space` | The name of the key, for example `Space`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[reference/blocks/board/switch|Switch]], [[reference/blocks/base/key_hold|Key Hold]], [[reference/blocks/step/when|When]]
