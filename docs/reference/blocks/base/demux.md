# Demux

Splits a vector into numbers, one output per name.

![The Demux block](demux-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `demux`

## Ports

### Inputs

| Port | Type | Size | Description |
| --- | --- | --- | --- |
| `u` | vector | 2: `a`, `b` |  |

### Outputs

One output for each name in `names`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a` | signal |  |
| `b` | signal |  |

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
