---
help: ["simplicial.block.stop"]
---

# Stop

End the whole run when a path arrives.

![The Stop block](stop-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `stop`

## Description

The Stop block ends the run in the clock step in which a path reaches it. All other paths end with it, wherever they are. What the run has recorded stays.

The run counts as done, and the Console says where and when it was stopped.

## Examples

### Stop when a tank is full

The level rises by 0.25 m each second. The flow could run for 60 s, but it stops when the level is over 2 m.

![[reference/blocks/step/stop-limit.psf]]

The run ends in the first clock step with the level above 2 m, and the Console shows *stopped by stop at t = 8.01 s*.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | step | The path comes in here and ends the run. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |

## Tips

- A flow whose paths all end stops by itself. Use a Stop when a [[reference/blocks/step/when|When]] could go on listening, or when another path is still on its way.

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[guides/run/change-run-settings|Change the run settings]]
- **Blocks:** [[reference/blocks/step/when|When]], [[reference/blocks/math/threshold|Threshold]], [[reference/blocks/step/start|Start]]
