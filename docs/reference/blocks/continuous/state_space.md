# State space

A state-space model: x' = A x + B u and y = C x + D u for s, or x\[k+1\] = A x + B u and y = C x + D u for z. A is n x n, B n x m, C p x n, D p x m, and x0 is the initial state.

![The State space block](state_space-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `state_space`

## Ports

### Inputs

| Port | Type | Description |
| --- | --- | --- |
| `u` | numbers |  |

### Outputs

| Port | Type | Description |
| --- | --- | --- |
| `y` | numbers |  |
| `x` | numbers |  |

## Parameters

| Parameter | Values | Default | Description |
| --- | --- | --- | --- |
| `A` | matrix | `0` |  |
| `B` | matrix | `1` |  |
| `C` | matrix | `1` |  |
| `D` | matrix | `0` |  |
| `x0` | matrix | empty |  |
| `domain` | `s`, `z` | `s` |  |
| `solver` | `auto`, `rk4`, `rk45`, `rk2`, `euler`, `discrete`, `cvode`, `ida` | `auto` |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Direct feedthrough | Yes |
