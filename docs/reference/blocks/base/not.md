# Not

Holds when its input doesn't.

![The Not block](not-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `not`

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `u` | `signal`, `step` | signal |  |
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

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
