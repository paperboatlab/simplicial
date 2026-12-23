# Hypot

Computes the Euclidean distance hypot(a, b) = sqrt(a\*a + b\*b).

![The Hypot block](hypot-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `hypot`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal |  |
| `b` | signal |  |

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
