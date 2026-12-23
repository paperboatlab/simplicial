# Distribution

The pdf, cdf or quantile of a normal, uniform or exponential distribution (Boost.Math).

![The Distribution block](distribution-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `distribution`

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
| `family` | `normal`, `uniform`, `exponential` | `normal` |  |
| `function` | `pdf`, `cdf`, `quantile` | `cdf` |  |
| `a` | number | `0` |  |
| `b` | number | `1` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
