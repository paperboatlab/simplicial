# Mux

Joins numbers into one vector, one input per name.

![The Mux block](mux-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `mux`

## Ports

### Inputs

One input for each name in `names`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal |  |
| `b` | signal |  |

### Outputs

| Port | Type | Size | Description |
| --- | --- | --- | --- |
| `y` | vector | 2: `a`, `b` |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `names` | text | `a b` |  |
| `units` | text | empty |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
