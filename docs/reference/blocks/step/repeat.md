---
help: ["simplicial.block.repeat"]
---

# Repeat

Send a path round a loop a number of times.

![The Repeat block](repeat-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `repeat`

## Description

The Repeat block sends the path out by `loop` as many times as `times` says, then by `done`. Wire the last block of the loop back to `in`: the block counts how often the path arrives.

`count` is the lap the path is on. It can go into the blocks of the loop, for example into a [[reference/blocks/step/say|Say]] or an [[reference/blocks/list/item|Item]] that takes one value of a list in each lap.

After `done` the count begins afresh, so a Repeat inside the loop of another one starts again in each lap.

## Examples

### Blink three times

The lamp blinks every 0.5 s. The Say writes the lap beside its text.

![[reference/blocks/step/repeat-blink.psf]]

| Time | Console |
|---|---|
| 0 s | *blink 1* |
| 0.5 s | *blink 2* |
| 1 s | *blink 3* |
| 1.5 s | *done* |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | step | The path comes in here, at first and at the end of each lap. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `loop` | step | The path leaves here for another lap. |
| `done` | step | The path leaves here after the last lap. |
| `count` | signal | The lap, from 1. After `done` it stays at the last one. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `times` | number | `3` | How many laps. A fraction is rounded down; at 0 or below the path leaves by `done` at once. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |

## Tips

- A path passes at most 100 blocks in one clock step. A longer loop needs a [[reference/blocks/step/wait|Wait]] in it, or the run stops with *a path went round a loop at repeat without a block that takes time*.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[tutorials/filling-sequence|Run a filling sequence]]
- **Blocks:** [[reference/blocks/step/while|While]], [[reference/blocks/step/wait|Wait]], [[reference/blocks/step/say|Say]]
