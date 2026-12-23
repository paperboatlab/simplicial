# When

Starts a path each time its condition rises (or falls): a key, a threshold.

![The When block](when-light.svg)

**Toolkit:** [[reference/blocks/step/index|step]] · **Type:** `when`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `cond` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `next` | step |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `on` | `rise`, `fall` | `rise` |  |
| `running` | `keep`, `restart` | `keep` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Step flows |
| Direct feedthrough | Yes |
