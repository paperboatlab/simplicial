---
help: ["simplicial.block.delay"]
---

# Delay

Hold any value back for a fixed time.

![The Delay block](delay-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `delay`

## Description

The Delay block gives its input as it was `delay` milliseconds ago. Where [[reference/blocks/continuous/transport_delay|Transport delay]] takes numbers in signal flows, Delay takes a value of any kind, such as a text or an image, in every flow.

A delay shorter than the clock step, other than `0`, acts as one clock step.

## Examples

### Get a message over a slow network

A door says `open` from 1 s to 3 s, and `closed` before and after. The message takes half a second to arrive, so `delay` is 500.

![[reference/blocks/base/delay-door.psf]]

| Time | The door says | The Display shows |
| --- | --- | --- |
| 0.2 s | closed | *0* |
| 0.8 s | closed | *closed* |
| 1.2 s | open | *closed* |
| 2 s | open | *open* |
| 3.2 s | closed | *open* |
| 4 s | closed | *closed* |

In the first half second nothing has arrived yet, so the block gives 0.

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | any | The value, of any kind. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | any | The value, `delay` milliseconds later. Until then 0. |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `delay` | number, `0` or more | `1000` | ms | How long the value is held back. `0` passes it on at once. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes, but only with a `delay` of `0` |
| States | The values of the last `delay` milliseconds |

## See also

- **Blocks:** [[reference/blocks/continuous/transport_delay|Transport delay]], [[reference/blocks/discrete/unit_delay|Unit delay]], [[reference/blocks/base/timeout|Timeout]]
