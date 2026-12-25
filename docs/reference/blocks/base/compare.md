---
help: ["simplicial.block.compare"]
---

# Compare

Test how two numbers compare.

![The Compare block](compare-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `compare`

## Description

The Compare block tests `a` against `b` with the comparison in `op`: greater, less, equal, and so on.

With `form` at `signal` it gives 1 while the test holds and 0 while it doesn't. With `form` at `step` it stands in the path of a step flow, which leaves by `yes` or by `no`.

`==` and `!=` compare every digit. Two computed signals are rarely equal to the last one, so test them with [[reference/blocks/base/in_range|In Range]].

## Examples

### See when a tank is full

The level rises by 0.5 m each second, and the tank is full at 1.5 m.

![[reference/blocks/base/compare-full.psf]]

The output is 0 for the first 3 s and 1 from then on.

This is what each comparison gives for `b` at 2:

| `op` | `a` = 1 | `a` = 2 | `a` = 3 |
| :---: | --- | --- | --- |
| `>` | 0 | 0 | 1 |
| `>=` | 0 | 1 | 1 |
| `<` | 1 | 0 | 0 |
| `<=` | 1 | 1 | 0 |
| `==` | 0 | 1 | 0 |
| `!=` | 1 | 0 | 1 |

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `a` | `signal`, `step` | signal | The first number. |
| `b` | `signal`, `step` | signal | The number it is compared with. |
| `in` | `step` | step | The path comes in here. |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | signal | 1 while the test holds, else 0. |
| `yes` | `step` | step | The path leaves here when the test holds. |
| `no` | `step` | step | The path leaves here when it doesn't. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `signal`, `step` | `signal` | `signal` gives 1 or 0, `step` branches the path of a step flow. |
| `op` | `>`, `>=`, `<`, `<=`, `==`, `!=` | `>` | The comparison, read as `a` `op` `b`. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/base/in_range|In Range]], [[reference/blocks/math/threshold|Threshold]], [[reference/blocks/base/if|If]], [[reference/blocks/discrete/relay|Relay]]
