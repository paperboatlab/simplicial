# Replace

Replaces occurrences of find with replace in text.

![The Replace block](replace-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `replace`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `text` | text |  |
| `find` | text |  |
| `replace` | text |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `find` | text | empty |  |
| `replace` | text | empty |  |
| `all` | on, off | on |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
