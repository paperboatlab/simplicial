# Arithmetic

Applies an arithmetic operator to a and b.

![The Arithmetic block](arithmetic-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `arithmetic`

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

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `op` | `+`, `-`, `*`, `/`, `%`, `^` | `+` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
