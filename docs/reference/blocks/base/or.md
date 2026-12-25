---
help: ["simplicial.block.or"]
---

# Or

Test whether at least one of several conditions holds.

![The Or block](or-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `or`

## Description

The Or block holds when one of its inputs holds, or more than one. An input holds while it is above 0, so 1 and 0.2 hold, and 0 and −1 don't.

With `form` at `signal` the block gives 1 while it holds and 0 while it doesn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` when one of them holds, and by `no` when none does.

| `a` | `b` | `y` |
| --- | --- | --- |
| 0 | 0 | 0 |
| 1 | 0 | 1 |
| 0 | 1 | 1 |
| 1 | 1 | 1 |

## Examples

### Stop a machine with either of two buttons

One button is pressed at 1 s and the other at 3 s, each for half a second.

![[reference/blocks/base/or-stop.psf]]

The machine gets the signal to stop both times:

![[reference/blocks/base/or-stop.csv]]

## Ports

### Inputs

The parameter `inputs` sets how many there are. With its default:

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `a`, `b` | `signal`, `step` | signal | The conditions. One that isn't connected doesn't hold. |
| `in` | `step` | step | The path comes in here. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | signal | 1 while one of them holds, else 0. |
| `yes` | `step` | step | The path leaves here when one of them holds. |
| `no` | `step` | step | The path leaves here when none does. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `signal`, `step` | `signal` | `signal` gives 1 or 0, `step` branches the path of a step flow. |
| `inputs` | whole number, `1` to `26` | `2` | How many conditions there are. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/base/and|And]], [[reference/blocks/base/xor|Xor]], [[reference/blocks/base/not|Not]], [[reference/blocks/base/compare|Compare]]
