# Tank level | gauge

The level of a \<tank\>, from its \*inflow\* and outflow.

![The Tank level | gauge block](tank_level-light.svg)

**Toolkit:** [[rig/index|rig]] · **Type:** `tank_level`

## Ports

### Inputs

| Port | Type |
| --- | --- |
| `in` | signal |
| `out` | signal |

### Outputs

| Port | Type | Size |
| --- | --- | --- |
| `level` | vector | 2: `h`, `v` |

## Parameters

| Parameter | Values | Default | Unit |
| --- | --- | --- | --- |
| `area` | number | `1` | m² |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
