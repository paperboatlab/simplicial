# Split

Splits text by delimiter into tokens, a numeric vector, and count.

![The Split block](split-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `split`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `text` | text |  |
| `delimiter` | text |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | text |  |
| `vector` | vector |  |
| `count` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `delimiter` | text | `,` |  |
| `index` | number | `-1` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
