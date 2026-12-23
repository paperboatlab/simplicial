# Rate transition

Between rates: takes its input at its own hits and holds it, or (delay) gives the one from its previous hit.

![The Rate transition block](rate_transition-light.svg)

**Toolkit:** [[reference/blocks/discrete/index|discrete]] · **Type:** `rate_transition`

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
| `mode` | `hold`, `delay` | `hold` |  |  |
| `initial` | number | `0` |  |  |
| `sample_time` | number | `0.1` | s |  |
| `sample_offset` | number | `0` | s |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
