# Ease

Shapes a 0–1 progress into a smooth curve.

![The Ease block](ease-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `ease`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `shape` | `in-out`, `in`, `out`, `linear` | `in-out` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
