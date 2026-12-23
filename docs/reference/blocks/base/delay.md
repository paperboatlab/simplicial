# Delay

Hold any value back for a fixed time.

![The Delay block](delay-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `delay`

## Description

> [!warning] Known fault
> The block gives 0 all the time, whatever goes in. Use [[reference/blocks/continuous/transport_delay|Transport delay]] to hold a number back.

The Delay block is meant to give its input as it was `delay` milliseconds ago. Where [[reference/blocks/continuous/transport_delay|Transport delay]] takes numbers in signal flows, Delay takes a value of any kind, such as a text or an image, in every flow.

## Examples

The page of [[reference/blocks/continuous/transport_delay|Transport delay]] shows [[reference/blocks/continuous/transport_delay|a controller that sees its measurement late]].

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

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `delay` | number, `0` or more | `1000` | How long the value is held back, in milliseconds. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | No: a feedback loop may pass through the block |

## See also

- **Blocks:** [[reference/blocks/continuous/transport_delay|Transport delay]], [[reference/blocks/discrete/unit_delay|Unit delay]], [[reference/blocks/base/timeout|Timeout]]
