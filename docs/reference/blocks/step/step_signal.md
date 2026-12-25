---
help: ["simplicial.block.step-signal"]
---

# Step → Signal

Set a signal to a value when a path passes.

![The Step → Signal block](step_signal-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `step_signal`

## Description

The Step → Signal block leads from a path to the ordinary blocks. When a path passes, `y` goes to `value` and stays there, also after the path has gone on. Before the first path `y` is 0.

The path goes on at once. The other blocks see the new value one clock step later.

Each block has its own `y`. To switch something on and off again, add the outputs of two blocks with opposite values, for example 12 and −12.

## Examples

### Run a motor for two seconds

The path passes `on`, waits 2 s and passes `off`. The [[reference/blocks/math/sum|Sum]] of the two is the motor's voltage: 12 V, then 12 − 12 = 0 V.

![[reference/blocks/step/step_signal-motor.psf]]

![[reference/blocks/step/step_signal-motor.csv]]

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | step | The path comes in here. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `next` | step | The path leaves here. |
| `y` | signal | 0 before the first path, then `value`. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `value` | number | `1` | What `y` gives from the first path on. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]], [[tutorials/filling-sequence|Run a filling sequence]]
- **Blocks:** [[reference/blocks/step/signal_step|Signal → Step]], [[reference/blocks/step/wait|Wait]], [[reference/blocks/math/sum|Sum]]
