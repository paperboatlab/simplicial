# Zero-order hold

Samples its input every sample\_time and holds it: what a digital controller sees.

![The Zero-order hold block](zoh-light.svg)

**Toolkit:** [[reference/blocks/discrete/index|discrete]] · **Type:** `zoh`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `sample_time` | number | `0.1` | s |  |
| `sample_offset` | number | `0` | s |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
