---
help: ["simplicial.block.not"]
---

# Not

Turn a condition round.

![The Not block](not-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `not`

## Description

The Not block holds when its input doesn't. The input holds while it is above 0, so the block turns 1 into 0, and 0 or a negative number into 1.

With `form` at `signal` it gives 1 or 0. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` when the input doesn't hold, and by `no` when it does.

## Examples

### Heat only while the door is closed

The door is open from 1 s to 2.5 s.

![[reference/blocks/base/not-heater.psf]]

The heater is off for as long as the door is open:

![[reference/blocks/base/not-heater.csv]]

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `u` | `signal`, `step` | signal | The condition. Not connected, it doesn't hold, and the block gives 1. |
| `in` | `step` | step | The path comes in here. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | signal | 1 while the input doesn't hold, else 0. |
| `yes` | `step` | step | The path leaves here when the input doesn't hold. |
| `no` | `step` | step | The path leaves here when it does. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `signal`, `step` | `signal` | `signal` gives 1 or 0, `step` branches the path of a step flow. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Blocks:** [[reference/blocks/base/and|And]], [[reference/blocks/base/or|Or]], [[reference/blocks/base/xor|Xor]], [[reference/blocks/base/compare|Compare]]
