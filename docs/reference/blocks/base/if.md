# If

Picks a or b by a condition; on a Step flow, branches the path.

![The If block](if-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `if`

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `cond` | `signal`, `step` | signal |  |
| `a` | `signal` | any |  |
| `b` | `signal` | any |  |
| `in` | `step` | step |  |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | any |  |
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
