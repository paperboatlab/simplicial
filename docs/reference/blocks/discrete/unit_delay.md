# Unit delay

Its input at its last hit (z⁻¹), its initial value before: every sample\_time s, or the clock step (0).

![The Unit delay block](unit_delay-light.svg)

**Toolkit:** [[reference/blocks/discrete/index|discrete]] · **Type:** `unit_delay`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | any |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | any |  |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `initial` | number | `0` |  |  |
| `sample_time` | number | `0` | s |  |
| `sample_offset` | number | `0` | s |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | No: a feedback loop may pass through the block |
