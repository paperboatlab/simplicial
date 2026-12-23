# Step

Jumps to a value at a time.

![The Step block](step-light.svg)

**Toolkit:** [[reference/blocks/signal/index|signal]] · **Type:** `step`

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

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `at` | number | `1` |  |
| `value` | number | `1` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
