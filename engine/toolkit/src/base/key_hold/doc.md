Tell for how long a key has been held down.

## Description

> [!warning] Known fault
> The block stays at 0 in Simplicial: the window doesn't pass the keys on to the run. Use a [[switch]] with `mode` at `momentary` instead, and an [[integrator]] to measure how long it is held.

The Key Hold block is meant to give two things while its key is down: 1 at `held`, and the seconds since it was pressed at `duration`. Both are 0 while the key is up. A flow with this block runs in real time.

## Examples

The page of the [[switch]] shows a flow that you work by hand while it runs.

## Outputs

- `held`: 1 while the key is down, else 0.
- `duration`: The seconds since it was pressed, 0 while it is up.

## Parameters

- `key`: The name of the key, for example `Space`.

## See also

- **Topics:** [[guides/see-results/use-the-board|Arrange the Board]], [[guides/run/run-and-replay|Run and replay a flow]]
- **Blocks:** [[switch]], [[key]], [[integrator]]
