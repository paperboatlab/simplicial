# Map Range

Maps u linearly from \[in\_min, in\_max\] to \[out\_min, out\_max\].

![The Map Range block](map_range-light.svg)

**Toolkit:** [[reference/blocks/math/index|math]] · **Type:** `map_range`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal |  |
| `in_min` | signal |  |
| `in_max` | signal |  |
| `out_min` | signal |  |
| `out_max` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `in_min` | number | `0` |  |
| `in_max` | number | `1` |  |
| `out_min` | number | `0` |  |
| `out_max` | number | `100` |  |
| `clamp` | on, off | off |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
