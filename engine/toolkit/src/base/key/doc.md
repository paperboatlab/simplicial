Give 1 while a key is held down.

## Description

> [!warning] Known fault
> The block stays at 0 in Simplicial: the window doesn't pass the keys on to the run. Use a [[switch]] with `mode` at `momentary` instead, a button on the Board that you press and hold.

The Key block is meant to let you work a flow from the keyboard. It gives 1 while its key is down and 0 while it is up. A flow with this block runs in real time.

## Examples

The page of the [[switch]] shows a flow that you work by hand while it runs.

## Outputs

- `pressed`: 1 while the key is down, else 0.

## Parameters

- `key`: The name of the key, for example `Space`.

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[switch]], [[key_hold]], [[when]]
