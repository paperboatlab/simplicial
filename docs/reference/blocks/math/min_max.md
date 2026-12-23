# Min / Max

Selects the minimum or maximum among inputs.

![The Min / Max block](min_max-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `min_max`

## Ports

### Inputs

The parameter `inputs` sets how many there are. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal |  |
| `b` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `mode` | `min`, `max` | `min` |  |
| `inputs` | number | `2` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
