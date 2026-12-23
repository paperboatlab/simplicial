# Compare

Compares a with b: greater, less, equal…

![The Compare block](compare-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `compare`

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
| `op` | `>`, `>=`, `<`, `<=`, `==`, `!=` | `>` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
