# Sum

Adds a and b.

![The Sum block](sum-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `sum`

## Ports

### Inputs

One input for each sign in `signs`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal |  |
| `b` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `signs` | text | `++` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
