# Saturation

Keeps its input between a minimum and a maximum.

![The Saturation block](saturation-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `saturation`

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

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `min` | number | `-1` |  |
| `max` | number | `1` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
