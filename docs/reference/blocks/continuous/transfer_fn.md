# Transfer function

A transfer function H(s) or H(z) from its numerator and denominator coefficients (descending powers). s: integrated (controllable canonical form) or discretized by Tustin; z: direct form II transposed.

![The Transfer function block](transfer_fn-light.svg)

**Toolkit:** [[reference/blocks/continuous/index|continuous]] · **Type:** `transfer_fn`

## Description

`num` and `den` are coefficients in descending powers of `s` or `z` (`domain`). In `s` it is
the controllable canonical realization, integrated (`realize = solver`) or discretized by Tustin
at the step (`realize = tustin`); in `z` it is direct form II transposed.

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
| `num` | text | `1` |  |  |
| `den` | text | `1 1` |  |  |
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
