# Format

Fills template string with values from dynamic input sockets.

![The Format block](format-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `format`

## Ports

### Inputs

One input for each placeholder in `template`. With its default:

| Port | Type | Description |
| --- | --- | --- |
| `name` | any |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `template` | text | `Hello {name}` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
