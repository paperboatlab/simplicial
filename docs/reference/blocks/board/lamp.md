# Lamp

Lights on the Board while its input passes a threshold; can latch until the run ends.

![The Lamp block](lamp-light.svg)

**Toolkit:** [[reference/blocks/board/index|board]] · **Type:** `lamp`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `in` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `threshold` | number | `0.5` |  |
| `op` | `>`, `>=`, `<`, `<=`, `==`, `!=` | `>` |  |
| `latch` | on, off | off |  |
| `label` | text | empty |  |
| `color` | `signal`, `danger` | `signal` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
