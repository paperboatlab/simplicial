Start a path when a signal goes to 1, or back to 0.

## Description

The Signal → Step block leads from the ordinary blocks to a path. Each time `signal` goes above 0 a path starts and leaves by `next`. With `on` at `fall` it starts when the signal goes back to 0 or below.

A signal that is above 0 at the beginning of the run starts a path at once.

While the block's path is still on its way, another rise starts no second one. A [[when]] can start afresh instead.

## Examples

### Follow a door

`door` is 1 while the door is open: from 1 s to 2 s, then every 4 s. One block starts a path when it opens, one when it closes.

![[signal_step-door.psf]]

| Time | Console |
|---|---|
| 1 s | *door open* |
| 2 s | *door closed* |
| 5 s | *door open* |
| 6 s | *door closed* |

## Inputs

- `signal`: The signal. Above 0 it counts as 1.

## Outputs

- `next`: The path leaves here.

## Parameters

- `on`: `rise` starts a path when the signal goes above 0, `fall` when it goes back.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[step_signal]], [[when]], [[threshold]]
