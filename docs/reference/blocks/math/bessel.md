# Bessel

The Bessel function of u, of the chosen kind and order (Boost.Math).

![The Bessel block](bessel-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `bessel`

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
| `order` | number | `0` |  |
| `kind` | `J`, `Y`, `I`, `K` | `J` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
