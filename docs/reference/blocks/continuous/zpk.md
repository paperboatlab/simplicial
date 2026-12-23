# Zero-pole-gain

A transfer function from its zeros, poles and gain: k Π(s − z) / Π(s − p). Roots like -1 or -2+3j.

![The Zero-pole-gain block](zpk-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `zpk`

## Description

`zeros` and `poles` are lists of complex numbers: `"-1 -2+3j -2-3j"`.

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
| `zeros` | text | empty |  |  |
| `poles` | text | `-1` |  |  |
| `gain` | number | `1` |  |  |
| `domain` | `s`, `z` | `s` |  |  |
| `realize` | `solver`, `tustin` | `solver` |  |  |
| `sample_time` | number | `0` | s |  |
| `start` | `zero`, `steady` | `zero` |  |  |
| `solver` | `auto`, `rk4`, `rk45`, `rk2`, `euler`, `discrete`, `cvode`, `ida` | `auto` |  |  |

## Block characteristics

| Characteristic | Value |
| --- | --- |
| Flows | Signal flows |
| Signals | Element by element: a vector in gives a vector out |
| Direct feedthrough | Yes |
