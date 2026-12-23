# Random Boolean

Generates random booleans with probability p.

![The Random Boolean block](random_boolean-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `random_boolean`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `p` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `p` | number | `0.5` |  |
| `seed` | number | `0` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
