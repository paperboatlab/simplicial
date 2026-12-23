# Ramp

Rises steadily from a start.

![The Ramp block](ramp-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `ramp`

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
| `start` | number | `0` |  |
| `slope` | number | `1` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
