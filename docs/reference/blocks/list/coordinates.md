# Coordinates

Splits a list of points into lists of coordinates, one output per name.

![The Coordinates block](coordinates-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `coordinates`

## Ports

### Inputs

| Port | Type | Size | Description |
| --- | --- | --- | --- |
| `points` | points | 2: `x`, `y` |  |

### Outputs

One output for each name in `names`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `x` | numbers |  |
| `y` | numbers |  |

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
