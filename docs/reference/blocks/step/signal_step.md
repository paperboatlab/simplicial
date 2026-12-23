# Signal → Step

Turns a 0/1 (boolean) signal into a step: starts a path when it rises (or falls).

![The Signal → Step block](signal_step-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `signal_step`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `signal` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `next` | step |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `on` | `rise`, `fall` | `rise` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |
| Direct feedthrough | Yes |
