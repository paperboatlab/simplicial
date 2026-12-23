# Signal switch

u1 when u2 meets the criterion (u2 ≥ threshold by default), else u3.

![The Signal switch block](signal_switch-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `signal_switch`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u1` | signal |  |
| `u2` | signal |  |
| `u3` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `threshold` | number | `0` |  |
| `criterion` | `u2 >= threshold`, `u2 > threshold`, `u2 != 0` | `u2 >= threshold` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
