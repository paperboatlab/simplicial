# In Range

Holds when u is between min and max.

![The In Range block](in_range-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `in_range`

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `u` | `signal`, `step` | signal |  |
| `min` | `signal`, `step` | signal |  |
| `max` | `signal`, `step` | signal |  |
| `in` | `step` | step |  |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | signal |  |
| `yes` | `step` | step |  |
| `no` | `step` | step |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `signal`, `step` | `signal` |  |
| `min` | number | `0` |  |
| `max` | number | `1` |  |
| `inclusive_min` | on, off | on |  |
| `inclusive_max` | on, off | on |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
