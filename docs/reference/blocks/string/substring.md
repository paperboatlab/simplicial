# Substring

Extracts a substring from text.

![The Substring block](substring-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `substring`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `text` | text |  |
| `start` | signal |  |
| `length` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `start` | number | `0` |  |
| `length` | number | `-1` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
