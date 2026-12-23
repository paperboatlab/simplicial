Send a path round a loop a number of times.

## Description

The Repeat block sends the path out by `loop` as many times as `times` says, then by `done`. Wire the last block of the loop back to `in`: the block counts how often the path arrives.

`count` is the lap the path is on. It can go into the blocks of the loop, for example into a [[say]] or an [[item]] that takes one value of a list in each lap.

After `done` the count begins afresh, so a Repeat inside the loop of another one starts again in each lap.

## Examples

### Blink three times

The lamp blinks every 0.5 s. The Say writes the lap beside its text.

![[repeat-blink.psf]]

| Time | Console |
|---|---|
| 0 s | *blink 1* |
| 0.5 s | *blink 2* |
| 1 s | *blink 3* |
| 1.5 s | *done* |

## Inputs

- `in`: The path comes in here, at first and at the end of each lap.

## Outputs

- `loop`: The path leaves here for another lap.
- `done`: The path leaves here after the last lap.
- `count`: The lap, from 1. After `done` it stays at the last one.

## Parameters

- `times`: How many laps. A fraction is rounded down; at 0 or below the path leaves by `done` at once.

## Tips

- A path passes at most 100 blocks in one clock step. A longer loop needs a [[wait]] in it, or the run stops with *a path went round a loop at repeat without a block that takes time*.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[tutorials/filling-sequence|Run a filling sequence]]
- **Blocks:** [[while]], [[wait]], [[say]]
