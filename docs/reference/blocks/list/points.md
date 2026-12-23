# Points

Joins lists of coordinates into a list of points, one input per name.

![The Points block](points-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `points`

## Ports

### Inputs

One input for each name in `names`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `x` | numbers |  |
| `y` | numbers |  |

### Outputs

| Port | Type | Size | Description |
| --- | --- | --- | --- |
| `points` | points | 2: `x`, `y` |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `names` | text | `x y` |  |
| `units` | text | empty |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
