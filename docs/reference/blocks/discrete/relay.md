# Relay

A switch with hysteresis: on\_value once the input reaches on\_at, off\_value once it falls to off\_at.

![The Relay block](relay-light.svg)

**Toolkit:** [[reference/blocks/discrete/index|discrete]] · **Type:** `relay`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `on_at` | number | `0.1` |  |
| `off_at` | number | `-0.1` |  |
| `on_value` | number | `1` |  |
| `off_value` | number | `0` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes |
