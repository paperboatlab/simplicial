---
help: ["simplicial.block.signal-step"]
---

# Signal → Step

Start a path when a signal goes to 1, or back to 0.

![The Signal → Step block](signal_step-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `signal_step`

## Description

The Signal → Step block leads from the ordinary blocks to a path. Each time `signal` goes above 0 a path starts and leaves by `next`. With `on` at `fall` it starts when the signal goes back to 0 or below.

A signal that is above 0 at the beginning of the run starts a path at once.

While the block's path is still on its way, another rise starts no second one. A [[reference/blocks/step/when|When]] can start afresh instead.

## Examples

### Follow a door

`door` is 1 while the door is open: from 1 s to 2 s, then every 4 s. One block starts a path when it opens, one when it closes.

![[reference/blocks/step/signal_step-door.psf]]

| Time | Console |
|---|---|
| 1 s | *door open* |
| 2 s | *door closed* |
| 5 s | *door open* |
| 6 s | *door closed* |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `signal` | signal | The signal. Above 0 it counts as 1. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `next` | step | The path leaves here. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `on` | `rise`, `fall` | `rise` | `rise` starts a path when the signal goes above 0, `fall` when it goes back. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/step/step_signal|Step → Signal]], [[reference/blocks/step/when|When]], [[reference/blocks/math/threshold|Threshold]]
