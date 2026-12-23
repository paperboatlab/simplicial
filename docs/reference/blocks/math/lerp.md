# Lerp

Linearly interpolates between a and b by factor t.

![The Lerp block](lerp-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `lerp`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal |  |
| `b` | signal |  |
| `t` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
