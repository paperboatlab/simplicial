---
help: ["simplicial.block.if"]
---

# If

Choose between two values, or between two ways in a step flow.

![The If block](if-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `if`

## Description

The If block looks at `cond`, which holds while it is above 0.

With `form` at `signal` the block passes on `a` while `cond` holds, and `b` while it doesn't. Both can be any value: a number, a vector, a text, an image.

With `form` at `step` the block stands in the path of a step flow. The path arrives at `in` and leaves at once, by `yes` when `cond` holds and by `no` when it doesn't.

## Examples

### Heat a room by day

The room gets 21 °C while `day` is 1, and 16 °C otherwise.

![[reference/blocks/base/if-setpoint.psf]]

`day` is 1 from 2 s to 5 s, and the setpoint follows:

![[reference/blocks/base/if-setpoint.csv]]

### Branch a step flow

A tank is full when its level is over 1.5 m. The level is 1.8 m here.

![[reference/blocks/base/if-level.psf]]

The path leaves by `yes`, and the Console shows *The tank is full*.

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `cond` | `signal`, `step` | signal | The condition. It holds while it is above 0. |
| `a` | `signal` | any | What `y` gives while the condition holds. |
| `b` | `signal` | any | What `y` gives while it doesn't. |
| `in` | `step` | step | The path comes in here. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | any | `a` or `b`, as it is. An input that isn't connected gives 0. |
| `yes` | `step` | step | The path leaves here when the condition holds. |
| `no` | `step` | step | The path leaves here when it doesn't. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `signal`, `step` | `signal` | `signal` chooses a value, `step` a way for the path. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/base/compare|Compare]], [[reference/blocks/math/signal_switch|Signal switch]], [[reference/blocks/base/and|And]], [[reference/blocks/step/while|While]]
