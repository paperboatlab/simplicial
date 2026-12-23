# Xor

Holds when exactly one of a or b holds.

![The Xor block](xor-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `xor`

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `a` | `signal`, `step` | signal |  |
| `b` | `signal`, `step` | signal |  |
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
