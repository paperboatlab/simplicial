# Pulse

A pulse train: amplitude for width % of each period, from delay on.

![The Pulse block](pulse-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `pulse`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `t` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `amplitude` | number | `1` |  |  |
| `period` | number | `1` | s |  |
| `width` | number | `50` | % |  |
| `delay` | number | `0` | s |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
