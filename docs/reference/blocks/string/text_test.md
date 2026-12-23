# Text Test

Tests if text contains, starts with, or ends with a query string.

![The Text Test block](text_test-light.svg)

**Toolkit:** [[reference/blocks/string/index|string]] · **Type:** `text_test`

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `text` | `signal`, `step` | text |  |
| `test` | `signal`, `step` | text |  |
| `in` | `step` | step |  |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `y` | `signal` | signal |  |
| `yes` | `step` | step |  |
| `no` | `step` | step |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `signal`, `step` | `signal` |  |
| `mode` | `contains`, `starts_with`, `ends_with` | `contains` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
