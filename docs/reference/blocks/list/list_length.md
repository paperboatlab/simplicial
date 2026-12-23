# List Length

How many items its list has (numbers, or points in the points form).

![The List Length block](list_length-light.svg)

**Toolkit:** [[reference/blocks/list/index|list]] · **Type:** `list_length`

## Ports

### Inputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `list` | `numbers` | numbers |  |
| `list` | `points` | points |  |

### Outputs

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `n` | `numbers`, `points` | signal |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `form` | `numbers`, `points` | `numbers` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
