# Sine

A smooth wave: amplitude, frequency, phase.

![The Sine block](sine-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `sine`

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
| `amplitude` | number | `1` |  |
| `frequency` | number | `1` |  |
| `phase` | number | `0` |  |
| `offset` | number | `0` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
