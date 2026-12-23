# And

Test whether all of several conditions hold.

![The And block](and-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `and`

## Description

The And block holds when every one of its inputs holds. An input holds while it is above 0, so 1 and 0.2 hold, and 0 and -1 don't.

The block gives 1 while it holds and 0 while it doesn't.

| `a` | `b` | `y` |
| --- | --- | --- |
| 0 | 0 | 0 |
| 1 | 0 | 0 |
| 0 | 1 | 0 |
| 1 | 1 | 1 |

> [!warning] Known fault
> With `form` at `step` the block has no port where the path comes in, so it can't stand in the path of a step flow. Leave `form` at `signal` and wire the block to the `cond` of an [[reference/blocks/base/if|If]] in its step form instead.

## Examples

### Fill a tank while there is room

A pump runs when it is switched on and the tank has room. The level rises by 0.5 m each second, and the tank is full at 2 m.

![[reference/blocks/base/and-pump.psf]]

The pump is switched on at 1 s, and stops at 4 s because the tank is full.

![[reference/blocks/base/and-pump.csv]]

## Ports

### Inputs

The parameter `inputs` sets how many there are. With its default:

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `a`, `b` | `signal`, `step` | signal | The conditions. One that isn't connected doesn't hold. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | signal | 1 while all of them hold, else 0. |
| `yes` | `step` | step | The path leaves here when all of them hold. |
| `no` | `step` | step | The path leaves here when one of them doesn't. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `signal`, `step` | `signal` | `signal` gives 1 or 0. `step` doesn't work: see the known fault above. |
| `inputs` | whole number, `1` to `26` | `2` | How many conditions there are. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/base/or|Or]], [[reference/blocks/base/not|Not]], [[reference/blocks/base/xor|Xor]], [[reference/blocks/base/compare|Compare]]
