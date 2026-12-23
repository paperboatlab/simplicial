# Step → Signal

Sets its signal y to value when a path passes, and holds it until one passes again.

![The Step → Signal block](step_signal-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `step_signal`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | step |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `next` | step |  |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `value` | number | `1` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |
