# Clamp

Restricts u between min and max.

![The Clamp block](clamp-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `clamp`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal |  |
| `min` | signal |  |
| `max` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `min` | number | `0` |  |
| `max` | number | `1` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
