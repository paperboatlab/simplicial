# Discrete integrator

Sums its input times the step (or sample\_time): forward, backward or trapezoid. lower \< upper limits it (equal: none); reset \> 0.5 returns it to initial.

![The Discrete integrator block](discrete_integrator-light.svg)

**Toolkit:** [[reference/blocks/discrete/index|discrete]] · **Type:** `discrete_integrator`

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

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `method` | `forward`, `backward`, `trapezoid` | `forward` |  |  |
| `sample_time` | number | `0` | s |  |
| `lower` | number | `0` |  |  |
| `upper` | number | `0` |  |  |
| `initial` | number | `0` |  |  |
| `sample_offset` | number | `0` | s |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
