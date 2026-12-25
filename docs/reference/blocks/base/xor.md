---
help: ["simplicial.block.xor"]
---

# Xor

Test whether exactly one of two conditions holds.

![The Xor block](xor-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `xor`

## Description

The Xor block holds when one of its two inputs holds and the other doesn't. An input holds while it is above 0.

With `form` at `signal` the block gives 1 while it holds and 0 while it doesn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` or by `no`.

| `a` | `b` | `y` |
| --- | --- | --- |
| 0 | 0 | 0 |
| 1 | 0 | 1 |
| 0 | 1 | 1 |
| 1 | 1 | 0 |

## Examples

### Work one light from two switches

A light has a switch at the door and one at the bed. Flipping either of them changes the light.

![[reference/blocks/base/xor-light.psf]]

The switch at the door turns the light on at 1 s, and the one at the bed turns it off at 2.5 s.

![[reference/blocks/base/xor-light.csv]]

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `a` | `signal`, `step` | signal | The first condition. |
| `b` | `signal`, `step` | signal | The second condition. |
| `in` | `step` | step | The path comes in here. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | signal | 1 while exactly one of them holds, else 0. |
| `yes` | `step` | step | The path leaves here when exactly one of them holds. |
| `no` | `step` | step | The path leaves here when both do, or none. |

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

- **Blocks:** [[reference/blocks/base/or|Or]], [[reference/blocks/base/and|And]], [[reference/blocks/base/not|Not]], [[reference/blocks/board/switch|Switch]]
