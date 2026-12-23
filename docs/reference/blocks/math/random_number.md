# Random Number

Generates random numbers between min and max.

![The Random Number block](random_number-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `random_number`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `min` | signal |  |
| `max` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `min` | number | `0` |  |
| `max` | number | `1` |  |
| `integer` | on, off | off |  |
| `seed` | number | `0` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
