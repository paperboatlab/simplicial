# Integrator

Accumulates its input over time: y' = u from its initial value. Limit holds it between lower and upper; a rising reset puts it back to its initial value. A feedback loop may pass through it.

![The Integrator block](integrator-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `integrator`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal |  |
| `reset` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `initial` | number | `0` |  |
| `solver` | `auto`, `rk4`, `rk45`, `rk2`, `euler`, `discrete`, `cvode`, `ida` | `auto` |  |
| `limit` | on, off | off |  |
| `lower` | number | `-1` |  |
| `upper` | number | `1` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | No: a feedback loop may pass through the block |
