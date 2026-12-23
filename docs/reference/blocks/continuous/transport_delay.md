# Transport delay

Its input delay seconds ago (y = u(t − delay)), its initial value until then.

![The Transport delay block](transport_delay-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `transport_delay`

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
| `delay` | number | `1` | s |  |
| `initial` | number | `0` |  |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
