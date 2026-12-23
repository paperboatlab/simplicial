# And

Holds when all of its inputs hold.

![The And block](and-light.svg)

**Toolkit:** [[reference/blocks/base/index|base]] · **Type:** `and`

## Ports

### Inputs

The parameter `inputs` sets how many there are. With its default:

| Port | Form | Type | Description |
| --- | --- | --- | --- |
| `a` | `signal`, `step` | signal |  |
| `b` | `signal`, `step` | signal |  |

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
| `inputs` | number | `2` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows and step flows |
| Direct feedthrough | Yes |
