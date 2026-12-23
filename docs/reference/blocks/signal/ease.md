# Ease

Make a movement start and end gently.

![The Ease block](ease-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `ease`

## Description

The Ease block takes a progress from 0 to 1 and gives another one, also from 0 to 1, that starts or ends more slowly. Below 0 the progress counts as 0, above 1 as 1.

| `shape` | Start and end | Output |
| --- | --- | --- |
| `in-out` | Gentle start, gentle end | $3t^2 - 2t^3$ |
| `in` | Gentle start | $t^2$ |
| `out` | Gentle end | $1 - (1 - t)^2$ |
| `linear` | Steady | $t$ |

A station's own steps, such as the movement of a robot, can have an output `progress` and an input `curve`. Wire one through this block into the other, and the movement starts and ends gently.

## Examples

### Open a gripper smoothly

A gripper opens by 80 mm in 2 s. A [[reference/blocks/signal/ramp|Ramp]] gives the progress, and a [[reference/blocks/math/gain|Gain]] turns it into millimetres.

![[reference/blocks/signal/ease-gripper.psf]]

The gripper starts and stops gently, and is halfway after 1 s:

![[reference/blocks/signal/ease-gripper.csv]]

### Compare the shapes

| Progress | 0 | 0.25 | 0.5 | 0.75 | 1 |
| --- | --- | --- | --- | --- | --- |
| `in-out` | 0 | 0.156 | 0.5 | 0.844 | 1 |
| `in` | 0 | 0.063 | 0.25 | 0.563 | 1 |
| `out` | 0 | 0.438 | 0.75 | 0.938 | 1 |
| `linear` | 0 | 0.25 | 0.5 | 0.75 | 1 |

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal | The progress, from 0 to 1. Not connected, it is the run's time. |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal | The progress with the new shape. |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `shape` | `in-out`, `in`, `out`, `linear` | `in-out` | Where the movement is gentle. |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |

## See also

- **Topics:** [[guides/write/write-a-step-flow|Write a step flow]]
- **Blocks:** [[reference/blocks/signal/ramp|Ramp]], [[reference/blocks/math/lerp|Lerp]], [[reference/blocks/math/map_range|Map Range]]
