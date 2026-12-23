# Concat

Concatenates its inputs formatted as text.

![The Concat block](concat-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `concat`

## Ports

### Inputs

The parameter `inputs` sets how many there are. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `a` | any |  |
| `b` | any |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `separator` | text | empty |  |
| `inputs` | number | `2` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
