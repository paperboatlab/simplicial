# Derivative

The rate of change of its input, filtered: s / (tau s + 1).

![The Derivative block](derivative-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `derivative`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | signal |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | signal |  |

## Parameters

| Parameter | Values | Default | Unit | Description |
| --- | --- | --- | --- | --- |
| `tau` | number | `0.01` | s |  |
| `realize` | `solver`, `tustin` | `tustin` |  |  |
| `sample_time` | number | `0` | s |  |
| `start` | `zero`, `steady` | `zero` |  |  |
| `solver` | `auto`, `rk4`, `rk45`, `rk2`, `euler`, `discrete`, `cvode`, `ida` | `auto` |  |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
